#include <pixelux/pipeline.hpp>
#include <pixelux/frame.hpp>
#include <bit>
#include <stdexcept>

namespace px {
namespace {
using S=RenderStage;
// Dependencies use one bit per stage and view. Follow the actual producer
// when an optional pass is absent, including at the boundary between views.
struct Planner {
    std::array<uint64_t,renderStageStride*2> dependencies{};
    uint64_t available=0;
    uint64_t view(const Frame& frame,bool secondary,uint64_t inset) {
        auto add=[&](S stage,uint64_t reads) {
            auto bit=RenderStep{stage,secondary}.bit();
            dependencies[std::countr_zero(bit)]=reads;
            available|=bit;
            return bit;
        };
        const auto& fx=frame.fx;
        const auto& light=fx.lighting;
        const auto& fog=fx.atmosphere;
        const auto& o=fx.optics;
        const auto& p=fx.pixels;
        const auto& d=fx.display;
        const auto& w=fx.warp;
        const bool particles=frame.particleCount()>0;
        const bool radiance=light.cascades.strength>0 && !light.showDistance;
        const bool field=radiance || light.sdfShadows || light.showDistance;
        const bool indirect=light.indirect!=0 || fog.rays!=0 || particles;
        const bool lens=fx.bloom!=0 || o.halation!=0 || o.flare!=0 || o.dirt!=0 || o.anamorphic!=0
             || o.dof!=0 || o.bokeh!=0 || o.tiltShift!=0 || o.motionBlur!=0 || o.radialBlur!=0
             || o.directionalBlur!=0;
        const bool history=d.persistence!=0 || d.ghosting!=0 || w.datamosh!=0 || w.feedback!=0;
        const bool sort=p.sorting!=0;
        const bool distort=o.lensDistortion!=0 || o.aberration!=0 || p.block>1 || p.adaptive!=0 || p.resolution<1
            || p.transition!=0 || p.outline!=0 || p.displacement!=0 || d.curvature!=0 || d.crt!=0
            || d.vhs!=0 || d.ntsc!=0 || d.interference!=0 || w.distortion!=0 || w.shockwave!=0
            || w.glitch!=0 || w.split!=0 || w.ripple!=0 || w.edge!=0 || w.sharpen!=0 || w.emboss!=0
            || w.halftone!=0 || w.ascii!=0 || w.kaleidoscope!=0 || w.haze!=0;
        uint64_t source=add(S::Upload,0);
        if(frame.sprites.size()) source=add(S::Sprites,source);
        auto distance=field?add(S::DistanceField,source):0;
        auto particleImage=particles?add(S::Particles,source):0;
        auto hdr=add(S::Lighting,source|distance);
        if(indirect) hdr=add(S::Indirect,hdr|particleImage);
        if(radiance) hdr=add(S::Radiance,hdr|distance);
        const auto meter=fx.grade.autoExposure>0?add(S::Exposure,hdr):0;
        // Meter reads the pre-filtered HDR image. Do not reuse that
        // ping-pong buffer until the exposure calculation has finished.
        hdr|=meter;
        if(o.gaussian>0) hdr=add(S::Gaussian,hdr);
        if(lens) hdr=add(S::Lens,hdr);
        if(distort) hdr=add(S::Warp,hdr);
        if(sort) hdr=add(S::Sort,hdr);
        if(frame.graph && !frame.graph->steps().empty()) hdr=add(S::Custom,hdr);
        auto ldr=add(S::Grade,hdr|meter);
        auto stored=history?add(S::History,ldr):0;
        if(frame.overlayImage() || inset) ldr=add(S::Composite,ldr|inset);
        if(!secondary) return add(S::Present,ldr|stored);
        return ldr|stored;
    }
};
} // namespace

FramePipeline FramePipeline::compile(const Frame& frame) {
    Planner graph;
    uint64_t inset=0;
    if(const auto* view=frame.viewImage()) {
        if(view->viewImage()) throw std::invalid_argument("Offscreen views cannot be nested");
        inset=graph.view(*view,true,0);
    }
    auto output=graph.view(frame,false,inset);
    FramePipeline plan;
    // Depth-first scheduling, starting at presentation. Finish the auxiliary
    // target first so its final image is readable by the main compositor.
    uint64_t visiting=0;
    auto visit=[&](auto& self,uint64_t pending)->void {
        while(pending) {
            unsigned index=std::countr_zero(pending);
            uint64_t bit=uint64_t(1)<<index;
            pending&=~bit;
            if(plan.mask_&bit) continue;
            if(!(graph.available&bit) || (visiting&bit)) throw std::logic_error("Invalid frame dependency");
            visiting|=bit;
            self(self,graph.dependencies[index]);
            visiting&=~bit;
            plan.steps_[plan.size_++]={S(index%renderStageStride),index>=renderStageStride,graph.dependencies[index]};
            plan.mask_|=bit;
        }
    };
    visit(visit,inset);
    visit(visit,output);
    return plan;
}
} // namespace px
