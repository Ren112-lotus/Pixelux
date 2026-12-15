#include "passes.hpp"

namespace px::vk {
void Target::resize(Size size) {
    if(logical==size) return;
    buffers.clear();
    retained.reset();
    fieldValid=false;
    batch={};
    emitters={};
    logical=size;
    initialized=hasHistory=false;
}
void Target::gather(FrameStats& profile) const {
    profile.allocatedBytes+=buffers.allocated();
    if(!initialized || batch.items.empty()) return;
    auto* counts=static_cast<const uint32_t*>(buffers[BinStats].mapped);
    profile.activeTiles+=counts[0];
    profile.visible+=counts[3];
}

void PassContext::barrier(VkPipelineStageFlags from,VkPipelineStageFlags to,
                          VkAccessFlags written,VkAccessFlags next) const {
    VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    m.srcAccessMask=written; m.dstAccessMask=next;
    vkCmdPipelineBarrier(cmd,from,to,0,1,&m,0,nullptr,0,nullptr);
}
void PassContext::dispatch(Pass pass,Role a,Role b,Role c,Role d,uint32_t nx,uint32_t ny,const Buffer* external) {
    buffers.bind(pass,a,b,c,d,external);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipelines.compute(pass));
    vkCmdDispatch(cmd,nx?nx:(logical.w+7)/8,ny?ny:(logical.h+7)/8,1);
    if(profile) ++profile->dispatches;
    barrier(compute,compute,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
}
void PassContext::filter(Pass pass,Role aux) {
    dispatch(pass,in,materials,aux,out);
    std::swap(in,out);
}
void PassContext::select(int index) {
    pc.pass=index;
    vkCmdPushConstants(cmd,pipelines.layout,stages,0,sizeof(pc),&pc);
}

void FrameEncoder::upload(bool srgb,bool pixelPerfect) {
    auto& t=ctx.target;
    auto& frame=ctx.frame;
    auto& fx=frame.fx;
    const auto logical=ctx.logical;
    t.resize(logical);
    if(frame.materials() && frame.materials()->size()!=logical)
        throw std::invalid_argument("Material size differs from drawing resolution");
    if(frame.hasWater() && frame.background().size()!=logical)
        throw std::invalid_argument("Water background size differs from drawing resolution");
    bool reset=!t.initialized || fx.resetHistory || fx.time<t.lastTime;
    float dt=reset?0.f:std::clamp(fx.time-t.lastTime,0.f,.1f);
    t.upload.prepare(frame,dt,reset,t.hasHistory && !reset);
    t.buffers.storage(Empty,16,true);
    SpritePass::prepare(ctx);
    ParticlePass::prepare(ctx,dt,reset);
    lighting.prepare(ctx);
    PostProcessPass::prepare(ctx,reset);
    UICompositePass::prepare(ctx);
    ctx.copy(Controls,&t.upload.data,sizeof(t.upload.data));
    auto water=frame.water();
    ctx.pc={logical.w,logical.h,int(frame.lights().size()),water.y,fx.time,fx.bloom,fx.vignette,
            fx.exposure,water.tint,water.shimmer,water.opacity,water.amplitude,water.shimmerX,0,
            int(srgb),int(!pixelPerfect)};
    ctx.select(0);
    // The fence protects host writes. Transfer and previous frame compute
    // results must be visible before any of this view's shader reads.
    ctx.barrier(transfer|compute,compute,VK_ACCESS_TRANSFER_WRITE_BIT|VK_ACCESS_SHADER_WRITE_BIT,
                VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    t.initialized=true;
    t.lastTime=fx.time;
    t.hasHistory=ctx.has(Stage::History);
}
void FrameEncoder::run(Stage stage,const Target* inset) {
    switch(stage) {
        case Stage::Sprites: SpritePass::draw(ctx);break;
        case Stage::Particles: ParticlePass::draw(ctx);break;
        case Stage::DistanceField: lighting.distance(ctx);break;
        case Stage::Lighting: ctx.dispatch(ScenePass,ctx.colorInput,ctx.materials,ctx.world,HdrA);break;
        case Stage::Indirect: ctx.filter(Bounce,ctx.has(Stage::Particles)?Accum:Empty);break;
        case Stage::Radiance: lighting.radiance(ctx);break;
        case Stage::Exposure: ctx.dispatch(Meter,ctx.in,History,Empty,Empty,1,1);break;
        case Stage::Gaussian:
            ctx.select(1);ctx.filter(GaussianX);
            ctx.select(2);ctx.filter(GaussianY);
            ctx.select(0);break;
        case Stage::Lens: ctx.filter(Lens);break;
        case Stage::Warp: ctx.filter(Warp);break;
        case Stage::Sort: ctx.dispatch(Sort,ctx.in,Empty,Empty,Empty,(ctx.logical.w+63)/64,ctx.logical.h);break;
        case Stage::Custom: PostProcessPass::custom(ctx);break;
        case Stage::Grade: ctx.dispatch(Grade,ctx.in,ctx.table,History,Ldr);break;
        case Stage::History: PostProcessPass::storeHistory(ctx);break;
        case Stage::Composite: UICompositePass::draw(ctx,inset);break;
        default: throw std::logic_error("Invalid compute stage");
    }
}
void FrameEncoder::present(bool readback) {
    VkPipelineStageFlags next=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    VkAccessFlags access=VK_ACCESS_SHADER_READ_BIT;
    if(readback) {next|=VK_PIPELINE_STAGE_HOST_BIT;access|=VK_ACCESS_HOST_READ_BIT;}
    ctx.barrier(compute,next,VK_ACCESS_SHADER_WRITE_BIT,access);
    ctx.pc.w=ctx.target.output.w;
    ctx.pc.h=ctx.target.output.h;
    ctx.select(0);
    ctx.buffers.bind(DisplayPass,Empty,Empty,Empty,ctx.target.screen);
}
} // namespace px::vk
