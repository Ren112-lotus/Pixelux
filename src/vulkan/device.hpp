#pragma once
#include "common.hpp"
struct GLFWwindow;

namespace px::vk {
// Device and single-frame submission primitives outlive all of their users.
struct VulkanDevice final : Owner {
    GLFWwindow* window{};
    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice gpu{};
    VkPhysicalDeviceProperties properties{};
    uint32_t family{};
    VkDevice device{};
    VkQueue queue{};
    VkCommandPool commandPool{};
    VkCommandBuffer cmd{};
    VkSemaphore acquired{};
    VkFence finished{};
    VkQueryPool timestamps{};
    uint32_t timestampBits=0;
    void initialize(GLFWwindow*);
    DeviceInfo info() const;
    void wait() const;
    void begin(bool profile) const;
    void stamp(uint32_t index) const;
    void submit(VkSemaphore signal) const;
    void timings(FrameStats&) const;
    ~VulkanDevice();
};
} // namespace px::vk
