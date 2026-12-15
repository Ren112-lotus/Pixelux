#pragma once
#include "buffers.hpp"
#include "../gpu_batch.hpp"
#include "../gpu_emitters.hpp"

namespace px::vk {
using Stage=RenderStage;
inline constexpr VkPipelineStageFlags compute=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
inline constexpr VkPipelineStageFlags transfer=VK_PIPELINE_STAGE_TRANSFER_BIT;

// Persistent resources belong to the view, never to a temporary frame.
struct Target final : Owner {
    BufferManager buffers;
    gpu::BatchUpload batch;
    gpu::SettingsUpload upload;
    gpu::EmitterBank emitters;
    Size logical{},output{};
    Role screen=Ldr;
    bool initialized=false,hasHistory=false;
    float lastTime=0;
    std::weak_ptr<const SurfaceMap> retained;
    size_t fieldPrefix=0;
    bool fieldValid=false,fieldGI=false;
    Target(const VulkanDevice& dev,const PipelineManager& lib):buffers(dev,lib) {}
    void resize(Size);
    void gather(FrameStats&) const;
};

// Recording state exists for a single view of a single frame. Resource IDs
// are local to that view, including all ping-pong and user graph slots.
struct PassContext {
    const VulkanDevice& host;
    PipelineManager& pipelines;
    Target& target;
    const Frame& frame;
    const FramePipeline& plan;
    bool secondary;
    FrameStats* profile;
    VkCommandBuffer cmd=host.cmd;
    BufferManager& buffers=target.buffers;
    Size logical=frame.canvas.size();
    size_t bytes=frame.canvas.data().size_bytes();
    Params pc{};
    Role materials=Empty,world=Empty,table=Empty;
    Role colorInput=Layers,in=HdrA,out=HdrB;
    bool has(Stage s) const {return plan.contains(s,secondary);}
    Role copy(Role role,const void* src,size_t bytes) const {return buffers.upload(role,src,bytes,profile);}
    void barrier(VkPipelineStageFlags from,VkPipelineStageFlags to,VkAccessFlags written,VkAccessFlags next) const;
    void dispatch(Pass,Role a,Role b,Role c,Role d,uint32_t nx=0,uint32_t ny=0,const Buffer* external=nullptr);
    void filter(Pass,Role aux=Empty);
    void select(int index);
};
struct SpritePass {
    static void prepare(PassContext&);
    static void draw(PassContext&);
};
struct ParticlePass {
    static void prepare(PassContext&,float dt,bool reset);
    static void draw(PassContext&);
};
struct LightingPass {
    struct Cascade { Role result; uint32_t cols,rows; };
    std::array<Cascade,6> cascades{};
    bool reuseField=false;
    void prepare(PassContext&);
    void distance(PassContext&) const;
    void radiance(PassContext&) const;
};
struct PostProcessPass {
    static void prepare(PassContext&,bool reset);
    static void custom(PassContext&);
    static void storeHistory(PassContext&);
};
struct UICompositePass {
    static void prepare(PassContext&);
    static void draw(PassContext&,const Target* inset);
};
struct FrameEncoder {
    PassContext ctx;
    LightingPass lighting;
    void upload(bool srgb,bool pixelPerfect);
    void run(Stage,const Target* inset);
    void present(bool readback);
};
} // namespace px::vk
