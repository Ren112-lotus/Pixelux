#include "check.hpp"
#include <pixelux/pixelux.hpp>
#include <numeric>

using namespace px;
namespace {
constexpr Size base{96,48},large{192,96};
constexpr Color red=rgb(0xff0000),green=rgb(0x00ff00),blue=rgb(0x0000ff);
GpuEmitter sparks(float x,Color color) {
    GpuEmitter e;e.count=48;e.seed=67;
    e.origin={x,22};e.spread={6,8};e.velocity={7,0};e.variation={};
    e.acceleration={};e.lifetime=.8f;e.glow=.45f;e.twinkle=.85f;
    e.start=e.end=color;e.timeScale=0;
    return e;
}
struct Probe:Game {
    int n=0;
    std::vector<Color> previous;
    std::vector<FrameStats> stats;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.fx.time=.08f*n;
        f.canvas.clear(rgb(0));
        auto a=sparks(15,red),b=sparks(46,green),c=sparks(77,blue);
        if(n==0) {f.emit(10,a);f.emit(20,b);}
        if(n==1) {f.emit(20,b);f.emit(10,a);}
        if(n==2) {f.emit(30,c);f.emit(10,a);}
        if(n==3 || n==4) {
            a.timeScale=1;a.restart=n==4;
            f.emit(10,a);f.emit(30,c);
        }
        if(n==5) {
            for(int i=1;i<=Frame::maxEmitters;++i) f.emit(i,a);
            f.fx.particles=c;
        }
        if(n==7 || n==8) {
            auto& overlay=f.overlay(large);
            overlay.rect(12,12,8,8,rgb(0xffffff));
            OverlayFX first;first.region={4,4,88,80};first.tint=red;
            OverlayFX second;second.region={80,4,100,80};second.tint=green;
            if(n==8) first.dissolve=1;
            f.overlayEffect(first);f.overlayEffect(second);
            f.fx.overlay.tint=blue;
        }
        if(n==9 || n==10) {
            f.emit(10,a);
            auto& child=f.view({48,48},{48,0,48,48});
            child.emit(10,sparks(15,blue));
        }
        if(n==11) {
            f.overlay(large);
            for(int i=0;i<16;++i) {
                OverlayFX style;style.tint=i%2?green:red;
                style.region={i*12,0,12,large.h};
                f.overlayEffect(style);
            }
        }
    }
    void read(Size size,std::span<const Color> pixels) {
        auto at=[&](int x,int y){return pixels[size_t(y)*size.w+x];};
        auto changed=[&](int left,int right) {
            size_t diff=0;
            for(int y=0;y<size.h;++y) for(int x=left;x<right;++x)
                if(at(x,y)!=previous.at(size_t(y)*size.w+x)) ++diff;
            return diff;
        };
        auto channel=[&](int left,int right,int shift) {
            unsigned result=0;
            for(int y=0;y<size.h;++y) for(int x=left;x<right;++x)
                result+=(at(x,y)>>shift)&255;
            return result;
        };
        if(n==0 || n==1) {
            CHECK(channel(0,32,0)>1000 && channel(32,64,8)>1000);
            CHECK(channel(0,32,8)==0 && channel(32,64,0)==0);
            if(n==1) CHECK(changed(0,base.w)==0);
        }
        if(n==2) {
            CHECK(changed(0,32)==0 && channel(32,64,8)==0 && channel(64,96,16)>1000);
        }
        if(n==3 || n==4) CHECK(changed(0,32)>10 && changed(64,96)==0);
        if(n==5) CHECK(channel(0,32,0)>channel(64,96,16));
        if(n==6) CHECK(std::all_of(pixels.begin(),pixels.end(),[](Color x){return x==rgb(0);}));
        if(n==7 || n==8) {
            CHECK(size==large);
            CHECK(at(15,15)==(n==7?rgb(0xffffff):rgb(0)));
            CHECK(at(25,20)==(n==7?red:rgb(0)));
            CHECK(at(79,40)==(n==7?red:rgb(0)));
            CHECK(at(80,40)==green && at(120,40)==green);
            CHECK(at(180,40)==blue && at(0,0)==blue);
            if(n==8) CHECK(changed(80,192)==0);
        }
        if(n==9 || n==10) {
            CHECK(size==base);
            CHECK(channel(0,48,0)>1000 && channel(48,96,16)>1000);
            CHECK(channel(0,48,16)==0 && channel(48,96,0)==0);
            for(int y=0;y<size.h;++y) for(int x=0;x<48;++x)
                CHECK((at(x,y)&255)==(at(48+x,y)>>16&255));
            if(n==10) CHECK(changed(0,96)==0);
        }
        if(n==11) {
            CHECK(size==large);
            for(int i=0;i<16;++i) CHECK(at(i*12+6,60)==(i%2?green:red));
        }
        previous.assign(pixels.begin(),pixels.end());
        ++n;
    }
};
}
int main() {return test::run([]{
    Probe p;
    Config cfg;cfg.window={384,192};cfg.resolution=base;cfg.hidden=true;cfg.limitFrames=12;
    cfg.readback=[&](Size size,auto pixels){p.read(size,pixels);};
    cfg.profile=[&](auto& stats){p.stats.push_back(stats);};
    run(p,cfg);
    CHECK(p.n==12 && p.stats.size()==12);
    for(const auto& s:p.stats) {
        CHECK(std::accumulate(s.stageDispatches.begin(),s.stageDispatches.end(),0u)==s.dispatches);
        CHECK(s.stageDispatches[unsigned(RenderStage::Particles)]==s.activeEmitters);
        CHECK(s.scheduledStages&RenderStep{RenderStage::Present}.bit());
    }
    auto& s=p.stats;
    CHECK(s[0].restartedEmitters==2 && s[1].restartedEmitters==0);
    CHECK(s[2].restartedEmitters==1 && s[3].restartedEmitters==0 && s[4].restartedEmitters==1);
    CHECK(s[5].activeEmitters==17 && s[5].activeParticles==17*48);
    CHECK(s[6].activeParticles==0 && s[6].allocatedBytes<s[5].allocatedBytes);
    CHECK(s[7].overlayRegions==2 && s[8].overlayRegions==2);
    CHECK(s[9].restartedEmitters==2 && s[10].restartedEmitters==0);
    CHECK(s[11].overlayRegions==16);
});}
