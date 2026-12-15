#include "check.hpp"
#include <pixelux/debug.hpp>
#include <pixelux/quality.hpp>
#include <pixelux/data.hpp>
#include <fstream>
using namespace px;
int main(){return test::run([]{
    Profiler p(20);
    for(int i=0;i<21;++i) {
        {auto region=p.zone("world");}
        FrameStats f{};f.drawMs=i;f.gpuMs=i%2?-1:i;f.allocatedBytes=i;
        p.record(f);
    }
    auto s=p.summary();
    CHECK(s.cpuP95==19 && s.samples==20 && s.gpuP95==20 && s.gpuMean==11 && s.peakBytes==20);
    CHECK(p.zones().contains("world"));
    test::Sandbox tmp("debug");
    SaveFile save;save.save(tmp.path/"last.json",123);
    Json nested=0;
    for(int i=0;i<260;++i) nested=Json::array({nested});
    REJECTS(save.save(tmp.path/"last.json",nested));
    REJECTS(save.save(tmp.path/"last.json",std::numeric_limits<double>::infinity()));
    CHECK(save.load(tmp.path/"last.json")==123);
    FrameBudget budget;budget.milliseconds=10;budget.reduceAfter=3;budget.raiseAfter=6;budget.cooldown=4;
    AdaptiveQuality adaptive(budget);
    FrameStats stats;stats.gpuMs=18;
    CHECK(!adaptive.observe(stats) && !adaptive.observe(stats) && adaptive.observe(stats));
    CHECK(adaptive.level()==Quality::High);
    for(int i=0;i<4;++i) CHECK(!adaptive.observe(stats));
    for(int i=0;i<20;++i) adaptive.observe(stats);
    CHECK(adaptive.level()==Quality::Low);
    Effects fx;fx.lighting.cascades.strength=1;fx.particles.count=10000;
    adaptive.apply(fx);
    CHECK(fx.lighting.cascades.spacing==6 && fx.particles.count==2048);
    stats.gpuMs=-1;stats.drawMs=2;
    for(int i=0;i<65;++i) adaptive.observe(stats);
    CHECK(adaptive.level()==Quality::Ultra && adaptive.costMs()<3);
    budget.milliseconds=0;REJECTS(AdaptiveQuality{budget});
    p.saveCsv(tmp.path/"profile.csv");CHECK(std::filesystem::file_size(tmp.path/"profile.csv")>500);
    std::ifstream csv(tmp.path/"profile.csv");
    std::string title,first;std::getline(csv,title);std::getline(csv,first);
    CHECK(title.find("dispatch_Particles")!=std::string::npos);
    CHECK(std::count(title.begin(),title.end(),',')==std::count(first.begin(),first.end(),','));
    auto font=Font::system();
#ifdef _WIN32
    auto latin=std::filesystem::path(std::getenv("WINDIR"))/"Fonts"/"arial.ttf";
    if(std::filesystem::exists(latin) && font.supports(U'森')) {
        Font base(latin);base.fallback(font);CHECK(base.supports(U'森'));
        CHECK(base.measure("森").width==font.measure("森").width);
        Canvas test({100,40});base.draw(test,{0,0},"A森");
        CHECK(std::any_of(test.data().begin(),test.data().end(),[](Color c){return c!=0;}));
    }
#endif
    DebugOverlay overlay(font);overlay.visible=true;
    CHECK(overlay.execute("stats clock")=="No frame recorded");
    FrameStats counters;counters.tick=120;counters.activeParticles=400;counters.activeEmitters=3;
    counters.scheduledStages=RenderStep{RenderStage::Particles}.bit();counters.dispatches=3;
    counters.stageDispatches[unsigned(RenderStage::Particles)]=3;
    overlay.profiler.record(counters);
    CHECK(overlay.execute("stats effects").starts_with("400 particles"));
    CHECK(overlay.execute("stats passes").starts_with("3 compute"));
    CHECK(overlay.execute("stats clock").starts_with("Tick 120"));
    World world;auto e=world.create("hero");
    CHECK(overlay.execute("select hero",&world).find("hero")!=std::string::npos);
    overlay.execute("move 5 -4",&world);CHECK(world.matrix(e).origin.y==-4);
    overlay.command("echo",[](auto args){return std::string(args);});
    CHECK(overlay.execute("echo text")=="text");
    REJECTS(overlay.command("clear",[](auto){return "";}));
    Canvas frame({480,270});overlay.draw(frame,{},&world);CHECK(frame.get(2,2)!=0);
    world.destroy(e);CHECK(overlay.execute("move 0 0",&world)=="Select an entity first");
});}
