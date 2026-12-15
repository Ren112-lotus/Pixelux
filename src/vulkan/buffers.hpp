#pragma once
#include "device.hpp"
#include "pipelines.hpp"

namespace px::vk {
struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void* mapped{};
    VkDeviceSize bytes{};
};
// Per-view storage. The descriptor sets are disjoint even when two views
// use the same pipeline in the same command buffer.
class BufferManager final : Owner {
    const VulkanDevice& host;
    const PipelineManager& pipelines;
    std::array<VkDescriptorSet,PassCount> sets{};
    std::array<Buffer,BufferCount> buffers{};
public:
    BufferManager(const VulkanDevice& dev,const PipelineManager& library):host(dev),pipelines(library) {}
    void initialize() {pipelines.allocate(sets);}
    const Buffer& operator[](Role role) const {return buffers.at(role);}
    Buffer& storage(Role role,VkDeviceSize bytes,bool hostVisible=false);
    Role upload(Role role,const void* src,size_t bytes,FrameStats* stats);
    void release(Role);
    void clear();
    uint64_t allocated() const;
    void bind(Pass,Role a,Role b,Role c,Role d,const Buffer* external=nullptr) const;
    ~BufferManager();
};
} // namespace px::vk
