#pragma once
#include "common.hpp"

namespace px::vk {
class PipelineManager final : Owner {
    VkDevice device{};
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool descriptors{};
    std::array<VkPipeline,DisplayPass> pipelines{};
    std::map<std::shared_ptr<const ComputeShader>,VkPipeline> custom;

    template<size_t N> VkShaderModule module(const uint32_t (&code)[N]) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize=sizeof(code);
        info.pCode=code;
        VkShaderModule m{};
        VK_TRY(vkCreateShaderModule(device,&info,nullptr,&m));
        return m;
    }
public:
    VkPipelineLayout layout{};
    void initialize(VkDevice);
    void allocate(std::array<VkDescriptorSet,PassCount>& sets) const;
    VkPipeline compute(Pass pass) const;
    VkPipeline post(const std::shared_ptr<const ComputeShader>& shader);
    void display(VkRenderPass pass,VkPipeline& graphics);
    void collect();
    ~PipelineManager();
};
} // namespace px::vk
