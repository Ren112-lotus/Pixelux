#include "renderer.hpp"
#include "gpu_batch.hpp"
#include <volk.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "shaders.hpp"
#include <chrono>
#include <cstring>
#include <stdexcept>
#include <iostream>

namespace px {
namespace {
void check(VkResult result, const char* op) {
    if (result!=VK_SUCCESS)
        throw std::runtime_error(std::string(op)+" (VkResult "+std::to_string(result)+")");
}
#define VK_TRY(expr) check((expr), #expr)
using gpu::Params;
enum Pass { ScenePass, Cull, Raster, SurfaceRaster, Sparks, Bounce, Meter, GaussianX, GaussianY, Lens, Warp, Sort, Grade, CompositeUI,
            FieldFirst, CascadeFirst=FieldFirst+16, GraphFirst=CascadeFirst+7,
            DisplayPass=GraphFirst+RenderPlan::capacity, PassCount };
enum Role { Empty, Controls, Layers, Materials, WorldData, Table, State, Accum, HdrA, HdrB,
            History, Ldr, HighDpi, Final, Instances, Residents, Bins, Atlas, RasterImage, BinStats,
            LitMaterials, SceneField, SeedA, SeedB, RadA, RadB, Transient, BufferCount=Transient+RenderPlan::capacity };
struct PostParams {
    int32_t w,h;
    float time;
    uint32_t operation;
    std::array<float,12> parameters;
};
static_assert(sizeof(PostParams)==sizeof(Params));
constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
constexpr uint32_t queryCount=7;
struct Buffer {
    VkBuffer handle{};
    VkDeviceMemory memory{};
    void* mapped{};
    VkDeviceSize bytes{};
};
} // namespace

struct Renderer::Impl {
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
    FrameStats* profile=nullptr;
    void stamp(uint32_t index) const {
        if(profile && timestamps)
            vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,timestamps,index);
    }
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    std::array<VkPipeline,DisplayPass> pipelines{};
    std::map<std::shared_ptr<const ComputeShader>,VkPipeline> custom;
    VkPipeline graphics{};
    VkSwapchainKHR chain{};
    VkFormat format{};
    VkExtent2D extent{};
    VkRenderPass pass{};
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> targets;
    std::vector<VkSemaphore> presented;
    // Each view has separate resource bindings. Reusing a descriptor set between
    // the two recordings would also change what the earlier dispatch reads.
    struct Target {
        std::array<VkDescriptorSet,PassCount> sets{};
        std::array<Buffer,BufferCount> buffers{};
        gpu::BatchUpload batch;
        Size logical{},output{};
        Role screen=Ldr;
        bool initialized=false,hasHistory=false;
        float lastTime=0;
        uint32_t population=0,seed=0;
    } primary,secondary;
    gpu::SettingsUpload upload;
    bool dirty=true;

    void start(GLFWwindow* handle);
    void createPipelines();
    void makeSwapchain(Size windowSize);
    void dropSwapchain();
    Buffer& storage(Target& target,Role role,VkDeviceSize bytes,bool host=false);
    void bind(Target& target,Pass pass,Role a,Role b,Role c,Role d);
    void freeBuffers(Target& target);
    VkPipeline pipeline(const std::shared_ptr<const ComputeShader>& shader);
    Params scene(Target& target,const Frame& frame,bool pixelPerfect);
    void record(const Frame& frame,uint32_t index,bool integerScale,bool pixelPerfect,bool capture);
    bool present(const Frame& frame,bool integerScale,bool pixelPerfect,const std::filesystem::path& capture,
                 const Readback& readback,FrameStats* stats);
    ~Impl();

    template<size_t N> VkShaderModule module(const uint32_t (&code)[N]) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize=sizeof(code);
        info.pCode=code;
        VkShaderModule m{};
        VK_TRY(vkCreateShaderModule(device,&info,nullptr,&m));
        return m;
    }
};

