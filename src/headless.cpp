#include <pixelux/headless.hpp>
#include <pixelux/frame.hpp>
#include <pixelux/tape.hpp>
#include "ticks.hpp"
#include <chrono>
#include <stdexcept>

namespace px {
namespace detail {
void beginRun(Context& c,const Config& config) {
    config.timing.validate();
    if(!std::isfinite(config.startTime)) throw std::invalid_argument("Invalid clock origin");
    if(config.limitFrames<0) throw std::invalid_argument("Invalid frame limit");
    if(config.replay && config.replay->info().tickRate!=config.timing.tickRate)
        throw std::invalid_argument("Playback tick rate does not match the game");
    if(config.record && (config.record==config.replay || config.record->size() ||
                         config.record->info().tickRate!=config.timing.tickRate))
        throw std::invalid_argument("Recording needs a separate empty tape at the game tick rate");
    c.replaying=config.replay!=nullptr;
    c.recording=config.record!=nullptr;
    c.deterministic=config.deterministic || config.headless || c.replaying;
    c.seed=config.replay?config.replay->info().seed:config.record?config.record->info().seed:config.seed;
    if(config.record) {
        auto& info=config.record->info();
        info.seed=c.seed;
        if(info.resolution==Size{}) info.resolution=config.resolution;
    }
    c.setResolution(config.resolution.w,config.resolution.h);
    c.integerScale=config.integerScale;
    c.pixelPerfect=config.pixelPerfect;
    c.time=config.startTime;
    c.fixedDelta=config.timing.fixedDelta();
}
bool finished(const Context& c,const Config& config) {
    return c.quit || (config.limitTicks && c.tick>=config.limitTicks) ||
           (config.replay && config.quitAfterReplay && c.tick>=config.replay->size());
}
void clearEdges(Input& in) {
    in.edge.fill(false);
    in.repeat.fill(false);
    in.cancelled=in.clicked=false;
    in.typed.clear();
    in.clicks.fill(false);
    for(auto& pad:in.pads) pad.edge.fill(false);
    in.scroll=0;
}
bool updateTick(Game& game,Context& c,const Config& config,bool firstInFrame) {
    if(finished(c,config)) return false;
    auto& in=c.input;
    Input live;
    c.expectedLoad=c.sceneLoad=SceneLoad::None;
    if(c.replaying && c.tick>=config.replay->size()) c.replaying=false;
    const bool taped=c.replaying;
    c.deterministic=config.deterministic || config.headless || taped;
    if(taped) {
        live=std::move(in);
        in={};
        InputTape::TickInfo info;
        config.replay->apply(c.tick,in,&info);
        if(info.resolution!=Size{}) c.setResolution(info.resolution.w,info.resolution.h);
        c.expectedLoad=info.sceneLoad;
    }
    if(firstInFrame) c.frameInput=in;
    if(config.record) config.record->record(in,c.resolution);
    const auto tick=c.tick;
    game.update(c,c.fixedDelta);
    if(c.expectedLoad!=SceneLoad::None && c.expectedLoad!=c.sceneLoad)
        throw std::runtime_error("Unexpected scene load at tick "+std::to_string(tick));
    if(config.record && c.sceneLoad!=SceneLoad::None) config.record->sceneLoad(c.sceneLoad);
    if(config.onTick) config.onTick(c);
    if(taped) in=std::move(live);
    clearEdges(in);
    c.tick=tick+1;
    c.time=config.startTime+double(c.tick)/config.timing.tickRate;
    return true;
}
} // namespace detail

Headless::Headless(Game& game,Config config):game_(game),config_(std::move(config)) {
    config_.headless=true;
    detail::beginRun(context_,config_);
    context_.framebuffer=context_.resolution;
    context_.frameDelta=1./config_.timing.tickRate;
}
bool Headless::finished() const {return detail::finished(context_,config_);}
uint64_t Headless::step(uint64_t ticks,const Input& input) {
    if(!ticks || finished()) return 0;
    const auto start=context_.tick;
    context_.input=input;
    context_.input.textServices.reset();
    context_.input.preedit.clear();
    for(uint64_t i=0;i<ticks && !finished();++i) {
        detail::updateTick(game_,context_,config_,true);
        context_.framebuffer=context_.resolution;
    }
    return context_.tick-start;
}
Sprite Headless::capture() const {
    Frame frame;
    frame.begin(context_.resolution,float(context_.time));
    game_.draw(frame,context_);
    frame.flushLayers();
    if(frame.hasWater()) {
        auto base=frame.background();
        composite(base,frame.canvas);
        frame.canvas=std::move(base);
    }
    if(const auto* overlay=frame.overlayImage()) {
        Canvas result(overlay->size());
        const auto dest=frame.destination.w>0?frame.destination:Rect{0,0,result.width(),result.height()};
        auto base=frame.canvas.snapshot();
        result.blit(base,{0,0,base.w,base.h},dest);
        composite(result,*overlay);
        return result.snapshot();
    }
    return frame.canvas.snapshot();
}
int runHeadless(Game& game,const Config& config) {
    if(!config.limitTicks && !config.limitFrames && !(config.replay && config.quitAfterReplay))
        throw std::invalid_argument("Headless runs require a frame/tick limit or a finite replay");
    if(config.deviceReady) throw std::invalid_argument("Device callback requested in headless mode");
    Headless run(game,config);
    FixedClock clock(config.timing,config.startTime);
    using Wall=std::chrono::steady_clock;
    for(uint64_t frame=0;!run.finished();++frame) {
        if(frame==0) clock.prime();
        else clock.advanceCapture();
        const auto start=Wall::now();
        FrameStats stats;
        stats.frame=frame;
        while(clock.consume() && !run.finished()) {
            run.step();
            ++stats.updateSteps;
        }
        const auto& c=run.context();
        stats.tick=c.tick;
        const bool last=run.finished() || (config.limitFrames && frame+1>=uint64_t(config.limitFrames));
        const auto draw=Wall::now();
        if(config.readback || (last && !config.capture.empty())) {
            auto image=run.capture();
            if(config.readback) config.readback({image.w,image.h},image.pixels);
            if(last && !config.capture.empty()) image.save(config.capture);
        }
        if(config.profile) {
            stats.updateMs=std::chrono::duration<double,std::milli>(draw-start).count();
            stats.drawMs=std::chrono::duration<double,std::milli>(Wall::now()-draw).count();
            config.profile(stats);
        }
        if(last) break;
    }
    return 0;
}
} // namespace px
