#include "swapchain.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace px::vk {
void Swapchain::recreate(Size s) {
    auto device=host.device;
    auto gpu=host.gpu;
    auto surface=host.surface;
    VK_TRY(vkDeviceWaitIdle(device));
    drop();
    VkSurfaceCapabilitiesKHR caps;
    VK_TRY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps));
    extent=caps.currentExtent;
    if (extent.width==UINT32_MAX) {
        extent.width=std::clamp(uint32_t(s.w),caps.minImageExtent.width,caps.maxImageExtent.width);
        extent.height=std::clamp(uint32_t(s.h),caps.minImageExtent.height,caps.maxImageExtent.height);
    }
    uint32_t count=0;
    VK_TRY(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,nullptr));
    if (!count) throw std::runtime_error("No Vulkan display format");
    std::vector<VkSurfaceFormatKHR> formats(count);
    VK_TRY(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,formats.data()));
    auto chosen=formats.front();
    if (chosen.format==VK_FORMAT_UNDEFINED) chosen.format=VK_FORMAT_B8G8R8A8_UNORM;
    for (const auto& f:formats)
        if (f.format==VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            chosen=f;
    format=chosen.format;
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface=surface; ci.minImageCount=caps.minImageCount+1;
    if (caps.maxImageCount) ci.minImageCount=std::min(ci.minImageCount,caps.maxImageCount);
    ci.imageFormat=format; ci.imageColorSpace=chosen.colorSpace; ci.imageExtent=extent;
    ci.imageArrayLayers=1; ci.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE; ci.preTransform=caps.currentTransform;
    ci.compositeAlpha=VkCompositeAlphaFlagBitsKHR(caps.supportedCompositeAlpha&-caps.supportedCompositeAlpha);
    ci.presentMode=VK_PRESENT_MODE_FIFO_KHR;
    ci.clipped=VK_TRUE;
    VK_TRY(vkCreateSwapchainKHR(device,&ci,nullptr,&chain));
    VK_TRY(vkGetSwapchainImagesKHR(device,chain,&count,nullptr));
    std::vector<VkImage> images(count);
    VK_TRY(vkGetSwapchainImagesKHR(device,chain,&count,images.data()));
    VkAttachmentDescription color{};
    color.format=format; color.samples=VK_SAMPLE_COUNT_1_BIT;
    color.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR; color.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount=1; sub.pColorAttachments=&ref;
    VkSubpassDependency dep{VK_SUBPASS_EXTERNAL,0,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,0};
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount=1; rp.pAttachments=&color; rp.subpassCount=1; rp.pSubpasses=&sub;
    rp.dependencyCount=1; rp.pDependencies=&dep;
    VK_TRY(vkCreateRenderPass(device,&rp,nullptr,&pass));
    pipelines.display(pass,graphics);
    views.resize(count); targets.resize(count); presented.resize(count);
    for (uint32_t i=0;i<count;++i) {
        VkImageViewCreateInfo iv{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        iv.image=images[i]; iv.viewType=VK_IMAGE_VIEW_TYPE_2D;
        iv.format=format; iv.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        VK_TRY(vkCreateImageView(device,&iv,nullptr,&views[i]));
        VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fb.renderPass=pass; fb.attachmentCount=1; fb.pAttachments=&views[i];
        fb.width=extent.width; fb.height=extent.height; fb.layers=1;
        VK_TRY(vkCreateFramebuffer(device,&fb,nullptr,&targets[i]));
        // Reuse the semaphore only once this particular image is acquired again.
        VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_TRY(vkCreateSemaphore(device,&sem,nullptr,&presented[i]));
    }
    dirty=false;
}
void Swapchain::drop() {
    auto device=host.device;
    for (auto x:presented) vkDestroySemaphore(device,x,nullptr);
    for (auto x:targets) vkDestroyFramebuffer(device,x,nullptr);
    for (auto x:views) vkDestroyImageView(device,x,nullptr);
    targets.clear(); views.clear(); presented.clear();
    vkDestroyPipeline(device,graphics,nullptr);
    vkDestroyRenderPass(device,pass,nullptr);
    vkDestroySwapchainKHR(device,chain,nullptr);
    graphics=VK_NULL_HANDLE; pass=VK_NULL_HANDLE; chain=VK_NULL_HANDLE;
}
Swapchain::~Swapchain() {if(host.device) drop();}
bool Swapchain::srgb() const {
    return format==VK_FORMAT_B8G8R8A8_SRGB || format==VK_FORMAT_R8G8B8A8_SRGB;
}
bool Swapchain::acquire(uint32_t& index) {
    Size size;
    glfwGetFramebufferSize(host.window,&size.w,&size.h);
    if(size.w<=0 || size.h<=0) return false;
    host.wait();
    if(dirty || size.w!=int(extent.width) || size.h!=int(extent.height)) recreate(size);
    auto status=vkAcquireNextImageKHR(host.device,chain,UINT64_MAX,host.acquired,VK_NULL_HANDLE,&index);
    if(status==VK_ERROR_OUT_OF_DATE_KHR) {dirty=true;return false;}
    if(status==VK_SUBOPTIMAL_KHR) dirty=true;
    else check(status,"Acquiring a display image");
    return true;
}
void Swapchain::draw(uint32_t index,Size logical,bool integerScale) const {
    auto cmd=host.cmd;
    VkClearValue black{};
    black.color.float32[3]=1;
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp.renderPass=pass; rp.framebuffer=targets[index]; rp.renderArea.extent=extent;
    rp.clearValueCount=1; rp.pClearValues=&black;
    vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);
    Rect area=viewport({int(extent.width),int(extent.height)},logical,integerScale);
    VkViewport vp{float(area.x),float(area.y),float(area.w),float(area.h),0,1};
    vkCmdSetViewport(cmd,0,1,&vp);
    vkCmdSetScissor(cmd,0,1,&rp.renderArea);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);
    vkCmdDraw(cmd,3,1,0,0);
    vkCmdEndRenderPass(cmd);
}
void Swapchain::present(uint32_t index) {
    host.submit(presented[index]);
    VkPresentInfoKHR show{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    show.waitSemaphoreCount=1; show.pWaitSemaphores=&presented[index];
    show.swapchainCount=1; show.pSwapchains=&chain; show.pImageIndices=&index;
    auto status=vkQueuePresentKHR(host.queue,&show);
    if (status==VK_ERROR_OUT_OF_DATE_KHR || status==VK_SUBOPTIMAL_KHR) dirty=true;
    else check(status,"Presenting a display image");
}
} // namespace px::vk