void Renderer::Impl::start(GLFWwindow* handle) {
    window=handle;
    VK_TRY(volkInitialize());
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName="Pixelux";
    app.pEngineName="Pixelux";
    app.engineVersion=VK_MAKE_VERSION(6,0,0);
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
    std::array<VkDescriptorSetLayoutBinding,5> bindings{};
    for (uint32_t i=0;i<4;++i)
        bindings[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,i==3?stages:VkShaderStageFlags(VK_SHADER_STAGE_COMPUTE_BIT),nullptr};
    bindings[4]={4,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo ds{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    ds.bindingCount=uint32_t(bindings.size()); ds.pBindings=bindings.data();
    VK_TRY(vkCreateDescriptorSetLayout(device,&ds,nullptr,&setLayout));
    VkDescriptorPoolSize poolSizes[]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,8*PassCount},
                                     {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,2*PassCount}};
    VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dp.maxSets=2*PassCount; dp.poolSizeCount=2; dp.pPoolSizes=poolSizes;
    VK_TRY(vkCreateDescriptorPool(device,&dp,nullptr,&descriptors));
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool=descriptors; dai.descriptorSetCount=1; dai.pSetLayouts=&setLayout;
    for(auto* target:{&primary,&secondary}) for(auto& set:target->sets)
        VK_TRY(vkAllocateDescriptorSets(device,&dai,&set));
    VkPushConstantRange constants{stages,0,sizeof(Params)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount=1; pl.pSetLayouts=&setLayout;
    pl.pushConstantRangeCount=1; pl.pPushConstantRanges=&constants;
    VK_TRY(vkCreatePipelineLayout(device,&pl,nullptr,&layout));

    VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cp.layout=layout;
    cp.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
    cp.stage.pName="main";
    auto build=[&](Pass pass,const auto& code) {
        cp.stage.module=module(code);
        auto result=vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&cp,nullptr,&pipelines[pass]);
        vkDestroyShaderModule(device,cp.stage.module,nullptr);
        check(result,"Creating Vulkan compute pipeline");
    };
    build(Cull,cull_comp); build(Raster,raster_comp); build(SurfaceRaster,material_comp);
    build(ScenePass,world_comp); build(Sparks,particles_comp); build(Bounce,indirect_comp);
    build(GaussianX,gaussian_comp);
    build(Meter,meter_comp); build(Lens,lens_comp); build(Warp,warp_comp);
    build(Sort,sort_comp); build(Grade,grade_comp); build(CompositeUI,overlay_comp);
    build(FieldFirst,distance_comp); build(CascadeFirst,radiance_comp); build(GraphFirst,post_comp);
}

VkPipeline Renderer::Impl::pipeline(const std::shared_ptr<const ComputeShader>& shader) {
    if(!shader) return pipelines[GraphFirst];
    if(auto it=custom.find(shader);it!=custom.end()) return it->second;
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.pCode=shader->words().data();
    info.codeSize=shader->words().size_bytes();
    VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cp.layout=layout;
    cp.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
    cp.stage.pName="main";
    VK_TRY(vkCreateShaderModule(device,&info,nullptr,&cp.stage.module));
    VkPipeline handle{};
    auto result=vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&cp,nullptr,&handle);
    vkDestroyShaderModule(device,cp.stage.module,nullptr);
    check(result,"Creating custom post pipeline");
    custom.emplace(shader,handle);
    return handle;
}

