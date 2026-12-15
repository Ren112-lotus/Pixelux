#include "check.hpp"
#include <pixelux/pixelux.hpp>
using namespace px;
namespace {
constexpr Size base{81,49};
struct Probe:Game {
    int n=0;
    std::vector<FrameStats> stats;
    std::vector<Color> reference;
    std::shared_ptr<const SurfaceMap> map;
    std::shared_ptr<const Sprite> image=std::make_shared<Sprite>(Sprite{1,1,{rgb(0x202733)}});
    Probe() {
        SurfaceMap m;m.reset(base);
        Surface wall;wall.height=1;wall.occlusion=1;wall.material=1;
        m.fill({46,0,3,49},wall);
        Surface bright;bright.emission=rgb(0xffae21);bright.radiance=2;
        m.fill({10,1,3,47},bright);map=std::make_shared<const SurfaceMap>(std::move(m));
    }
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.fx.time=0;f.fx.materials[1]=OpticalMaterial::ice();
        f.canvas.clear(rgb(0x202733));
        if(n!=3) f.useSurface(map);
        auto& l=f.fx.lighting;
        l.sdfShadows=true;
        if(n!=5) l.cascades.strength=.9f;
        if(n==2) f.surface().reset(base);
        if(n==7) {
            Light source{0,0,12,rgb(0xff0000),.5f};
            source.cookie=image;f.light(source);
        }
        if(n==9) {
            auto m=std::make_shared<Material2D>();m->base.emission=rgb(0x00ff00);m->base.radiance=2;
            m->base.material=1;
            f.sprites.draw(image,{{4,0},{0,4},{61,25}},{},rgb(0xffffff),Blend::Normal,m);
        }
    }
    void read(Size s,std::span<const Color> values) {
        CHECK(s==base);
        if(!n) reference.assign(values.begin(),values.end());
        else if(n==2||n==3) CHECK(std::all_of(values.begin(),values.end(),[](Color c){return c==rgb(0x202733);}));
        else if(n==9) CHECK((values[26*base.w+62]>>8&255)>245);
        else if(n!=5&&n!=7) CHECK(std::equal(values.begin(),values.end(),reference.begin()));
        ++n;
    }
};
}
int main(){return test::run([]{
    Frame f;f.begin({3,2},0);Probe p;REJECTS(f.useSurface(p.map));REJECTS(f.useSurface({}));
    f.begin(base,0);f.useSurface(p.map);CHECK(f.retainedSurface());
    f.surface().reset(base);CHECK(!f.retainedSurface() && p.map->get(46,0).height==1);
    bool device=false;
    Config c;c.hidden=true;c.resolution=base;c.window={324,196};c.limitFrames=12;
    c.deviceReady=[&](auto& info){device=!info.name.empty() && info.storageBufferLimit>0 && info.vulkanVersion>0;};
    c.profile=[&](auto& frame){p.stats.push_back(frame);};
    c.readback=[&](Size s,auto values){p.read(s,values);};
    run(p,c);CHECK(device && p.n==12 && p.stats.size()==12);
    CHECK(p.stats[1].uploadedBytes+p.map->storage().size_bytes()==p.stats[0].uploadedBytes);
    CHECK(p.stats[0].dispatches>p.stats[1].dispatches);
    for(int k=0;k<12;++k) {
        auto& row=p.stats[k];
        CHECK(row.reusedFields==uint32_t(k==1 || k==11));
        CHECK(row.reusedSurfaces==uint32_t(k==1 || k>=5));
    }
});}
