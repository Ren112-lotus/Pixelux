#include "check.hpp"
#include <pixelux/pixelux.hpp>
#include <pixelux/animation.hpp>
#include <set>
using namespace px;
namespace {
constexpr Size base{80,48},large{320,192};
void cpuChecks() {
    Surface s; s.material=15; s.depth=.486f; s.lightMask=0x5943;
    SurfaceMap map; map.reset({4,4},s);
    auto decoded=map.get(3,0);
    CHECK(decoded.material==15 && decoded.lightMask==0x5943 && test::near(decoded.depth,s.depth,.00013f));
    Sprite ids{2,1,{rgb(0x020000),rgb(0x050000)}};
    SurfaceImages maps;maps.material=&ids;
    map.stamp({0,0,4,4},maps);
    CHECK(map.get(0,2).material==2 && map.get(2,2).material==5);
    s.material=16; REJECTS(map.set(2,2,s));
    Sprite solid{11,11,std::vector<Color>(121,rgb(0x202020))};
    NormalSettings ns;
    auto n=normalMap(solid,ns);
    CHECK((n.pixels[55]&255)<70 && (n.pixels[65]&255)>185);
    CHECK((n.pixels[60]&65535)==0x8080 && (n.pixels[5]>>8&255)<128);
    ns.flipY=true;CHECK((normalMap(solid,ns).pixels[5]>>8&255)>128);
    ns.wrap=true;CHECK((normalMap(solid,ns).pixels[0]&65535)==0x8080);
    ns.radius=0;REJECTS(normalMap(solid,ns));
    Frame frame;frame.begin(base,0);
    CameraRig camera;camera.center={40.25f,23.61f};
    auto snapped=camera.pixelCamera(frame,large);
    CHECK(snapped.origin.x==0 && snapped.origin.y==0);
    CHECK(test::near(frame.fx.cameraOffset.x,.25f) && test::near(frame.fx.cameraOffset.y,-.39f));
    REJECTS(camera.pixelCamera(frame,base));
}
struct Probe:Game {
    int n=0;
    std::vector<Color> reference;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.fx.time=.5f;
        for(int y=0;y<base.h;y++) for(int x=0;x<base.w;x++)
            f.canvas.pixel(x,y,((x/4+y/4)&1)?rgb(0xc38958):rgb(0x223350));
        Surface s;
        if(n==1||n==2) {
            s.normal={.68f,-.28f};s.material=1;
            f.fx.materials[1]=n==1?OpticalMaterial::glass():OpticalMaterial::ice();
            f.surface().fill({15,7,40,24},s);
        } else if(n==3) {
            auto image=std::make_shared<Sprite>(Sprite{2,1,{rgb(0x808080),rgb(0x808080)}});
            auto m=std::make_shared<Material2D>();
            m->material=std::make_shared<Sprite>(Sprite{2,1,{rgb(0x010000),rgb(0)}});
            f.fx.materials[1]=OpticalMaterial::glass(rgb(0x00ff00));
            f.sprites.draw(image,{{8,0},{0,8},{10,10}},{},rgb(0xffffff),Blend::Normal,m);
        } else if(n==4||n==5) {
            f.canvas.clear(rgb(0x303030));
            f.light({40,24,38,rgb(0xffffff),1});
            if(n==5) f.fx.lighting.bands=4;
        } else if(n==6||n==7) {
            if(n==6){f.fx.atmosphere.clouds=1;f.fx.atmosphere.coverage=.85f;}
            else f.fx.atmosphere.shafts=.8f;
        } else if(n==8) {
            f.fx.grade.toneMap=ToneMap::Cinema;
            f.fx.exposure=2.2f;
        } else if(n==9||n==10) {
            Water w;w.y=22;
            if(n==10){w.shoreFoam=.95f;w.absorption=1.1f;}
            f.reflect(w);
        } else if(n==11||n==12) {
            f.canvas.clear(rgb(0));
            auto& e=f.fx.particles;e.count=1;e.origin={7,16};e.velocity={24,0};e.variation={};
            e.acceleration={};e.lifetime=2;e.glow=1;e.seed=58+n;e.trail=n==12?.62f:0;
        } else if(n==13||n==14) {
            f.canvas.clear(rgb(0));
            auto& rc=f.fx.lighting.cascades;
            rc.strength=1;rc.spacing=4;rc.diffuse=0;rc.indirectOnly=true;
            rc.edgeGuard=n==14?1:0;
            s.emission=rgb(0xff0000);s.radiance=3;
            f.surface().fill({6,0,5,48},s);
            s={};s.occlusion=1;s.height=1;
            f.surface().fill({25,0,1,48},s);
        } else if(n>=15) {
            auto& ui=f.overlay(large);
            ui.rect(75,28,33,20,rgb(0x00ff00));
            if(n==16) {
                CameraRig rig;rig.center={40.25f,24};
                rig.pixelCamera(f,large);
            }
            if(n>=17) {
                auto& panel=f.fx.overlay;
                panel.region={40,10,160,116}; panel.blur=2.5f;panel.glow=.6f;panel.shadow=.8f;
                if(n==18) {panel.dissolve=1;panel.tint=rgb(0xff00ff);}
            }
        }
    }
    void read(Size size,std::span<const Color> colors) {
        auto at=[&](int x,int y){return colors[y*size.w+x];};
        auto changed=[&](Rect region) {
            int count=0;
            for(int y=region.y;y<region.y+region.h;y++) for(int x=region.x;x<region.x+region.w;x++)
                count+=at(x,y)!=reference[y*size.w+x];
            return count;
        };
        auto unique=[&]{return std::set<Color>(colors.begin(),colors.end()).size();};
        auto energy=[&](std::span<const Color> row) {
            int e=0;for(int y=0;y<size.h;y++)for(int x=26;x<35;x++) e+=row[y*size.w+x]&255;
            return e;
        };
        CHECK(size==(n<15?base:large));
        switch(n) {
        case 1:case 2:
            CHECK(changed({15,7,40,24})>900);
            CHECK(changed({15,7,40,24})==changed({0,0,80,48}));break;
        case 3: CHECK((at(11,11)&255)<25 && at(21,11)==rgb(0x808080));break;
        case 4: CHECK(unique()>25);break;
        case 5: CHECK(unique()>=3 && unique()<=4);break;
        case 6: CHECK(changed({0,0,80,16})>150 && changed({0,30,80,18})==0);break;
        case 7:case 8: CHECK(changed({0,0,80,48})>1000);break;
        case 10: CHECK(changed({0,0,80,22})==0 && changed({0,22,80,26})>1000);break;
        case 11:case 12: {
            auto lit=std::count_if(colors.begin(),colors.end(),[](Color c){return c!=rgb(0);});
            CHECK(n==11?lit==1:lit>1); break;
        }
        case 14: CHECK(energy(colors)<energy(reference));break;
        case 16:
            CHECK(at(15,0)==reference[16] && at(15,0)!=reference[15]);
            CHECK(at(75,28)==rgb(0x00ff00) && at(74,28)!=rgb(0x00ff00));break;
        case 17:
            CHECK(changed({40,10,160,116})>2000);
            CHECK(changed({40,10,160,116})==changed({0,0,320,192}));break;
        case 18: CHECK(at(75,28)!=rgb(0x00ff00) && changed({0,0,320,192})==33*20);break;
        default:reference.assign(colors.begin(),colors.end());
        }
        ++n;
    }
};
}
int main(){return test::run([]{
    cpuChecks();
    Probe p;Config cfg;cfg.hidden=true;cfg.resolution=base;cfg.window=large;
    cfg.limitFrames=19;cfg.readback=[&](Size s,auto colors){p.read(s,colors);};
    run(p,cfg);CHECK(p.n==19);
});}