void Renderer::Impl::createPipelines() {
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

    VkPipelineShaderStageCreateInfo shaders[2]{};
    for (auto& s:shaders) { s.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; s.pName="main"; }
    shaders[0].stage=VK_SHADER_STAGE_VERTEX_BIT; shaders[0].module=module(present_vert);
    shaders[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;
    try { shaders[1].module=module(present_frag); }
    catch (...) { vkDestroyShaderModule(device,shaders[0].module,nullptr); throw; }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount=1; vp.scissorCount=1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode=VK_POLYGON_MODE_FILL; rs.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ca{};
    ca.colorWriteMask=0xf;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount=1; cb.pAttachments=&ca;
    VkDynamicState dynamic[]{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    ds.dynamicStateCount=2; ds.pDynamicStates=dynamic;
    VkGraphicsPipelineCreateInfo create{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    create.stageCount=2; create.pStages=shaders; create.pVertexInputState=&vi;
    create.pInputAssemblyState=&ia; create.pViewportState=&vp; create.pRasterizationState=&rs;
    create.pMultisampleState=&ms; create.pColorBlendState=&cb; create.pDynamicState=&ds;
    create.layout=layout; create.renderPass=pass;
    auto result=vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&graphics);
    for (auto& s:shaders) vkDestroyShaderModule(device,s.module,nullptr);
    check(result,"Creating Vulkan display pipeline");
}

void Renderer::Impl::makeSwapchain(Size s) {
    VK_TRY(vkDeviceWaitIdle(device));
    dropSwapchain();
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
    createPipelines();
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
void Renderer::Impl::dropSwapchain() {
    for (auto x:presented) vkDestroySemaphore(device,x,nullptr);
    for (auto x:targets) vkDestroyFramebuffer(device,x,nullptr);
    for (auto x:views) vkDestroyImageView(device,x,nullptr);
    targets.clear(); views.clear(); presented.clear();
    vkDestroyPipeline(device,graphics,nullptr);
    vkDestroyRenderPass(device,pass,nullptr);
    vkDestroySwapchainKHR(device,chain,nullptr);
    graphics=VK_NULL_HANDLE; pass=VK_NULL_HANDLE; chain=VK_NULL_HANDLE;
}

Buffer& Renderer::Impl::storage(Target& target,Role role,VkDeviceSize bytes,bool host) {
    auto& b=target.buffers[role];
    bytes=std::max<VkDeviceSize>(bytes,16);
    if(bytes<=b.bytes) return b;
    if(bytes>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Vulkan device storage buffer limit exceeded");
    if(b.mapped) vkUnmapMemory(device,b.memory);
    vkDestroyBuffer(device,b.handle,nullptr);
    vkFreeMemory(device,b.memory,nullptr);
    b={};
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size=bytes;
    ci.usage=role==Controls?VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT:
        (VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if(role==Bins) ci.usage|=VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    VK_TRY(vkCreateBuffer(device,&ci,nullptr,&b.handle));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device,b.handle,&req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu,&props);
    VkMemoryPropertyFlags flags=host ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
                                     : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    uint32_t type=0;
    for (;type<props.memoryTypeCount;++type)
        if ((req.memoryTypeBits&(1u<<type)) && (props.memoryTypes[type].propertyFlags&flags)==flags) break;
    if (type==props.memoryTypeCount) throw std::runtime_error("No suitable Vulkan buffer memory");
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize=req.size; ai.memoryTypeIndex=type;
    VK_TRY(vkAllocateMemory(device,&ai,nullptr,&b.memory));
    VK_TRY(vkBindBufferMemory(device,b.handle,b.memory,0));
    b.bytes=bytes;
    if (host) VK_TRY(vkMapMemory(device,b.memory,0,bytes,0,&b.mapped));
    return b;
}
void Renderer::Impl::freeBuffers(Target& target) {
    target.batch.textures.clear();
    target.batch.materials.clear();
    for (auto& b:target.buffers) {
        if (b.mapped) vkUnmapMemory(device,b.memory);
        vkDestroyBuffer(device,b.handle,nullptr);
        vkFreeMemory(device,b.memory,nullptr);
        b={};
    }
}
void Renderer::Impl::bind(Target& target,Pass pass,Role a,Role b,Role c,Role d) {
    // Each pass owns a descriptor set. No in-flight set is modified as we record
    // new commands, even when a stage aliases one of the HDR scratch buffers.
    auto& sets=target.sets;
    Role slots[]={a,b,c,d,Controls};
    VkDescriptorBufferInfo infos[5]{};
    VkWriteDescriptorSet writes[5]{};
    for (uint32_t i=0;i<5;++i) {
        const auto& mem=pass==CompositeUI && i==2 && upload.data.viewInfo.x
                     ? secondary.buffers[secondary.screen] : target.buffers[slots[i]];
        infos[i]={mem.handle,0,mem.bytes};
        auto& write=writes[i];
        write.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet=sets[pass]; write.dstBinding=i; write.descriptorCount=1;
        write.descriptorType=i==4?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo=&infos[i];
    }
    vkUpdateDescriptorSets(device,5,writes,0,nullptr);
    VkPipelineBindPoint point=pass==DisplayPass?VK_PIPELINE_BIND_POINT_GRAPHICS:VK_PIPELINE_BIND_POINT_COMPUTE;
    vkCmdBindDescriptorSets(cmd,point,layout,0,1,&sets[pass],0,nullptr);
}
Params Renderer::Impl::scene(Target& target,const Frame& frame,bool pixelPerfect) {
    auto& buffers=target.buffers;
    auto& logical=target.logical;
    auto& output=target.output;
    auto& screen=target.screen;
    if(logical!=frame.canvas.size()) {
        freeBuffers(target);
        logical=frame.canvas.size();
        target.initialized=false;
        target.hasHistory=false;
    }
    const auto& fx=frame.fx;
    const auto& emitter=fx.particles;
    auto pixels=frame.canvas.data();
    const auto bytes=pixels.size_bytes();
    bool reset=!target.initialized || fx.resetHistory || fx.time<target.lastTime;
    bool freshParticles=reset || target.population!=emitter.count || target.seed!=emitter.seed;
    float dt=reset?0.f:std::clamp(fx.time-target.lastTime,0.f,.1f);
    upload.prepare(frame,dt,reset,target.hasHistory && !reset,freshParticles);
    if(frame.materials() && frame.materials()->size()!=logical)
        throw std::invalid_argument("Material size differs from drawing resolution");
    if(frame.hasWater() && frame.background().size()!=logical)
        throw std::invalid_argument("Water background size differs from drawing resolution");

    // Allocate optional resources on first use, retaining capacity until resize.
    storage(target,Empty,16,true);
    auto copy=[&](Role slot,const void* source,size_t length) {
        if(!length) return Empty;
        std::memcpy(storage(target,slot,length,true).mapped,source,length);
        if(profile) profile->uploadedBytes+=length;
        return slot;
    };
    auto& batch=target.batch;
    bool changed=batch.prepare(frame,upload.data);
    size_t layerBytes=bytes*(frame.hasWater()?2:1);
    if(!batch.items.empty()) {
        size_t instanceBytes=batch.items.size()*sizeof(gpu::GpuInstance);
        copy(Instances,batch.items.data(),instanceBytes);
        storage(target,Residents,instanceBytes);
        storage(target,Bins,batch.binWords*sizeof(uint32_t));
        storage(target,RasterImage,layerBytes);
        auto& atlas=storage(target,Atlas,batch.texels*sizeof(Color),true);
        if(changed) {
            batch.copyAtlas(static_cast<Color*>(atlas.mapped));
            if(profile) profile->uploadedBytes+=batch.texels*sizeof(Color);
        }
        if(profile) {
            profile->submitted+=uint32_t(batch.items.size());
            storage(target,BinStats,16,true);
        }
    }
    if(profile) profile->uploadedBytes+=layerBytes;
    copy(Controls,&upload.data,sizeof(upload.data));
    auto* ptr=static_cast<Color*>(storage(target,Layers,layerBytes,true).mapped);
    if(frame.hasWater()) {
        std::memcpy(ptr,frame.background().data().data(),bytes);
        ptr+=pixels.size();
    }
    std::memcpy(ptr,pixels.data(),bytes);
    Role materials=Empty;
    if(auto* map=frame.materials()) materials=copy(Materials,map->pixels().data(),map->pixels().size_bytes());
    if(batch.hasSurfaces) {
        storage(target,LitMaterials,bytes*4);
        if(materials==Materials) {
            VkBufferCopy region{0,0,bytes*4};
            vkCmdCopyBuffer(cmd,buffers[Materials].handle,buffers[LitMaterials].handle,1,&region);
        }
        materials=LitMaterials;
    }
    Role world=copy(WorldData,upload.worldData.data(),upload.worldData.size()*4);
    const auto& rc=fx.lighting.cascades;
    const bool useGI=rc.strength>0 && !fx.lighting.showDistance;
    const bool useField=useGI || fx.lighting.sdfShadows || fx.lighting.showDistance;
    if(useField) {
        storage(target,SeedA,bytes*2);
        storage(target,SeedB,bytes*2);
        VkDeviceSize prefix=upload.worldData.size()*4;
        storage(target,SceneField,prefix+bytes*(rc.strength>0?2:1));
        if(prefix) {
            VkBufferCopy region{0,0,prefix};
            vkCmdCopyBuffer(cmd,buffers[WorldData].handle,buffers[SceneField].handle,1,&region);
        }
        world=SceneField;
    }
    struct Cascade { Role result; uint32_t cols,rows; };
    std::array<Cascade,6> cascades{};
    if(useGI) {
        // Reserve before recording any reads, including on non-power-of-two targets.
        VkDeviceSize sizes[2]{};
        for(int l=0;l<rc.levels;++l) {
            uint32_t pitch=uint32_t(rc.spacing)<<l;
            uint32_t x=(logical.w+pitch-1)/pitch;
            uint32_t y=((logical.h+pitch-1)/pitch)*(4u<<(2*l));
            if((y+7)/8>properties.limits.maxComputeWorkGroupCount[1] ||
               VkDeviceSize(x)*y*16>properties.limits.maxStorageBufferRange)
                throw std::length_error("Radiance grid exceeds GPU limits. Increase cascade spacing");
            cascades[l]={l%2?RadB:RadA,(x+7)/8,(y+7)/8};
            sizes[l%2]=std::max(sizes[l%2],VkDeviceSize(x)*y*16);
        }
        storage(target,RadA,sizes[0]);
        if(sizes[1]) storage(target,RadB,sizes[1]);
    }
    Role table=copy(Table,upload.colorData.data(),upload.colorData.size()*4);
    storage(target,HdrA,bytes*4);
    if(useGI || upload.lens || upload.indirect || upload.distort || fx.optics.gaussian>0) storage(target,HdrB,bytes*4);
    storage(target,Ldr,bytes,true);
    storage(target,History,bytes+4);
    screen=Ldr;
    output=frame.outputSize();
    if(auto* overlay=frame.overlayImage()) copy(HighDpi,overlay->data().data(),overlay->data().size_bytes());
    if(frame.overlayImage() || frame.viewImage()) {
        storage(target,Final,size_t(output.w)*output.h*sizeof(Color),true);
        screen=Final;
    }
    if(emitter.count) {
        storage(target,State,32*emitter.count);
        storage(target,Accum,bytes*4);
    }

    auto water=frame.water();
    bool srgb=format==VK_FORMAT_B8G8R8A8_SRGB || format==VK_FORMAT_R8G8B8A8_SRGB;
    Params pc{logical.w,logical.h,int(frame.lights().size()),water.y,fx.time,fx.bloom,fx.vignette,
              fx.exposure,water.tint,water.shimmer,water.opacity,water.amplitude,water.shimmerX,0,
              int(srgb),int(!pixelPerfect)};
    vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);

    // One frame in flight. The fence protects host updates. Explicit dependencies
    // cover previous frame history, particle state, in-place sorting and ping-pong.
    constexpr VkPipelineStageFlags compute=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    constexpr VkPipelineStageFlags transfer=VK_PIPELINE_STAGE_TRANSFER_BIT;
    auto barrier=[&](VkPipelineStageFlags from,VkPipelineStageFlags to,
                     VkAccessFlags written,VkAccessFlags next) {
        VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        m.srcAccessMask=written; m.dstAccessMask=next;
        vkCmdPipelineBarrier(cmd,from,to,0,1,&m,0,nullptr,0,nullptr);
    };
    if(!batch.items.empty()) {
        VkBufferCopy copyLayer{0,0,layerBytes};
        vkCmdCopyBuffer(cmd,buffers[Layers].handle,buffers[RasterImage].handle,1,&copyLayer);
        // x = number of non-empty tiles, y = z = 1, w = visible sprites.
        constexpr uint32_t initial[4]={0,1,1,0};
        vkCmdUpdateBuffer(cmd,buffers[Bins].handle,0,sizeof(initial),initial);
        vkCmdFillBuffer(cmd,buffers[Bins].handle,16,batch.binWords*4-16,0);
    }
    if(reset) vkCmdFillBuffer(cmd,buffers[History].handle,0,VK_WHOLE_SIZE,0);
    if(emitter.count) vkCmdFillBuffer(cmd,buffers[Accum].handle,0,bytes*4,0);
    barrier(transfer|compute,compute,VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT,
            VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    uint32_t groupsX=(logical.w+7)/8,groupsY=(logical.h+7)/8;
    auto dispatch=[&](Pass pass,Role a,Role b,Role c,Role d,uint32_t nx=0,uint32_t ny=0) {
        bind(target,pass,a,b,c,d);
        Pass program=pass==GaussianY?GaussianX:pass;
        if(pass>=FieldFirst && pass<CascadeFirst) program=FieldFirst;
        if(pass>=CascadeFirst && pass<GraphFirst) program=CascadeFirst;
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipelines[program]);
        vkCmdDispatch(cmd,nx?nx:groupsX,ny?ny:groupsY,1);
        if(profile) ++profile->dispatches;
        barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    };
    Role colorInput=Layers;
    if(!batch.items.empty()) {
        dispatch(Cull,Instances,Bins,Empty,Residents,(uint32_t(batch.items.size())+127)/128,1);
        barrier(compute,VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT|transfer,VK_ACCESS_SHADER_WRITE_BIT,
                VK_ACCESS_INDIRECT_COMMAND_READ_BIT|VK_ACCESS_TRANSFER_READ_BIT);
        if(profile) {
            VkBufferCopy stats{0,0,16};
            vkCmdCopyBuffer(cmd,buffers[Bins].handle,buffers[BinStats].handle,1,&stats);
            barrier(transfer,VK_PIPELINE_STAGE_HOST_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
        }
        bind(target,Raster,Residents,Bins,Atlas,RasterImage);
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipelines[Raster]);
        vkCmdDispatchIndirect(cmd,buffers[Bins].handle,0);
        if(profile) ++profile->dispatches;
        barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
        colorInput=RasterImage;
        if(batch.hasSurfaces) dispatch(SurfaceRaster,Residents,Bins,Atlas,LitMaterials);
    }
    if(emitter.count) dispatch(Sparks,State,materials,Accum,Empty,(emitter.count+127)/128,1);
    if(&target==&primary) stamp(2);
    auto selectPass=[&](int index) {
        pc.pass=index;
        vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
    };
    if(useField) {
        int slot=FieldFirst;
        Role seed=SeedA,scratch=SeedB;
        selectPass(-1);
        dispatch(Pass(slot++),Empty,materials,world,seed);
        auto jump=[&](int step) {
            selectPass(step);
            dispatch(Pass(slot++),seed,materials,world,scratch);
            std::swap(seed,scratch);
        };
        int step=1;
        while(step<std::max(logical.w,logical.h)) step*=2;
        for(step/=2;step;step/=2) jump(step);
        jump(1);
        selectPass(0);
        dispatch(Pass(slot),seed,materials,world,Empty);
    }
    dispatch(ScenePass,colorInput,materials,world,HdrA);
    if(&target==&primary) stamp(3);
    Role in=HdrA,out=HdrB;
    auto filter=[&](Pass pass,Role aux) {
        dispatch(pass,in,materials,aux,out);
        std::swap(in,out);
    };
    if(upload.indirect) filter(Bounce,emitter.count?Accum:Empty);
    if(useGI) {
        Role previous=Empty;
        for(int l=rc.levels-1;l>=0;--l) {
            auto cascade=cascades[l];
            selectPass(l);
            dispatch(Pass(CascadeFirst+l),in,previous,world,cascade.result,cascade.cols,cascade.rows);
            previous=cascade.result;
        }
        selectPass(-1);
        dispatch(Pass(CascadeFirst+6),in,previous,world,out);
        std::swap(in,out);
        selectPass(0);
    }
    if(&target==&primary) stamp(4);
    if(fx.grade.autoExposure>0) dispatch(Meter,in,History,Empty,Empty,1,1);
    if(fx.optics.gaussian>0) {
        pc.pass=1;
        vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
        filter(GaussianX,Empty);
        pc.pass=2;
        vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
        filter(GaussianY,Empty);
        pc.pass=0;
        vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
    }
    if(upload.lens) filter(Lens,Empty);
    if(upload.distort) filter(Warp,Empty);
    if(upload.sort) dispatch(Sort,in,Empty,Empty,Empty,(logical.w+63)/64,logical.h);
    if(frame.graph && !frame.graph->steps().empty()) {
        const Role sceneColor=in;
        auto slot=[&](int id){return id<0?sceneColor:Role(Transient+id);};
        for(int i=0;i<frame.graph->transients();++i) storage(target,slot(i),bytes*4);
        int passIndex=GraphFirst;
        for(const auto& step:frame.graph->steps()) {
            PostParams user{logical.w,logical.h,fx.time,uint32_t(step.operation),step.parameters};
            vkCmdPushConstants(cmd,layout,stages,0,sizeof(user),&user);
            in=slot(step.output);
            bind(target,Pass(passIndex++),slot(step.input),slot(step.second),sceneColor,in);
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline(step.shader));
            vkCmdDispatch(cmd,groupsX,groupsY,1);
            if(profile) ++profile->dispatches;
            barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
        }
        vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
    }
    dispatch(Grade,in,table,History,Ldr);
    if(upload.history) {
        barrier(compute,transfer,VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT,
                VK_ACCESS_TRANSFER_READ_BIT|VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferCopy region{0,4,bytes};
        vkCmdCopyBuffer(cmd,buffers[Ldr].handle,buffers[History].handle,1,&region);
    }
    if(screen==Final) dispatch(CompositeUI,Ldr,frame.overlayImage()?HighDpi:Empty,Empty,Final,(output.w+7)/8,(output.h+7)/8);
    target.initialized=true;
    target.population=emitter.count;
    target.seed=emitter.seed;
    target.lastTime=fx.time;
    target.hasHistory=upload.history;
    pc.w=output.w;pc.h=output.h;
    return pc;
}

void Renderer::Impl::record(const Frame& frame,uint32_t index,bool integerScale,bool pixelPerfect,bool capture) {
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_TRY(vkResetCommandBuffer(cmd,0));
    // The previous fence has signaled. Drop pipelines whose last reference
    // is the renderer cache after a shader hot reload or scene transition.
    std::erase_if(custom,[&](const auto& entry){
        if(entry.first.use_count()!=1) return false;
        vkDestroyPipeline(device,entry.second,nullptr);
        return true;
    });
    VK_TRY(vkBeginCommandBuffer(cmd,&begin));
    if(profile && timestamps) {
        vkCmdResetQueryPool(cmd,timestamps,0,queryCount);
        vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,timestamps,0);
    }
    if(auto* view=frame.viewImage()) {
        if(view->viewImage()) throw std::invalid_argument("Offscreen views cannot be nested");
        scene(secondary,*view,pixelPerfect);
    } else {
        secondary.initialized=false;
        secondary.hasHistory=false;
    }
    stamp(1);
    auto pc=scene(primary,frame,pixelPerfect);
    stamp(5);
    VkPipelineStageFlags next=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    VkAccessFlags access=VK_ACCESS_SHADER_READ_BIT;
    if(capture) { next|=VK_PIPELINE_STAGE_HOST_BIT; access|=VK_ACCESS_HOST_READ_BIT; }
    VkMemoryBarrier ready{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    ready.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;ready.dstAccessMask=access;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,next,0,1,&ready,0,nullptr,0,nullptr);
    vkCmdPushConstants(cmd,layout,stages,0,sizeof(pc),&pc);
    bind(primary,DisplayPass,Empty,Empty,Empty,primary.screen);
    VkClearValue black{};
    black.color.float32[3]=1;
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp.renderPass=pass; rp.framebuffer=targets[index]; rp.renderArea.extent=extent;
    rp.clearValueCount=1; rp.pClearValues=&black;
    vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);
    Rect area=viewport({int(extent.width),int(extent.height)},primary.logical,integerScale);
    VkViewport vp{float(area.x),float(area.y),float(area.w),float(area.h),0,1};
    vkCmdSetViewport(cmd,0,1,&vp);
    vkCmdSetScissor(cmd,0,1,&rp.renderArea);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);
    vkCmdDraw(cmd,3,1,0,0);
    vkCmdEndRenderPass(cmd);
    stamp(6);
    VK_TRY(vkEndCommandBuffer(cmd));
}
bool Renderer::Impl::present(const Frame& frame,bool integerScale,bool pixelPerfect,
                             const std::filesystem::path& capture,const Readback& readback,FrameStats* stats) {
    profile=stats;
    Size size;
    glfwGetFramebufferSize(window,&size.w,&size.h);
    if (size.w<=0 || size.h<=0) return false;
    VK_TRY(vkWaitForFences(device,1,&finished,VK_TRUE,UINT64_MAX));
    if (dirty || size.w!=int(extent.width) || size.h!=int(extent.height)) makeSwapchain(size);
    uint32_t index;
    auto status=vkAcquireNextImageKHR(device,chain,UINT64_MAX,acquired,VK_NULL_HANDLE,&index);
    if (status==VK_ERROR_OUT_OF_DATE_KHR) { dirty=true; return false; }
    if (status==VK_SUBOPTIMAL_KHR) dirty=true;
    else check(status,"Acquiring a display image");
    using Clock=std::chrono::steady_clock;
    auto begin=profile?Clock::now():Clock::time_point{};
    record(frame,index,integerScale,pixelPerfect,!capture.empty() || readback);
    if(profile) profile->recordMs=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
    VK_TRY(vkResetFences(device,1,&finished));
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount=1; submit.pWaitSemaphores=&acquired; submit.pWaitDstStageMask=&wait;
    submit.commandBufferCount=1; submit.pCommandBuffers=&cmd;
    submit.signalSemaphoreCount=1; submit.pSignalSemaphores=&presented[index];
    VK_TRY(vkQueueSubmit(queue,1,&submit,finished));
    VkPresentInfoKHR show{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    show.waitSemaphoreCount=1; show.pWaitSemaphores=&presented[index];
    show.swapchainCount=1; show.pSwapchains=&chain; show.pImageIndices=&index;
    status=vkQueuePresentKHR(queue,&show);
    if (status==VK_ERROR_OUT_OF_DATE_KHR || status==VK_SUBOPTIMAL_KHR) dirty=true;
    else check(status,"Presenting a display image");
    auto output=primary.output;
    auto* pixels=static_cast<const Color*>(primary.buffers[primary.screen].mapped);
    if (!capture.empty() || readback || profile) {
        VK_TRY(vkWaitForFences(device,1,&finished,VK_TRUE,UINT64_MAX));
        if(readback) readback(output,{pixels,size_t(output.w)*output.h});
    }
    if(profile) {
        for(auto* target:{&primary,&secondary}) {
            for(auto& buf:target->buffers) profile->allocatedBytes+=buf.bytes;
            if(!target->initialized || target->batch.items.empty()) continue;
            auto* counts=static_cast<uint32_t*>(target->buffers[BinStats].mapped);
            profile->activeTiles+=counts[0];
            profile->visible+=counts[3];
        }
        if(timestamps) {
            uint64_t times[queryCount]{};
            VK_TRY(vkGetQueryPoolResults(device,timestamps,0,queryCount,sizeof(times),times,sizeof(uint64_t),
                                        VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT));
            auto mask=timestampBits>=64?UINT64_MAX:((uint64_t(1)<<timestampBits)-1);
            auto ms=[&](int i,int j) {
                return double((times[j]-times[i])&mask)*properties.limits.timestampPeriod/1.e6;
            };
            profile->gpuMs=ms(0,6);
            profile->gpu={ms(0,1),ms(1,2),ms(2,3),ms(3,4),ms(4,5),ms(5,6)};
        }
    }
    if (!capture.empty()) {
        Sprite shot{output.w,output.h,{}};
        shot.pixels.resize(size_t(output.w)*output.h);
        std::memcpy(shot.pixels.data(),pixels,shot.pixels.size()*sizeof(Color));
        shot.save(capture);
        std::cout<<"Saved "<<capture<<" ("<<output.w<<" x "<<output.h<<")\n";
    }
    return true;
}

Renderer::Impl::~Impl() {
    if (device) {
        vkDeviceWaitIdle(device);
        dropSwapchain();
        freeBuffers(primary);freeBuffers(secondary);
        for(auto pipeline:pipelines) vkDestroyPipeline(device,pipeline,nullptr);
        for(auto& [_,handle]:custom) vkDestroyPipeline(device,handle,nullptr);
        vkDestroyPipelineLayout(device,layout,nullptr);
        vkDestroyDescriptorPool(device,descriptors,nullptr);
        vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
        vkDestroyQueryPool(device,timestamps,nullptr);
        vkDestroyFence(device,finished,nullptr);
        vkDestroySemaphore(device,acquired,nullptr);
        vkDestroyCommandPool(device,commandPool,nullptr);
        vkDestroyDevice(device,nullptr);
    }
    if (surface) vkDestroySurfaceKHR(instance,surface,nullptr);
    if (instance) vkDestroyInstance(instance,nullptr);
}
Renderer::Renderer(GLFWwindow* w):impl(std::make_unique<Impl>()) { impl->start(w); }
Renderer::~Renderer()=default;
const char* Renderer::gpu() const { return impl->properties.deviceName; }
bool Renderer::present(const Frame& f,bool integerScale,bool pixelPerfect,const std::filesystem::path& capture,
                       const Readback& readback,FrameStats* stats) {
    return impl->present(f,integerScale,pixelPerfect,capture,readback,stats);
}
} // namespace px
