#include "renderer.hpp"
#include "vulkan/passes.hpp"
#include "vulkan/swapchain.hpp"
#include <chrono>
#include <cstring>
#include <iostream>
#include <optional>

namespace px {
struct Renderer::Impl {
    vk::VulkanDevice host;
    vk::PipelineManager pipelines;
    vk::Swapchain swapchain{host,pipelines};
    vk::Target main{host,pipelines},inset{host,pipelines};

    void start(GLFWwindow* window) {
        host.initialize(window);
        pipelines.initialize(host.device);
        main.buffers.initialize();
        inset.buffers.initialize();
    }
    ~Impl() {
        // Resource owners are destroyed in reverse order after the queue drains.
        if(host.device) vkDeviceWaitIdle(host.device);
    }
    void record(const Frame& frame,uint32_t index,bool integerScale,bool pixelPerfect,bool capture,
                FrameStats* profile) {
        using S=RenderStage;
        auto plan=FramePipeline::compile(frame);
        vk::FrameEncoder primary{{host,pipelines,main,frame,plan,false,profile}};
        std::optional<vk::FrameEncoder> secondary;
        if(auto* view=frame.viewImage())
            secondary.emplace(vk::PassContext{host,pipelines,inset,*view,plan,true,profile});
        else if(inset.initialized) inset.resize({});
        host.begin(profile!=nullptr);
        pipelines.collect();
        for(auto step:plan.steps()) {
            auto& encoder=step.secondary?*secondary:primary;
            auto stage=step.stage;
            uint32_t before=profile?profile->dispatches:0;
            if(profile && !step.secondary) {
                if(stage==S::Upload) host.stamp(1);
                if(stage==S::DistanceField || (stage==S::Lighting && !plan.contains(S::DistanceField))) host.stamp(2);
                if(stage==S::Present) host.stamp(5);
            }
            if(stage==S::Upload) encoder.upload(swapchain.srgb(),pixelPerfect);
            else if(stage==S::Present) {
                primary.present(capture);
                swapchain.draw(index,main.logical,integerScale);
            } else encoder.run(stage,!step.secondary && secondary?&inset:nullptr);
            if(!profile) continue;
            profile->scheduledStages|=step.bit();
            profile->stageDispatches[unsigned(stage)]+=profile->dispatches-before;
            if(step.secondary) continue;
            if(stage==S::Lighting) host.stamp(3);
            if(stage==S::Radiance || (!plan.contains(S::Radiance) &&
               (stage==S::Indirect || (stage==S::Lighting && !plan.contains(S::Indirect))))) host.stamp(4);
            if(stage==S::Present) host.stamp(6);
        }
    }
    bool present(const Frame& frame,bool integerScale,bool pixelPerfect,
                 const std::filesystem::path& capture,const Readback& readback,FrameStats* profile) {
        uint32_t index=0;
        if(!swapchain.acquire(index)) return false;
        using Clock=std::chrono::steady_clock;
        auto begin=profile?Clock::now():Clock::time_point{};
        record(frame,index,integerScale,pixelPerfect,!capture.empty() || readback,profile);
        if(profile) profile->recordMs=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        swapchain.present(index);
        if(capture.empty() && !readback && !profile) return true;
        host.wait();
        auto output=main.output;
        auto* pixels=static_cast<const Color*>(main.buffers[main.screen].mapped);
        if(readback) readback(output,{pixels,size_t(output.w)*output.h});
        if(profile) {
            main.gather(*profile);
            inset.gather(*profile);
            host.timings(*profile);
        }
        if(!capture.empty()) {
            Sprite shot{output.w,output.h,{}};
            shot.pixels.assign(pixels,pixels+size_t(output.w)*output.h);
            shot.save(capture);
            const auto name=capture.u8string();
            std::clog<<"Saved "<<std::string(name.begin(),name.end())<<" ("<<output.w<<" x "<<output.h<<")\n";
        }
        return true;
    }
};
Renderer::Renderer(GLFWwindow* w):impl(std::make_unique<Impl>()) { impl->start(w); }
Renderer::~Renderer()=default;
const char* Renderer::gpu() const {return impl->host.properties.deviceName;}
DeviceInfo Renderer::deviceInfo() const {return impl->host.info();}
bool Renderer::present(const Frame& f,bool integerScale,bool pixelPerfect,const std::filesystem::path& capture,
                       const Readback& readback,FrameStats* stats) {
    return impl->present(f,integerScale,pixelPerfect,capture,readback,stats);
}
} // namespace px
