#include "check.hpp"
#include <pixelux/quality.hpp>
#include "../src/gpu_emitters.hpp"
using namespace px;

namespace {
void schedules() {
    using S=RenderStage;
    Frame f;
    f.begin({32,18},0);
    auto post=RenderGraph().add({"invert",Post::Invert}).compile("invert");
    for(unsigned flags=0;flags<4096;++flags) {
        f.begin({32,18},0);
        if(flags&1) f.fx.particles.count=2;
        if(flags&2) f.fx.lighting.sdfShadows=true;
        if(flags&4) f.fx.lighting.cascades.strength=1;
        if(flags&8) f.fx.grade.autoExposure=1;
        if(flags&16) f.fx.optics.gaussian=2;
        if(flags&32) f.fx.bloom=1;
        if(flags&64) f.fx.warp.glitch=1;
        if(flags&128) f.fx.pixels.sorting=1;
        if(flags&256) f.graph=post;
        if(flags&512) f.fx.display.persistence=.2f;
        if(flags&1024) f.overlay({64,36});
        if(flags&2048) f.view({16,9},{1,2,15,8}).fx.particles.count=4;
        auto plan=FramePipeline::compile(f);
        uint64_t done=0;
        bool primaryStarted=false;
        for(auto step:plan.steps()) {
            CHECK(!(step.bit()&done));
            CHECK((done&step.dependencies)==step.dependencies);
            CHECK(plan.contains(step.stage,step.secondary));
            CHECK(!stageName(step.stage).empty());
            if(!step.secondary) primaryStarted=true;
            else CHECK(!primaryStarted);
            done|=step.bit();
        }
        CHECK(plan.steps().back().stage==S::Present);
        CHECK(plan.contains(S::Lighting) && plan.contains(S::Grade));
        CHECK(plan.contains(S::Particles)==bool(flags&1));
        CHECK(plan.contains(S::DistanceField)==bool(flags&6));
        CHECK(plan.contains(S::Radiance)==bool(flags&4));
        CHECK(plan.contains(S::Exposure)==bool(flags&8));
        CHECK(plan.contains(S::Gaussian)==bool(flags&16));
        CHECK(plan.contains(S::Lens)==bool(flags&32));
        CHECK(plan.contains(S::Warp)==bool(flags&64));
        CHECK(plan.contains(S::Sort)==bool(flags&128));
        CHECK(plan.contains(S::Custom)==bool(flags&256));
        CHECK(plan.contains(S::History)==bool(flags&512));
        CHECK(plan.contains(S::Composite)==bool(flags&3072));
        CHECK(plan.contains(S::Particles,true)==bool(flags&2048));
        CHECK(!plan.contains(S::Present,true));
    }
    f.begin({8,8},0);
    f.view({8,8},{0,0,8,8}).view({8,8},{0,0,8,8});
    REJECTS(FramePipeline::compile(f));
}
void effects() {
    Frame f;
    f.begin({8,8},1);
    GpuEmitter e;e.count=64;
    REJECTS(f.emit(0,e));
    f.emit(11,e);f.emit(22,e);
    REJECTS(f.emit(11,e));
    CHECK(f.particleCount()==128);
    gpu::EmitterBank bank;
    bank.prepare(f,0,true);
    auto a=bank.slot(0),b=bank.slot(1);
    CHECK(a!=b && bank.active()[0].population.w && bank.active()[1].population.w);
    f.begin({8,8},1.25f);
    e.timeScale=0;
    f.emit(22,e);
    e.timeScale=2;
    f.emit(11,e);
    bank.prepare(f,.1f,false);
    CHECK(bank.slot(0)==b && bank.slot(1)==a);
    CHECK(!bank.active()[0].population.w && !bank.active()[1].population.w);
    CHECK(bank.active()[0].clock.x==1 && test::near(bank.active()[1].clock.x,1.2f));
    f.begin({8,8},2);
    f.emit(33,e);f.emit(11,e);
    bank.prepare(f,.1f,false);
    CHECK(bank.slot(0)==b && bank.slot(1)==a);
    CHECK(bank.active()[0].population.w && !bank.active()[1].population.w);
    f.begin({8,8},3);
    e.restart=true;
    f.emit(11,e);
    bank.prepare(f,.1f,false);
    CHECK(bank.slot(0)==a && bank.active()[0].population.w && !bank.occupied(b));
    f.begin({8,8},4);
    for(int i=1;i<=Frame::maxEmitters;++i) f.emit(i,e);
    f.fx.particles=e;
    bank.prepare(f,0,true);
    CHECK(bank.active().size()==Frame::maxEmitters+1);
    REJECTS(f.emit(500,e));
    REJECTS(f.overlayEffect({}));
    for(int i=0;i<Frame::maxOverlayEffects;++i) f.overlayEffect({{i,0,10,10}});
    REJECTS(f.overlayEffect({{0,0,1,1}}));
    f.begin({8,8},5);
    CHECK(f.emitters().empty() && f.overlayEffects().empty() && !f.particleCount());
    e.count=65536;
    f.emit(42,e);
    REJECTS(f.emit(43,e));
    ++f.fx.particles.count;
    REJECTS(FramePipeline::compile(f));
    f.begin({8,8},6);
    e.timeScale=-1;
    f.emit(1,e);
    REJECTS(bank.prepare(f,0,false));
    f.begin({8,8},7);
    e.timeScale=1;e.count=16000;e.trail=.1f;
    f.emit(1,e);f.emit(2,e);f.fx.particles=e;
    AdaptiveQuality adaptive;
    adaptive.reset(Quality::Low);
    adaptive.apply(f);
    CHECK(f.particleCount()<=2048 && f.particleCount()>2040);
    CHECK(f.emitters()[0].settings.count==f.fx.particles.count && f.emitters()[1].settings.trail==0);
}
}
int main() {return test::run([]{schedules();effects();});}
