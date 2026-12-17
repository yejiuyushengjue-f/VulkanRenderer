#include "Resource/GltfLoader.hpp"
#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <mikktspace.h>
#include <unordered_map>
#include <climits>
#include <cmath>
#include <numeric>
#include <cstring>

namespace vr {
namespace {
namespace fg = fastgltf;
using Bytes = std::span<const std::byte>;

Bytes bytes(const fg::DataSource& data)
{
    return std::visit([](const auto& src) -> Bytes {
        if constexpr (requires { src.bytes.data(); })
            return {src.bytes.data(), src.bytes.size()};
        throw std::runtime_error("Missing glTF binary data");
    }, data);
}

// fastgltf's iterators assume the entire strided range is in bounds.
void checkRanges(const fg::Asset& a)
{
    for (const auto& v : a.bufferViews) {
        const auto& b = a.buffers.at(v.bufferIndex);
        require(b.byteLength <= bytes(b.data).size() && v.byteOffset <= b.byteLength &&
            v.byteLength <= b.byteLength - v.byteOffset, "Invalid glTF buffer view");
    }
    auto check = [&](size_t view, size_t offset, size_t count, size_t width) {
        const auto& v = a.bufferViews.at(view);
        size_t stride = v.byteStride ? *v.byteStride : width;
        require(count && width && stride >= width && offset <= v.byteLength &&
            width <= v.byteLength - offset && count - 1 <= (v.byteLength - offset - width) / stride,
            "Invalid glTF accessor range");
    };
    for (const auto& x : a.accessors) {
        require(x.type != fg::AccessorType::Invalid && x.componentType != fg::ComponentType::Invalid,
                "Invalid glTF accessor type");
        size_t width = fg::getElementByteSize(x.type, x.componentType);
        if (x.bufferViewIndex) check(*x.bufferViewIndex, x.byteOffset, x.count, width);
        if (x.sparse) {
            const auto& s = *x.sparse;
            size_t size = fg::getElementByteSize(fg::AccessorType::Scalar, s.indexComponentType);
            check(s.indicesBufferView, s.indicesByteOffset, s.count, size);
            check(s.valuesBufferView, s.valuesByteOffset, s.count, width);
            auto indices = fg::DefaultBufferDataAdapter{}(a, s.indicesBufferView);
            require(size <= 4 && s.count <= x.count, "Invalid sparse data");
            uint32_t last{};
            for (size_t i = 0; i < s.count; ++i) {
                uint32_t id{};
                std::memcpy(&id, indices.data()+s.indicesByteOffset+i*size, size);
                require(id < x.count && (!i || last < id), "Invalid sparse index");
                last = id;
            }
        }
    }
}

ImportedMaterial convert(const fg::Asset& asset, const fg::Material& m)
{
    ImportedMaterial out;
    auto& d = out.params;
    d.pbr = true;
    const auto& p = m.pbrData;
    for (int i=0; i<4; ++i) d.baseColorFactor[i] = p.baseColorFactor[i];
    for (int i=0; i<3; ++i) d.emissiveFactor[i] = m.emissiveFactor[i];
    d.metallicFactor = p.metallicFactor;
    d.roughnessFactor = p.roughnessFactor;
    d.alphaMode = AlphaMode(m.alphaMode);
    d.alphaCutoff = m.alphaCutoff;
    d.doubleSided = m.doubleSided;
    if (m.normalTexture) d.normalScale = m.normalTexture->scale;
    if (m.occlusionTexture) d.occlusionStrength = m.occlusionTexture->strength;
    auto slot = [&](Slot which, const auto& info) {
        if (!info) return;
        require(info->texCoordIndex <= 1, "Only TEXCOORD_0 and TEXCOORD_1 are supported");
        d.uv[which] = uint32_t(info->texCoordIndex);
        const auto& t = asset.textures.at(info->textureIndex);
        require(t.imageIndex.has_value(), "Missing core glTF texture image");
        auto& pic = out.textures[which].emplace();
        pic.image = *t.imageIndex;
        if (t.samplerIndex) {
            const auto& s = asset.samplers.at(*t.samplerIndex);
            if (s.minFilter) pic.sampling.min = int(*s.minFilter);
            if (s.magFilter) pic.sampling.mag = int(*s.magFilter);
            pic.sampling.u = int(s.wrapS);
            pic.sampling.v = int(s.wrapT);
        }
    };
    slot(BaseColor, p.baseColorTexture);
    slot(Normal, m.normalTexture);
    slot(MetallicRoughness, p.metallicRoughnessTexture);
    slot(Occlusion, m.occlusionTexture);
    slot(Emissive, m.emissiveTexture);
    return out;
}

struct Corners {
    std::vector<Vertex>& vertices;
    bool second;
    static Corners& get(const SMikkTSpaceContext* c) { return *static_cast<Corners*>(c->m_pUserData); }
    Vertex& at(int f, int v) { return vertices[3*f+v]; }
};

void tangents(std::vector<Vertex>& vertices, bool second)
{
    using C = const SMikkTSpaceContext*;
    Corners corners{vertices, second};
    SMikkTSpaceInterface api{};
    api.m_getNumFaces = [](C c) { return int(Corners::get(c).vertices.size()/3); };
    api.m_getNumVerticesOfFace = [](C, int) { return 3; };
    api.m_getPosition = [](C c, float* p, int f, int v) {
        std::memcpy(p, &Corners::get(c).at(f,v).position, 3*sizeof(float));
    };
    api.m_getNormal = [](C c, float* p, int f, int v) {
        std::memcpy(p, &Corners::get(c).at(f,v).normal, 3*sizeof(float));
    };
    api.m_getTexCoord = [](C c, float* p, int f, int v) {
        auto& corner = Corners::get(c).at(f,v);
        auto uv = Corners::get(c).second ? corner.uv1 : corner.textureCoordinate;
        p[0]=uv.x; p[1]=uv.y;
    };
    api.m_setTSpaceBasic = [](C c, const float* p, float sign, int f, int v) {
        Corners::get(c).at(f,v).tangent = {p[0],p[1],p[2],sign};
    };
    SMikkTSpaceContext context{&api, &corners};
    require(genTangSpaceDefault(&context), "MikkTSpace generation failed");
}

void append(const fg::Asset& a, const fg::Primitive& p, ImportedScene& scene, MeshData& mesh)
{
    require(p.type == fg::PrimitiveType::Triangles && p.targets.empty(), "Expected static TRIANGLES");
    auto attribute = [&](const char* name) -> const fg::Accessor* {
        auto it = p.findAttribute(name);
        return it == p.attributes.end() ? nullptr : &a.accessors.at(it->accessorIndex);
    };
    auto* pos = attribute("POSITION");
    require(pos && pos->count && pos->count <= UINT32_MAX, "Invalid POSITION");
    require(pos->bufferViewIndex || pos->sparse, "Missing POSITION data");
    require(pos->type == fg::AccessorType::Vec3, "Expected VEC3 positions");
    std::vector<Vertex> src(pos->count);
    auto read = [&]<class T>(const char* name, T Vertex::*field) {
        auto* acc = attribute(name);
        if (!acc) return false;
        require(acc->count == src.size() && acc->type == fg::ElementTraits<T>::type, "Invalid attribute");
        fg::iterateAccessorWithIndex<T>(a,*acc,[&](T v,size_t i){ src[i].*field = v; });
        return true;
    };
    read("POSITION", &Vertex::position);
    bool normals = read("NORMAL", &Vertex::normal);
    bool supplied = read("TANGENT", &Vertex::tangent);
    bool uv[]{read("TEXCOORD_0", &Vertex::textureCoordinate), read("TEXCOORD_1", &Vertex::uv1)};
    if (auto* c = attribute("COLOR_0"); c && c->type == fg::AccessorType::Vec3) {
        require(c->count == src.size(), "Invalid color count");
        fg::iterateAccessorWithIndex<glm::vec3>(a,*c,[&](auto rgb,size_t i){ src[i].color={rgb,1}; });
    } else read("COLOR_0", &Vertex::color);

    Primitive part;
    part.material = p.materialIndex ? *p.materialIndex : scene.materials.size()-1;
    const auto& mat = scene.materials.at(part.material);
    for (size_t i=0; i<SlotCount; ++i)
        require(!mat.textures[i] || uv[mat.params.uv[i]], "Missing referenced UV set");
    std::vector<uint32_t> indices;
    if (p.indicesAccessor) {
        const auto& acc = a.accessors.at(*p.indicesAccessor);
        require(acc.type == fg::AccessorType::Scalar && acc.count <= INT_MAX && !acc.normalized &&
                (acc.componentType == fg::ComponentType::UnsignedByte ||
                 acc.componentType == fg::ComponentType::UnsignedShort ||
                 acc.componentType == fg::ComponentType::UnsignedInt), "Invalid index accessor");
        fg::iterateAccessor<uint32_t>(a,acc,[&](uint32_t i){ indices.push_back(i); });
    } else {
        indices.resize(src.size());
        std::iota(indices.begin(), indices.end(), 0u);
    }
    require(indices.size() && indices.size()%3 == 0 && indices.size() <= INT_MAX &&
        indices.size() <= UINT32_MAX-mesh.indices.size(), "Invalid triangle count");
    std::vector<Vertex> corners;
    corners.reserve(indices.size());
    for (auto index : indices) {
        require(index < src.size(), "glTF index out of range");
        corners.push_back(src[index]);
    }
    if (!normals) {
        ++scene.generatedNormals;
        for (size_t i=0; i<corners.size(); i+=3) {
            auto p0 = corners[i].position;
            auto n = glm::cross(corners[i+1].position-p0, corners[i+2].position-p0);
            n = glm::length(n)>0 ? glm::normalize(n) : glm::vec3(0,0,1);
            for (size_t j=0; j<3; ++j) corners[i+j].normal=n;
        }
    }
    if ((!supplied || !normals) && mat.textures[Normal]) {
        tangents(corners, mat.params.uv[Normal] == 1);
        ++scene.generatedTangents;
    }
    // Re-index after per-corner normals and tangent handedness have been resolved.
    std::unordered_map<Vertex,uint32_t> unique;
    part.firstIndex = uint32_t(mesh.indices.size());
    part.count = uint32_t(indices.size());
    part.low = part.high = corners.front().position;
    for (auto& v : corners) {
        require(std::isfinite(glm::length(v.position)) && glm::length(v.normal)>0, "Invalid vertex");
        if (!std::isfinite(glm::length(v.tangent))) v.tangent = {1,0,0,1};
        part.low = glm::min(part.low,v.position);
        part.high = glm::max(part.high,v.position);
        auto [it, added] = unique.emplace(v,uint32_t(mesh.vertices.size()));
        if (added) mesh.vertices.push_back(v);
        mesh.indices.push_back(it->second);
    }
    mesh.primitives.push_back(part);
}
} // namespace

ImportedScene loadGltf(const std::filesystem::path& path)
{
    auto check = [&](fg::Error e) {
        if (e != fg::Error::None)
            throw std::runtime_error(path.string()+": "+std::string(fg::getErrorMessage(e)));
    };
    auto data = fg::GltfDataBuffer::FromPath(path);
    check(data.error());
    fg::Parser parser;
    auto result = parser.loadGltf(data.get(),path.parent_path(),
        fg::Options::LoadExternalBuffers | fg::Options::LoadExternalImages);
    check(result.error());
    const auto& a = result.get();
    checkRanges(a);
    check(fg::validate(a));
    require(!a.scenes.empty(), "No scene in glTF");
    ImportedScene out;
    for (const auto& img : a.images) {
        auto* view = std::get_if<fg::sources::BufferView>(&img.data);
        require(!view || view->bufferViewIndex < a.bufferViews.size(), "Invalid image buffer view");
        auto raw = view ? fg::DefaultBufferDataAdapter{}(a,view->bufferViewIndex) : bytes(img.data);
        out.images.emplace_back(raw.begin(),raw.end());
    }
    for (const auto& m : a.materials) out.materials.push_back(convert(a,m));
    out.materials.emplace_back().params.pbr = true;
    for (const auto& mesh : a.meshes) {
        auto& dst = out.meshes.emplace_back();
        for (const auto& p : mesh.primitives) append(a,p,out,dst);
    }
    const auto root = glm::rotate(glm::mat4(1),glm::radians(90.f),glm::vec3(1,0,0));
    std::vector<bool> seen(a.nodes.size());
    std::vector<std::pair<size_t,std::optional<size_t>>> pending;
    for (auto i : a.scenes.at(a.defaultScene ? *a.defaultScene : 0).nodeIndices)
        pending.emplace_back(i,std::nullopt);
    while (!pending.empty()) {
        auto [id,parent] = pending.back();
        pending.pop_back();
        const auto& n = a.nodes.at(id);
        require(!seen[id] && !n.skinIndex, "Repeated node or unsupported skin");
        seen[id]=true;
        ImportedNode node;
        node.name=n.name;
        node.parent=parent;
        if (n.meshIndex) node.mesh=*n.meshIndex;
        auto local = fg::getTransformMatrix(n);
        for (int i=0;i<4;++i) for (int j=0;j<4;++j) node.local[i][j]=local[i][j];
        node.world=(parent ? out.nodes[*parent].world : root)*node.local;
        auto det=glm::determinant(glm::mat3(node.world));
        require(std::isfinite(det) && det!=0, "Invalid glTF node transform");
        for (auto child : n.children) pending.emplace_back(child,out.nodes.size());
        out.nodes.push_back(std::move(node));
    }
    return out;
}
} // namespace vr
