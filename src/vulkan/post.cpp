#include "passes.hpp"

namespace px::vk {
namespace {
struct PostParams {
    int32_t w,h;
    float time;
    uint32_t operation;
    std::array<float,12> parameters;
};
static_assert(sizeof(PostParams)==sizeof(Params));
}
void PostProcessPass::prepare(PassContext& c,bool reset) {
    const auto& colors=c.target.upload.colorData;
    c.table=c.copy(Table,colors.data(),colors.size()*4);
    c.buffers.storage(HdrA,c.bytes*4);
    if(c.has(Stage::Radiance) || c.has(Stage::Lens) || c.has(Stage::Indirect) ||
       c.has(Stage::Warp) || c.has(Stage::Gaussian))
        c.buffers.storage(HdrB,c.bytes*4);
    c.buffers.storage(Ldr,c.bytes,true);
    auto& history=c.buffers.storage(History,c.bytes+4);
    if(reset) vkCmdFillBuffer(c.cmd,history.handle,0,VK_WHOLE_SIZE,0);
    if(c.has(Stage::Custom)) {
        for(int i=0;i<c.frame.graph->transients();++i) c.buffers.storage(Role(Transient+i),c.bytes*4);
    }
}
void PostProcessPass::custom(PassContext& c) {
    const Role sceneColor=c.in;
    auto slot=[&](int id){return id<0?sceneColor:Role(Transient+id);};
    int passIndex=GraphFirst;
    for(const auto& step:c.frame.graph->steps()) {
        PostParams user{c.logical.w,c.logical.h,c.frame.fx.time,uint32_t(step.operation),step.parameters};
        vkCmdPushConstants(c.cmd,c.pipelines.layout,stages,0,sizeof(user),&user);
        c.in=slot(step.output);
        c.buffers.bind(Pass(passIndex++),slot(step.input),slot(step.second),sceneColor,c.in);
        vkCmdBindPipeline(c.cmd,VK_PIPELINE_BIND_POINT_COMPUTE,c.pipelines.post(step.shader));
        vkCmdDispatch(c.cmd,(c.logical.w+7)/8,(c.logical.h+7)/8,1);
        if(c.profile) ++c.profile->dispatches;
        c.barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    }
    c.select(0);
}
void PostProcessPass::storeHistory(PassContext& c) {
    c.barrier(compute,transfer,VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT,
              VK_ACCESS_TRANSFER_READ_BIT|VK_ACCESS_TRANSFER_WRITE_BIT);
    VkBufferCopy region{0,4,c.bytes};
    vkCmdCopyBuffer(c.cmd,c.buffers[Ldr].handle,c.buffers[History].handle,1,&region);
}
} // namespace px::vk
