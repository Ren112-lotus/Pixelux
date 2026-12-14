#include "check.hpp"
#include <pixelux/pixelux.hpp>
using namespace px;

namespace {
struct Probe final:Game {
    int n=0,nearEnergy=0,farEnergy=0;
    std::filesystem::path output;
    std::vector<Color> pools;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.fx.time=0;
        f.canvas.clear(rgb(0));
        auto& l=f.fx.lighting;
        Surface opaque;opaque.height=1;opaque.occlusion=1;
        Surface red;red.emission=rgb(0xff0000);red.radiance=1.25f;
        if(n==0) {
            l.showDistance=true;
            f.surface().fill({47,0,9,67},opaque);
        } else if(n==1 || n==2) {
            l.sdfShadows=true;
            l.shadowSteps=16;
            Light light{6,33,159,rgb(0xffffff),4};
            light.shadows=true;
            light.cookie=std::make_shared<Sprite>(Sprite{1,1,{rgb(0xffffff)}});
            f.light(light);
            if(n==2) opaque.transmission=rgb(0x00ff00);
            f.surface().fill({49,0,1,67},opaque);
        } else if(n<=6) {
            auto& rc=l.cascades;
            rc.strength=1;
            rc.indirectOnly=true;
            rc.levels=n==3?1:n==6?6:4;
            rc.spacing=n==6?1:2;
            if(n==6) rc.sky={0,.25f,.5f};
            else {
                f.surface().fill({6,0,5,67},red);
                if(n==5) f.surface().fill({37,0,6,67},opaque);
            }
        } else if(n==7 || n==8) {
            auto mask=std::make_shared<Sprite>(Sprite{2,1,{rgb(0xffffff),0u}});
            auto wave=std::make_shared<WaveField>(Size{20,20});
            if(n==8) wave->disturb({10,10},4,3);
            // Exercise the shared world-data prefix for masks, waves and distance.
            l.sdfShadows=true;
            f.reflectRegions({{{2,17,42,33},{0,rgb(0xff0000),1,0},mask},
                              {{52,33,44,32},{0,rgb(0x0000ff),1,0},{},wave}});
            f.canvas.pixel(9,25,rgb(0xff00ff));
        } else if(n==9) {
            l.cascades.strength=1;
            l.cascades.sky={0,1,0};
            l.cascades.spacing=3;
            f.canvas.clear(rgb(0x3c0012));
        }
    }
    void read(Size s,std::span<const Color> pixels) {
        auto at=[&](int x,int y){return pixels[x+y*s.w];};
        auto r=[&](int x){return int(at(x,33)&255);};
        auto g=[&](int x){return int((at(x,33)>>8)&255);};
        if(!output.empty()) Sprite{s.w,s.h,{pixels.begin(),pixels.end()}}.save(output/(std::to_string(n)+".png"));
        if(n==0) {
            CHECK(r(48)>g(48) && r(45)<g(45));
            CHECK(g(46)>g(35) && g(35)>g(4));
            CHECK(r(47)>r(51));
            CHECK(g(46)==g(56));
        } else if(n==1 || n==2) {
            CHECK(r(42)>100 && r(76)==0);
            CHECK(n==1?g(76)==0:g(76)>30);
        } else if(n==3) {
            CHECK(r(12)>10);
            CHECK(r(21)==0 && r(56)==0);
        } else if(n==4) {
            nearEnergy=r(21);farEnergy=r(56);
            CHECK(nearEnergy>farEnergy && farEnergy>10);
            CHECK(g(56)==0);
        } else if(n==5) {
            CHECK(r(21)>nearEnergy/2);
            CHECK(r(56)<farEnergy/5);
        } else if(n==6) {
            for(auto value:pixels) {
                CHECK((value&255)==0);
                CHECK(std::abs(int((value>>8)&255)-64)<=1);
                CHECK(std::abs(int((value>>16)&255)-128)<=1);
            }
        } else if(n==7) {
            CHECK(at(5,16)==rgb(0) && at(5,51)==rgb(0));
            CHECK((at(5,17)&255)>215 && at(29,17)==rgb(0));
            CHECK(at(66,32)==rgb(0) && (at(66,33)>>16&255)>245);
            CHECK(at(9,25)==rgb(0xff00ff));
            pools.assign(pixels.begin(),pixels.end());
        } else if(n==8) {
            int changed=0;
            for(int y=0;y<s.h;++y) for(int x=0;x<s.w;++x) {
                if(pools[y*s.w+x]==at(x,y)) continue;
                CHECK(x>=52 && x<96 && y>=33 && y<65);
                ++changed;
            }
            CHECK(changed>10);
        } else if(n==9) CHECK(r(42)==60 && g(42)>80);
        else CHECK(std::all_of(pixels.begin(),pixels.end(),[](Color c){return c==rgb(0);}));
        ++n;
    }
};
}
int main(int argc,char** argv) {return test::run([&]{
    Frame frame;frame.begin({80,60},0);
    REJECTS(frame.reflectRegions({}));
    REJECTS(frame.reflectRegions({{{0,0,8,12},{}}}));
    REJECTS(frame.reflectRegions(std::vector<WaterRegion>(17,{{0,3,5,7},{}})));
    CHECK(!frame.hasWater());
    Probe p;
    if(argc==2){p.output=argv[1];std::filesystem::create_directories(p.output);}
    Config cfg;cfg.hidden=true;cfg.resolution={99,67};cfg.window={300,200};
    cfg.limitFrames=11;
    cfg.readback=[&](Size s,auto pixels){p.read(s,pixels);};
    run(p,cfg);
    CHECK(p.n==11);
});}
