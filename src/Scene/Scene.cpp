#include "Scene/Scene.hpp"

#include "Scene/RenderObject.hpp"
#include "Resource/Mesh.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace vr {

ObjectId Scene::addObject(const Mesh& mesh, const Material& material, const Transform& transform, std::string name)
{
    transform.validate();
    if (nextId_ == std::numeric_limits<uint64_t>::max()) {
        throw std::overflow_error("Scene ObjectId space is exhausted");
    }
    const ObjectId id{nextId_};
    Transform normalizedTransform = transform;
    normalizedTransform.rotation = normalizedTransform.normalizedRotation();
    objects_.push_back({id, std::move(name), normalizedTransform, &mesh, &material, true});
    try {
        const auto [entry, inserted] = indices_.emplace(id.value, objects_.size() - 1);
        static_cast<void>(entry);
        if (!inserted) {
            throw std::logic_error("Scene generated a duplicate ObjectId");
        }
    } catch (...) {
        objects_.pop_back();
        throw;
    }
    ++nextId_;
    return id;
}

const SceneObject* Scene::findObject(ObjectId id) const noexcept
{
    const auto entry = indices_.find(id.value);
    return entry == indices_.end() ? nullptr : &objects_[entry->second];
}

SceneObject& Scene::requireObject(ObjectId id, const char* operation)
{
    const auto entry = indices_.find(id.value);
    if (entry == indices_.end()) {
        throw std::out_of_range(std::string(operation) + " failed for Scene ObjectId " +
                                std::to_string(id.value));
    }
    return objects_[entry->second];
}

void Scene::setTransform(ObjectId id, const Transform& transform)
{
    transform.validate();
    SceneObject& object = requireObject(id, "setTransform");
    object.transform = transform;
    object.transform.rotation = object.transform.normalizedRotation();
}

void Scene::setVisible(ObjectId id, bool visible)
{
    requireObject(id, "setVisible").visible = visible;
}

void Scene::setMaterial(ObjectId id, const Material& material)
{
    requireObject(id, "setMaterial").material = &material;
}

bool Scene::removeObject(ObjectId id)
{
    const auto entry = indices_.find(id.value);
    if (entry == indices_.end()) {
        return false;
    }
    const size_t index = entry->second;
    const size_t last = objects_.size() - 1;
    if (index != last) {
        objects_[index] = std::move(objects_[last]);
        indices_.at(objects_[index].id.value) = index;
    }
    objects_.pop_back();
    indices_.erase(entry);
    return true;
}

void Scene::clear() noexcept
{
    objects_.clear();
    indices_.clear();
}

ObjectId Scene::addImported(const Mesh& mesh, std::vector<const Material*> defaults, glm::mat4 world, std::string name)
{
    require(!defaults.empty() && defaults.size()==mesh.primitives().size(), "Invalid primitive materials");
    auto id = addObject(mesh,*defaults.front(),{},std::move(name));
    auto& object = objects_.back();
    object.material = nullptr;
    object.defaults = std::move(defaults);
    object.importedWorld = world;
    return id;
}

void Scene::collectRenderObjects(std::vector<RenderObject>& output) const
{
    output.clear();
    output.reserve(objects_.size());
    for (const SceneObject& object : objects_) {
        if (object.visible) {
            const auto model = object.transform.matrix() * object.importedWorld;
            size_t i = 0;
            for (const auto& part : object.mesh->primitives()) {
                auto* mat = object.material ? object.material : object.defaults.at(i);
                auto center = model * glm::vec4((part.low+part.high)*0.5f,1);
                output.push_back({object.mesh, mat, model, part.firstIndex, part.count, glm::vec3(center)});
                ++i;
            }
        }
    }
}

} // namespace vr
