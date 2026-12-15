#include "device.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <cstring>

namespace px::vk {
void VulkanDevice::initialize(GLFWwindow* handle) {
    window=handle;
    VK_TRY(volkInitialize());
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName="Pixelux";
    app.pEngineName="Pixelux";
    app.engineVersion=VK_MAKE_VERSION(version.major,version.minor,version.patch);
    app.apiVersion=VK_API_VERSION_1_0;
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo=&app;
    info.ppEnabledExtensionNames=glfwGetRequiredInstanceExtensions(&info.enabledExtensionCount);
    if (!info.ppEnabledExtensionNames) throw std::runtime_error("Vulkan window surface unavailable");
    VK_TRY(vkCreateInstance(&info,nullptr,&instance));
    volkLoadInstance(instance);
    VK_TRY(glfwCreateWindowSurface(instance,window,nullptr,&surface));
    uint32_t n=0;
    VK_TRY(vkEnumeratePhysicalDevices(instance,&n,nullptr));
    std::vector<VkPhysicalDevice> devices(n);
    VK_TRY(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
    int best=-1;
    for (auto d:devices) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(d,&props);
        uint32_t count=0;
        VK_TRY(vkEnumerateDeviceExtensionProperties(d,nullptr,&count,nullptr));
        std::vector<VkExtensionProperties> exts(count);
        VK_TRY(vkEnumerateDeviceExtensionProperties(d,nullptr,&count,exts.data()));
        if (std::none_of(exts.begin(),exts.end(),[](auto& ext){
                return std::strcmp(ext.extensionName,VK_KHR_SWAPCHAIN_EXTENSION_NAME)==0;
            })) continue;
        vkGetPhysicalDeviceQueueFamilyProperties(d,&count,nullptr);
        std::vector<VkQueueFamilyProperties> queues(count);
        vkGetPhysicalDeviceQueueFamilyProperties(d,&count,queues.data());
        for (uint32_t i=0;i<count;++i) {
            VkBool32 supported{};
            VK_TRY(vkGetPhysicalDeviceSurfaceSupportKHR(d,i,surface,&supported));
            constexpr auto required=VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT;
            if (!supported || (queues[i].queueFlags & required)!=required) continue;
            int score=props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 :
                      props.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
            if (score>best) { gpu=d; family=i; best=score; properties=props; timestampBits=queues[i].timestampValidBits; }
        }
    }
    if (!gpu) throw std::runtime_error("No Vulkan device supports graphics, compute and presentation");
    float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex=family; q.queueCount=1; q.pQueuePriorities=&priority;
    const char* extension=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dc.queueCreateInfoCount=1; dc.pQueueCreateInfos=&q;
    dc.enabledExtensionCount=1; dc.ppEnabledExtensionNames=&extension;
    VK_TRY(vkCreateDevice(gpu,&dc,nullptr,&device));
    volkLoadDevice(device);
    vkGetDeviceQueue(device,family,0,&queue);

    VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool.queueFamilyIndex=family; pool.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    VK_TRY(vkCreateCommandPool(device,&pool,nullptr,&commandPool));
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ca.commandPool=commandPool; ca.commandBufferCount=1;
    VK_TRY(vkAllocateCommandBuffers(device,&ca,&cmd));
    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VK_TRY(vkCreateSemaphore(device,&sem,nullptr,&acquired));
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags=VK_FENCE_CREATE_SIGNALED_BIT;
    VK_TRY(vkCreateFence(device,&fence,nullptr,&finished));

    if(timestampBits) {
        VkQueryPoolCreateInfo queries{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        queries.queryType=VK_QUERY_TYPE_TIMESTAMP;
        queries.queryCount=queryCount;
        VK_TRY(vkCreateQueryPool(device,&queries,nullptr,&timestamps));
    }
}
DeviceInfo VulkanDevice::info() const {
    const auto& p=properties;
    DeviceInfo out{p.deviceName,p.vendorID,p.deviceID,p.apiVersion,p.driverVersion};
    out.timestamps=timestampBits!=0;
    out.discrete=p.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    out.storageBufferLimit=p.limits.maxStorageBufferRange;
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(gpu,&memory);
    for(uint32_t i=0;i<memory.memoryHeapCount;++i)
        if(memory.memoryHeaps[i].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
            out.deviceLocalBytes+=memory.memoryHeaps[i].size;
    return out;
}
void VulkanDevice::wait() const {
    VK_TRY(vkWaitForFences(device,1,&finished,VK_TRUE,UINT64_MAX));
}
void VulkanDevice::begin(bool profile) const {
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_TRY(vkResetCommandBuffer(cmd,0));
    VK_TRY(vkBeginCommandBuffer(cmd,&begin));
    if(profile && timestamps) {
        vkCmdResetQueryPool(cmd,timestamps,0,queryCount);
        vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,timestamps,0);
    }
}
void VulkanDevice::stamp(uint32_t index) const {
    if(timestamps) vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,timestamps,index);
}
void VulkanDevice::submit(VkSemaphore signal) const {
    VK_TRY(vkEndCommandBuffer(cmd));
    VK_TRY(vkResetFences(device,1,&finished));
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount=1; submit.pWaitSemaphores=&acquired; submit.pWaitDstStageMask=&wait;
    submit.commandBufferCount=1; submit.pCommandBuffers=&cmd;
    submit.signalSemaphoreCount=1; submit.pSignalSemaphores=&signal;
    VK_TRY(vkQueueSubmit(queue,1,&submit,finished));
}
void VulkanDevice::timings(FrameStats& stats) const {
    if(!timestamps) return;
    uint64_t times[queryCount]{};
    VK_TRY(vkGetQueryPoolResults(device,timestamps,0,queryCount,sizeof(times),times,sizeof(uint64_t),
                                VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT));
    auto mask=timestampBits>=64?UINT64_MAX:((uint64_t(1)<<timestampBits)-1);
    auto ms=[&](int i,int j) {
        return double((times[j]-times[i])&mask)*properties.limits.timestampPeriod/1.e6;
    };
    stats.gpuMs=ms(0,6);
    stats.gpu={ms(0,1),ms(1,2),ms(2,3),ms(3,4),ms(4,5),ms(5,6)};
}
VulkanDevice::~VulkanDevice() {
    if(device) {
        vkDestroyQueryPool(device,timestamps,nullptr);
        vkDestroyFence(device,finished,nullptr);
        vkDestroySemaphore(device,acquired,nullptr);
        vkDestroyCommandPool(device,commandPool,nullptr);
        vkDestroyDevice(device,nullptr);
    }
    if(surface) vkDestroySurfaceKHR(instance,surface,nullptr);
    if(instance) vkDestroyInstance(instance,nullptr);
}
} // namespace px::vk
