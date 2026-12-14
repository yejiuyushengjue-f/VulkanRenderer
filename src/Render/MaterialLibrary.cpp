#include "Render/MaterialLibrary.hpp"

#include "Render/Material.hpp"
#include "Resource/Texture.hpp"

namespace vr {

MaterialLibrary::~MaterialLibrary() = default;

const Material& MaterialLibrary::getOrCreate(const Texture& texture)
{
    if (const auto entry = materials_.find(&texture); entry != materials_.end()) {
        return *entry->second;
    }
    auto material = std::make_unique<Material>(*device_, materialLayout_, texture);
    const Material& result = *material;
    materials_.emplace(&texture, std::move(material));
    return result;
}

} // namespace vr
