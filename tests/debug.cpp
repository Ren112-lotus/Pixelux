#include "check.hpp"
#include <pixelux/debug.hpp>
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
    p.saveCsv(tmp.path/"profile.csv");CHECK(std::filesystem::file_size(tmp.path/"profile.csv")>500);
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
    World world;auto e=world.create("hero");
    CHECK(overlay.execute("select hero",&world).find("hero")!=std::string::npos);
    overlay.execute("move 5 -4",&world);CHECK(world.matrix(e).origin.y==-4);
    overlay.command("echo",[](auto args){return std::string(args);});
    CHECK(overlay.execute("echo text")=="text");
    REJECTS(overlay.command("clear",[](auto){return "";}));
    Canvas frame({480,270});overlay.draw(frame,{},&world);CHECK(frame.get(2,2)!=0);
    world.destroy(e);CHECK(overlay.execute("move 0 0",&world)=="Select an entity first");
});}
