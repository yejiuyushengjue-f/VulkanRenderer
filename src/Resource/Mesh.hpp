#pragma once

#include "Resource/Buffer.hpp"
#include "Resource/MemoryAllocator.hpp"
#include "Resource/Vertex.hpp"

#include <filesystem>

namespace vr {

class VulkanDevice;
enum class ObjVertexColors { Ignore, Read };

class Mesh {
public:
    Mesh(VulkanDevice& device, const std::filesystem::path& path,
         ObjVertexColors colors = ObjVertexColors::Ignore);

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    [[nodiscard]] vk::Buffer vertexBuffer() const noexcept { return vertexBuffer_.handle(); }
    [[nodiscard]] vk::Buffer indexBuffer() const noexcept { return indexBuffer_.handle(); }
    [[nodiscard]] uint32_t indexCount() const noexcept { return indexCount_; }

private:
    VulkanDevice* device_;
    MemoryAllocator allocator_;
    Buffer vertexBuffer_;
    Buffer indexBuffer_;
    uint32_t indexCount_ = 0;
};

} // namespace vr

