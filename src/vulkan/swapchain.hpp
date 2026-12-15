#pragma once
#include "device.hpp"
#include "pipelines.hpp"

namespace px::vk {
class Swapchain final : Owner {
    VulkanDevice& host;
    PipelineManager& pipelines;
    VkPipeline graphics{};
    VkSwapchainKHR chain{};
    VkFormat format{};
    VkExtent2D extent{};
    VkRenderPass pass{};
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> targets;
    std::vector<VkSemaphore> presented;
    bool dirty=true;
    void recreate(Size);
    void drop();
public:
    Swapchain(VulkanDevice& host,PipelineManager& pipelines):host(host),pipelines(pipelines) {}
    bool acquire(uint32_t& index);
    bool srgb() const;
    void draw(uint32_t index,Size logical,bool integerScale) const;
    void present(uint32_t index);
    ~Swapchain();
};
} // namespace px::vk
