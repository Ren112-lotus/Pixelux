#include "../examples/cli_help.hpp"
#include <pixelux/pixelux.hpp>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace px;
namespace {
enum Work { Base, Sprites, Culling, LightGrid, Sdf, Cascades, Combined, Retained, SingleEmitter, ManyEmitters, Panels, Count };
constexpr std::array names{"base","sprites","culling","lighting","sdf","cascades","combined","retained","one_emitter","sixteen_emitters","sixteen_panels"};
struct Benchmark final:Game {
    Work work=Base;
    std::shared_ptr<const Sprite> tex=std::make_shared<Sprite>(Sprite{4,4,std::vector<Color>(16,rgb(0xafeeff,190))});
    std::vector<FrameStats> samples;
    std::shared_ptr<const SurfaceMap> fixed;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        auto [w,h]=f.canvas.size();
        f.canvas.clear(rgb(0x182334));
        if(work==SingleEmitter || work==ManyEmitters) {
            int emitters=work==SingleEmitter?1:16;
            for(int i=0;i<emitters;++i) {
                GpuEmitter group;
                group.count=16384/emitters;group.seed+=i;
                group.origin={w*.5f,h*.68f};group.spread={w*.42f,h*.28f};
                f.emit(1+i,group);
            }
            return;
        }
        if(work==Panels) {
            auto& ui=f.overlay({w,h});
            for(int y=0;y<4;++y) for(int x=0;x<4;++x) {
                OverlayFX effect;
                effect.region={x*w/4,y*h/4,std::max(1,w/4),std::max(1,h/4)};
                effect.blur=4;effect.shadow=.5f;effect.glow=.3f;effect.tint=rgb(0x36516e,128);
                f.overlayEffect(effect);
                ui.rect(x*w/4+w/16,y*h/4+h/16,w/8,h/8,rgb(0x7dd6ba,150));
            }
            return;
        }
        if(work==Sprites || work==Culling || work>=Combined) {
            auto image=f.sprites.texture(tex);
            int total=work==Culling?100000:10000;
            for(int i=0;i<total;++i) {
                float x=work==Culling && i>=1000?-20.f:float((i*1097)%w);
                float y=float((i*3991+i/w*13)%h);
                f.sprites.draw(image,{{1,0},{0,1},{x,y}});
            }
        }
        if(work>=LightGrid) {
            auto& fx=f.fx.lighting;
            fx.sdfShadows=work!=LightGrid;
            if(work>=Cascades) fx.cascades.strength=.7f;
            SurfaceMap* map=fixed?nullptr:&f.surface();
            for(int i=1;i<=8;++i) {
                int x=w*i/9,y=h*(i%2?1:3)/4;
                Surface wall;wall.height=.9f;wall.occlusion=1;
                if(map) map->fill({x-4,y-h/7,8,h*2/7},wall);
                Surface lamp;lamp.emission=rgb(0xff944f);lamp.radiance=2;
                if(map) map->fill({x-14,y-4,6,8},lamp);
                Light l{float(x-12),float(y),h*.4f,rgb(0xffac65),1};
                l.shadows=true;
                f.light(l);
            }
            if(work==Retained) {
                if(!fixed) fixed=std::make_shared<const SurfaceMap>(*map);
                f.useSurface(fixed);
            }
        }
        if(work>=Combined) {
            f.fx.particles.count=16384;
            f.fx.particles.origin={w*.5f,h*.8f};
            f.fx.particles.spread={w*.36f,h*.1f};
            f.fx.bloom=.35f;
            f.fx.grade.toneMap=ToneMap::ACES;
        }
    }
    void report(std::ostream& out,Size s) const {
        auto percentile=[&](auto field,double fraction=.5) {
            std::vector<double> values;
            for(auto& entry:samples) values.push_back(field(entry));
            std::sort(values.begin(),values.end());
            return values.at(size_t(std::ceil(fraction*values.size()))-1);
        };
        const auto& last=samples.back();
        out<<names[work]<<','<<s.w<<','<<s.h<<','<<samples.size()<<','<<last.submitted<<','<<last.visible
           <<','<<last.activeTiles<<','<<last.dispatches<<','<<last.uploadedBytes<<','<<last.allocatedBytes
           <<std::fixed<<std::setprecision(5)
           <<','<<percentile([](auto& a){return a.drawMs;})
           <<','<<percentile([](auto& a){return a.recordMs;})
           <<','<<percentile([](auto& a){return a.gpuMs;})
           <<','<<percentile([](auto& a){return a.gpuMs;},.95)
           <<','<<percentile([](auto& a){return a.gpu.sprites;})
           <<','<<percentile([](auto& a){return a.gpu.lighting;})
           <<','<<percentile([](auto& a){return a.gpu.indirect;})
           <<','<<percentile([](auto& a){return a.gpu.post;})
           <<','<<percentile([](auto& a){return a.gpu.present;})
           <<','<<last.activeEmitters<<','<<last.activeParticles<<','<<last.overlayRegions<<'\n';
        out.flush();
        if(!out) throw std::runtime_error("Cannot write benchmark result");
    }
};
int number(std::string_view s) {
    int n=0;
    auto end=s.data()+s.size();
    auto [ptr,ec]=std::from_chars(s.data(),end,n);
    if(ptr!=end || ec!=std::errc() || n<1 || n>10000) throw std::invalid_argument("Invalid positive integer");
    return n;
}
}
int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "PixeluxBench [results.csv [width height samples]]\n";
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    if(argc!=1 && argc!=2 && argc!=5) {
        std::cerr<<usage;
        return 2;
    }
    Config c;
    c.title="Pixelux benchmark";
    c.window={960,540};
    c.hidden=true;
    c.shortcuts=false;
    if(argc==5) c.resolution={number(argv[2]),number(argv[3])};
    if(!validResolution(c.resolution)) throw std::invalid_argument("Invalid resolution");
    constexpr int skip=12;
    c.limitFrames=skip+(argc==5?number(argv[4]):60);
    std::ofstream file;
    if(argc>1) file.open(argv[1]);
    auto& out=argc>1?static_cast<std::ostream&>(file):std::cout;
    if(!out) throw std::runtime_error("Cannot open benchmark results");
    out<<"case,width,height,samples,submitted,visible,tiles,dispatches,uploaded_B,buffers_B,draw_ms,record_ms,gpu_ms,gpu_p95_ms,sprites_ms,lighting_ms,indirect_ms,post_ms,present_ms,emitters,particles,ui_regions\n";
    for(int i=0;i<Count;++i) {
        Benchmark game;
        game.work=Work(i);
        c.profile=[&](const FrameStats& frame){if(frame.frame>=skip) game.samples.push_back(frame);};
        if(run(game,c) || int(game.samples.size())!=c.limitFrames-skip) return 1;
        game.report(out,c.resolution);
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
