#include <pixelux/quality.hpp>
namespace px {
namespace {
constexpr uint32_t budgets[]{2048,8192,32768,Frame::maxParticles};
}
AdaptiveQuality::AdaptiveQuality(FrameBudget b):budget_(b) {
    if(!(b.milliseconds>0 && std::isfinite(b.milliseconds) && b.lowerRatio>1 &&
         b.raiseRatio>0 && b.raiseRatio<1 && std::isfinite(b.lowerRatio) && b.minimum>=Quality::Low &&
         b.minimum<=b.maximum && b.maximum<=Quality::Ultra && b.reduceAfter && b.raiseAfter))
        throw std::invalid_argument("Invalid frame budget");
    reset();
}
void AdaptiveQuality::reset(Quality level) {
    quality_=std::clamp(level,budget_.minimum,budget_.maximum);
    cost_=-1;high_=low_=cooldown_=0;
}
bool AdaptiveQuality::observe(const FrameStats& frame) {
    double cpu=frame.updateMs+frame.drawMs+frame.recordMs;
    double sample=frame.gpuMs>=0?frame.gpuMs:cpu;
    if(!std::isfinite(sample)||sample<0) return false;
    // Smooth jitter, cap isolated stalls and leave headroom before increasing quality.
    sample=std::min(sample,budget_.milliseconds*4);
    cost_=cost_<0?sample:cost_+.2*(sample-cost_);
    if(cooldown_) {--cooldown_;return false;}
    high_=cost_>budget_.milliseconds*budget_.lowerRatio && quality_>budget_.minimum?high_+1:0;
    low_=cost_<budget_.milliseconds*budget_.raiseRatio && quality_<budget_.maximum?low_+1:0;
    if(high_>=budget_.reduceAfter) quality_=Quality(int(quality_)-1);
    else if(low_>=budget_.raiseAfter) quality_=Quality(int(quality_)+1);
    else return false;
    high_=low_=0;cooldown_=budget_.cooldown;
    return true;
}
void AdaptiveQuality::apply(Effects& fx) const {
    if(quality_==Quality::Ultra) return;
    auto& l=fx.lighting;
    auto& gi=l.cascades;
    int level=int(quality_);
    constexpr int pitch[]{6,4,3},levels[]{2,3,4},steps[]{48,96,192},samples[]{4,7,12};
    if(gi.strength>0) {
        gi.spacing=std::max(gi.spacing,pitch[level]);
        gi.levels=std::min(gi.levels,levels[level]);
        if(quality_==Quality::Low) gi.edgeGuard=0;
    }
    l.shadowSteps=std::min(l.shadowSteps,steps[level]);
    fx.atmosphere.samples=std::min(fx.atmosphere.samples,samples[level]);
    fx.particles.count=std::min(fx.particles.count,budgets[level]);
    if(quality_==Quality::Low) {
        fx.particles.trail=0;
        fx.optics.bloomPixel=std::max(2,fx.optics.bloomPixel);
        fx.optics.bokeh=0;
    }
}
void AdaptiveQuality::apply(Frame& frame) const {
    if(quality_==Quality::Ultra) return;
    const auto total=frame.particleCount();
    const auto budget=budgets[int(quality_)];
    auto original=frame.fx.particles.count;
    apply(frame.fx);
    frame.fx.particles.count=original;
    auto adjust=[&](GpuEmitter& e) {
        // Round each independently so a change in registration order cannot
        // cause the population of another emitter to fluctuate.
        if(total>budget) e.count=uint32_t(uint64_t(e.count)*budget/total);
        if(quality_==Quality::Low) e.trail=0;
    };
    adjust(frame.fx.particles);
    for(auto& group:frame.emitters_) adjust(group.settings);
}
} // namespace px
