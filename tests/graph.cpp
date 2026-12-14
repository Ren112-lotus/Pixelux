#include "check.hpp"
#include <pixelux/pixelux.hpp>
using namespace px;
namespace {
class Probe final:public Game {
public:
    std::shared_ptr<const RenderPlan> plan;
    int count=0;
    void update(Context&,float) override {}
    void draw(Frame& frame,const Context&) override {
        frame.canvas.clear(rgb(0x204080));
        if(count!=2) frame.graph=plan;
        if(count==1) {
            auto& sub=frame.view({5,6},{0,0,10,12});
            sub.canvas.clear(rgb(0x008000));
            sub.graph=plan;
        }
    }
};
}
int main(){return test::run([]{
    RenderGraph graph;
    auto shader=ComputeShader::load(TEST_SHADER);
    graph.add({"final",Post::Custom,"combined","scene",{1,.5f,1},shader})
         .add({"combined",Post::Add,"red","blue",{1}})
         .add({"red",Post::Tint,"scene","scene",{.5f,0,0}})
         .add({"blue",Post::Tint,"scene","scene",{0,0,1}})
         .add({"unreachable",Post::Copy,"bad"});
    auto result=graph.compile("final");
    CHECK(result->steps().size()==4 && result->transients()==3);
    CHECK(result->steps()[3].output==0 || result->steps()[3].output==1);
    CHECK(graph.compile("scene")->steps().empty());
    REJECTS(graph.compile("unreachable"));
    REJECTS(graph.add({"final"}));
    REJECTS(RenderGraph{}.add({"cycle",Post::Mix,"other"}).add({"other",Post::Copy,"cycle"}).compile("other"));
    REJECTS(ComputeShader(std::vector<uint32_t>{1,2,3}));
    Probe probe;probe.plan=result;
    Config config;config.resolution={21,17};config.hidden=true;config.limitFrames=3;
    config.readback=[&](Size s,std::span<const Color> output){
        for(int y=0;y<s.h;++y) for(int x=0;x<s.w;++x) {
            Color value=probe.count==2?rgb(0x204080):probe.count==1 && x<10 && y<12?rgb(0):rgb(0x004010);
            CHECK(output[y*s.w+x]==value);
        }
        ++probe.count;
    };
    run(probe,config);
    CHECK(probe.count==3);
});}
