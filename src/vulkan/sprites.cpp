#include "passes.hpp"
#include <cstring>

namespace px::vk {
void SpritePass::prepare(PassContext& c) {
    auto& target=c.target;
    auto& buffers=c.buffers;
    auto& frame=c.frame;
    auto& batch=target.batch;
    auto* profile=c.profile;
    auto pixels=frame.canvas.data();
    auto bytes=c.bytes;
    bool changed=batch.prepare(frame,target.upload.data);
    size_t layerBytes=bytes*(frame.hasWater()?2:1);
    if(!batch.items.empty()) {
        size_t instanceBytes=batch.items.size()*sizeof(gpu::GpuInstance);
        c.copy(Instances,batch.items.data(),instanceBytes);
        buffers.storage(Residents,instanceBytes);
        buffers.storage(Bins,batch.binWords*sizeof(uint32_t));
        buffers.storage(RasterImage,layerBytes);
        auto& atlas=buffers.storage(Atlas,batch.texels*sizeof(Color),true);
        if(changed) {
            batch.copyAtlas(static_cast<Color*>(atlas.mapped));
            if(profile) profile->uploadedBytes+=batch.texels*sizeof(Color);
        }
        if(profile) {
            profile->submitted+=uint32_t(batch.items.size());
            buffers.storage(BinStats,16,true);
        }
    }
    if(profile) profile->uploadedBytes+=layerBytes;
    auto* ptr=static_cast<Color*>(buffers.storage(Layers,layerBytes,true).mapped);
    if(frame.hasWater()) {
        std::memcpy(ptr,frame.background().data().data(),bytes);
        ptr+=pixels.size();
    }
    std::memcpy(ptr,pixels.data(),bytes);
    if(!batch.items.empty()) {
        VkBufferCopy copyLayer{0,0,layerBytes};
        vkCmdCopyBuffer(c.cmd,buffers[Layers].handle,buffers[RasterImage].handle,1,&copyLayer);
        // x = number of non-empty tiles, y = z = 1, w = visible sprites.
        constexpr uint32_t initial[4]={0,1,1,0};
        vkCmdUpdateBuffer(c.cmd,buffers[Bins].handle,0,sizeof(initial),initial);
        vkCmdFillBuffer(c.cmd,buffers[Bins].handle,16,batch.binWords*4-16,0);
    }
}
void SpritePass::draw(PassContext& c) {
    auto& batch=c.target.batch;
    auto& buffers=c.buffers;
    auto cmd=c.cmd;
    auto* profile=c.profile;
    c.dispatch(Cull,Instances,Bins,Empty,Residents,(uint32_t(batch.items.size())+127)/128,1);
    c.barrier(compute,VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT|transfer,VK_ACCESS_SHADER_WRITE_BIT,
            VK_ACCESS_INDIRECT_COMMAND_READ_BIT|VK_ACCESS_TRANSFER_READ_BIT);
    if(profile) {
        VkBufferCopy stats{0,0,16};
        vkCmdCopyBuffer(cmd,buffers[Bins].handle,buffers[BinStats].handle,1,&stats);
        c.barrier(transfer,VK_PIPELINE_STAGE_HOST_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
    }
    buffers.bind(Raster,Residents,Bins,Atlas,RasterImage);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,c.pipelines.compute(Raster));
    vkCmdDispatchIndirect(cmd,buffers[Bins].handle,0);
    if(profile) ++profile->dispatches;
    c.barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
    c.colorInput=RasterImage;
    if(batch.hasSurfaces) c.dispatch(SurfaceRaster,Residents,Bins,Atlas,LitMaterials);
}
} // namespace px::vk
