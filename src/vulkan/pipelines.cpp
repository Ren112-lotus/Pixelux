#include "pipelines.hpp"
#include "shaders.hpp"

namespace px::vk {
void PipelineManager::initialize(VkDevice handle) {
    device=handle;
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
void PipelineManager::allocate(std::array<VkDescriptorSet,PassCount>& sets) const {
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool=descriptors; dai.descriptorSetCount=1; dai.pSetLayouts=&setLayout;
    for(auto& set:sets)
        VK_TRY(vkAllocateDescriptorSets(device,&dai,&set));
}
VkPipeline PipelineManager::compute(Pass pass) const {
    if(pass>=Sparks && pass<Bounce) pass=Sparks;
    if(pass==GaussianY) pass=GaussianX;
    if(pass>=FieldFirst && pass<CascadeFirst) pass=FieldFirst;
    if(pass>=CascadeFirst && pass<GraphFirst) pass=CascadeFirst;
    return pipelines.at(pass);
}
VkPipeline PipelineManager::post(const std::shared_ptr<const ComputeShader>& shader) {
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
    try {custom.emplace(shader,handle);}
    catch(...) {vkDestroyPipeline(device,handle,nullptr);throw;}
    return handle;
}
void PipelineManager::display(VkRenderPass pass,VkPipeline& graphics) {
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
void PipelineManager::collect() {
    // The previous fence has signaled. Drop pipelines whose last reference
    // is the renderer cache after a shader hot reload or scene transition.
    std::erase_if(custom,[&](const auto& entry){
        if(entry.first.use_count()!=1) return false;
        vkDestroyPipeline(device,entry.second,nullptr);
        return true;
    });
}
PipelineManager::~PipelineManager() {
    if(!device) return;
    for(auto pipeline:pipelines) vkDestroyPipeline(device,pipeline,nullptr);
    for(auto& [_,handle]:custom) vkDestroyPipeline(device,handle,nullptr);
    vkDestroyPipelineLayout(device,layout,nullptr);
    vkDestroyDescriptorPool(device,descriptors,nullptr);
    vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
}
} // namespace px::vk
