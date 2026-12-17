#include "check.hpp"
#include <pixelux/runtime.hpp>
#include <type_traits>

using namespace px;
static_assert(version==Version{1,2,1});
static_assert(versionString=="1.2.1");
static_assert(!supportsSource({0,9,0}) && !supportsSource({1,2,2}) && supportsSource({1,2,0}) && supportsSource({1,1,1}) && supportsSource({1,0,1}));
static_assert(minimumSourceVersion==Version{1,0,0} && supportsSource(minimumSourceVersion) && supportsSource({15,0,0}));
static_assert(supportsSource({12,0,0}) && supportsSource(version));
static_assert(!supportsSource({11,9,0}) && !supportsSource({15,0,1}));
static_assert(Frame::maxLights==96 && Frame::maxRipples==16 && Frame::maxWaterRegions==16);
static_assert(Frame::maxEmitters==16 && Frame::maxParticles==65536 && Frame::maxOverlayEffects==16);
static_assert(RenderPlan::capacity==16 && uint32_t(Post::Custom)==8);
static_assert(rgb(0x123456,0xab)==0xab563412);
static_assert(std::is_same_v<decltype(&run),int(*)(Game&,const Config&)>);
static_assert(std::is_same_v<decltype(&Game::update),void(Game::*)(Context&,float)>);
static_assert(std::is_same_v<decltype(&Game::draw),void(Game::*)(Frame&,const Context&)>);
static_assert(std::is_same_v<decltype(&Frame::begin),void(Frame::*)(Size,float)>);
static_assert(std::is_same_v<decltype(&Frame::overlay),Canvas&(Frame::*)(Size)>);
static_assert(std::is_same_v<decltype(&ActionTape::apply),void(ActionTape::*)(size_t,ActionMap&) const>);

int main() {return test::run([]{
    auto build=buildInfo();
    CHECK(build.version==version);
    uint32_t features=0;
#ifdef PIXELUX_WITH_AUDIO
    features|=uint32_t(Feature::Audio);
#endif
#ifdef PIXELUX_WITH_VULKAN
    features|=uint32_t(Feature::Vulkan);
#endif
#ifdef PIXELUX_WITH_PHYSICS
    features|=uint32_t(Feature::Physics);
#endif
#ifdef PIXELUX_WITH_LUA
    features|=uint32_t(Feature::Lua);
#endif
    CHECK(build.features==features);
    CHECK(build.has(Feature::Audio)==bool(features&2));
    // A positional initializer accepted by 12.0. New public fields go at the end.
    Config config{"garden",{96,54},{384,216},true,true,2,{},3.5,true,{},false,{},{}};
    CHECK(config.timing.tickRate==120 && config.timing.captureRate==60);
    Frame f;f.begin(config.resolution,0);
    f.fx.particles={8,42,{12,20}};
    f.fx.overlay={{0,0,20,20},.6f,.2f};
    f.graph=RenderGraph().add({"pass",Post::Copy}).compile("pass");
    f.overlay(config.window).clear();
    auto graph=FramePipeline::compile(f);
    CHECK(graph.contains(RenderStage::Particles));
    CHECK(graph.contains(RenderStage::Custom));
    CHECK(graph.contains(RenderStage::Composite));
    CHECK(f.fx.particles.timeScale==1 && !f.fx.particles.restart);
});}
