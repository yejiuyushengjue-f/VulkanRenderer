#include "Render/MaterialLibrary.hpp"

#include "Render/Material.hpp"
#include "Resource/Texture.hpp"

namespace vr {

MaterialLibrary::~MaterialLibrary() = default;

const Material& MaterialLibrary::getOrCreate(const Texture& texture)
{
    MaterialDescription d;
    d.textures.fill(&texture); // Legacy paths only sample binding zero.
    return getOrCreate(d);
}

const Material& MaterialLibrary::getOrCreate(const MaterialDescription& d)
{
    for (const auto& material : materials_)
        if (material->description() == d) return *material;
    materials_.push_back(std::make_unique<Material>(*device_, materialLayout_, d));
    return *materials_.back();
}
} // namespace vr
