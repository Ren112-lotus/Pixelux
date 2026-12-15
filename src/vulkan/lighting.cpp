#include "passes.hpp"

namespace px::vk {
void LightingPass::prepare(PassContext& c) {
    auto& target=c.target;
    auto& frame=c.frame;
    auto& batch=target.batch;
    auto& buffers=c.buffers;
    auto& materials=c.materials;
    auto& upload=target.upload;
    auto& fx=frame.fx;
    auto* profile=c.profile;
    auto bytes=c.bytes;
    auto logical=c.logical;
    auto cmd=c.cmd;
    const auto& snapshot=frame.retainedSurface();
    const bool resident=snapshot && target.retained.lock()==snapshot;
    target.retained=snapshot;
    if(resident) {
        materials=Materials;
        if(profile) ++profile->reusedSurfaces;
    } else if(auto* map=frame.materials())
        materials=c.copy(Materials,map->storage().data(),map->storage().size_bytes());
    if(batch.hasSurfaces) {
        buffers.storage(LitMaterials,bytes*4+(upload.data.diagnostics.y?((bytes+15)/16)*16:0));
        if(materials==Materials) {
            VkBufferCopy region{0,0,frame.materials()->storage().size_bytes()};
            vkCmdCopyBuffer(cmd,buffers[Materials].handle,buffers[LitMaterials].handle,1,&region);
        }
        materials=LitMaterials;
    }
    c.world=c.copy(WorldData,upload.worldData.data(),upload.worldData.size()*4);
    const auto& rc=fx.lighting.cascades;
    const bool useGI=c.has(Stage::Radiance);
    const bool useField=c.has(Stage::DistanceField);
    // Only the mask and emission magnitude enter the distance pass. Light
    // positions, grading and moving colors can still change independently.
    const bool fixedField=bool(snapshot) && !batch.hasSurfaces;
    reuseField=useField && fixedField && resident && target.fieldValid &&
        target.fieldPrefix==upload.worldData.size() && target.fieldGI==(rc.strength>0);
    if(reuseField && profile) ++profile->reusedFields;
    target.fieldValid=useField && fixedField;
    target.fieldPrefix=upload.worldData.size();
    target.fieldGI=rc.strength>0;
    if(useField) {
        buffers.storage(SeedA,bytes*2);
        buffers.storage(SeedB,bytes*2);
        VkDeviceSize prefix=upload.worldData.size()*4;
        buffers.storage(SceneField,prefix+bytes*(rc.strength>0?2:1));
        if(prefix) {
            VkBufferCopy region{0,0,prefix};
            vkCmdCopyBuffer(cmd,buffers[WorldData].handle,buffers[SceneField].handle,1,&region);
        }
        c.world=SceneField;
    }
    if(useGI) {
        // Reserve before recording any reads, including on non-power-of-two targets.
        VkDeviceSize sizes[2]{};
        for(int l=0;l<rc.levels;++l) {
            uint32_t pitch=uint32_t(rc.spacing)<<l;
            uint32_t x=(logical.w+pitch-1)/pitch;
            uint32_t y=((logical.h+pitch-1)/pitch)*(4u<<(2*l));
            if((y+7)/8>c.host.properties.limits.maxComputeWorkGroupCount[1] ||
               VkDeviceSize(x)*y*16>c.host.properties.limits.maxStorageBufferRange)
                throw std::length_error("Radiance grid exceeds GPU limits. Increase cascade spacing");
            cascades[l]={l%2?RadB:RadA,(x+7)/8,(y+7)/8};
            sizes[l%2]=std::max(sizes[l%2],VkDeviceSize(x)*y*16);
        }
        buffers.storage(RadA,sizes[0]);
        if(sizes[1]) buffers.storage(RadB,sizes[1]);
    }
}
void LightingPass::distance(PassContext& c) const {
    if(reuseField) return;
    auto logical=c.logical;
    int slot=FieldFirst;
    Role seed=SeedA,scratch=SeedB;
    c.select(-1);
    c.dispatch(Pass(slot++),Empty,c.materials,c.world,seed);
    auto jump=[&](int step) {
        c.select(step);
        c.dispatch(Pass(slot++),seed,c.materials,c.world,scratch);
        std::swap(seed,scratch);
    };
    int step=1;
    while(step<std::max(logical.w,logical.h)) step*=2;
    for(step/=2;step;step/=2) jump(step);
    jump(1);
    c.select(0);
    c.dispatch(Pass(slot),seed,c.materials,c.world,Empty);
}
void LightingPass::radiance(PassContext& c) const {
    const auto& rc=c.frame.fx.lighting.cascades;
    Role previous=Empty;
    for(int l=rc.levels-1;l>=0;--l) {
        auto cascade=cascades[l];
        c.select(l);
        c.dispatch(Pass(CascadeFirst+l),c.in,previous,c.world,cascade.result,cascade.cols,cascade.rows);
        previous=cascade.result;
    }
    c.select(-1);
    c.dispatch(Pass(CascadeFirst+6),c.in,previous,c.world,c.out);
    std::swap(c.in,c.out);
    c.select(0);
}
} // namespace px::vk
