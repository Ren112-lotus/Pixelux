#include <pixelux/pixelux.hpp>
#include <iostream>
#include <stdexcept>
#include <set>
#include <string_view>

using namespace px;
namespace {
void expect(bool ok,std::string_view message) {
    if(!ok) throw std::runtime_error(std::string(message));
}
int red(Color c) { return c&255; }
int green(Color c) { return (c>>8)&255; }
Color pixel(const Sprite& s,int x,int y) { return s.pixels.at(size_t(y)*s.w+x); }
size_t changes(const Sprite& a,const Sprite& b) {
    expect(a.w==b.w && a.h==b.h,"unexpected extent change");
    size_t n=0;
    for(size_t i=0;i<a.pixels.size();++i) n+=a.pixels[i]!=b.pixels[i];
    return n;
}
struct Check final: Game {
    using Paint=std::function<void(Frame&)>;
    std::vector<Paint> cases;
    std::vector<Sprite> frames;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.fx.time=2.f+frames.size()*.016f;
        cases.at(frames.size())(f);
    }
    size_t add(Paint paint) { cases.push_back(std::move(paint)); return cases.size()-1; }
    void runAll() {
        Config config;
        config.hidden=true;
        config.resolution={128,80};
        config.window={512,320};
        config.limitFrames=int(cases.size());
        config.readback=[&](Size s,std::span<const Color> pixels){
            frames.push_back({s.w,s.h,std::vector<Color>(pixels.begin(),pixels.end())});
        };
        run(*this,config);
        expect(frames.size()==cases.size(),"incomplete capture");
    }
};
}
int main() try {
    Check test;
    const auto dual=test.add([](Frame& f){
        f.canvas.clear(rgb(0x1a3456));
        f.canvas.pixel(1,1,rgb(0xf0ab56));
        auto& overlay=f.overlay({256,160});
        overlay.pixel(2,2,rgb(0x00ff00));
    });
    auto checker=[](Frame& f) {
        for(int x=0;x<128;x+=2) f.canvas.rect(x,0,1,80,rgb(0xffffff));
        f.overlay({256,160});
    };
    const auto nearest=test.add(checker);
    const auto linear=test.add([=](Frame& f) {checker(f);f.filterBase=true;});
    auto shadow=[](Frame& f,int y,Color glass,bool shadows=true) {
        f.canvas.clear(rgb(0x0c0c0c));
        Surface s;
        s.occlusion=1;s.height=1;s.transmission=glass;
        f.surface().fill({45,33,4,14},s);
        Light l{25.f,float(y),110,rgb(0xffffff),1.9f};
        l.shadows=shadows;
        f.light(l);
    };
    const auto lit=test.add([=](Frame& f) { shadow(f,40,rgb(0),false); });
    const auto dark=test.add([=](Frame& f) { shadow(f,40,rgb(0)); });
    const auto moved=test.add([=](Frame& f) { shadow(f,10,rgb(0)); });
    const auto colored=test.add([=](Frame& f) { shadow(f,40,rgb(0xff0000)); });
    const auto soft=test.add([=](Frame& f) {
        Surface s;s.occlusion=1;s.height=1;
        f.canvas.clear(rgb(0x0c0c0c)); f.surface().fill({45,33,4,14},s);
        Light l{25,40,110,rgb(0xffffff),1.9f};
        l.shadows=true;l.softness=14; f.light(l);
    });
    const auto hdr=test.add([](Frame& f){
        Surface s;s.emission=rgb(0xffffff);s.radiance=2;
        f.surface().fill({0,0,64,80},s);
        s.radiance=6;
        f.surface().fill({64,0,64,80},s);
        f.fx.grade.toneMap=ToneMap::Reinhard;
    });
    const auto lut=test.add([](Frame& f){
        f.canvas.clear(rgb(0x336699));
        f.fx.grade.lut=std::make_shared<Lut3D>(Lut3D::generate(4,[](Vec3 v){return Vec3{v.z,v.x,v.y};}));
    });
    auto ramp=[](Frame& f){
        for(int x=0;x<128;++x) f.canvas.rect(x,0,1,80,mix(rgb(0),rgb(0xffffff),x/127.f));
        f.fx.palette.colors={rgb(0x151529),rgb(0x8f512c),rgb(0xdda545),rgb(0xfff0b0)};
        f.fx.palette.mode=PaletteMode::Nearest;
        f.fx.palette.strength=.32f;
    };
    auto plain=test.add(ramp);
    auto ordered=test.add([=](Frame& f) {ramp(f); f.fx.palette.dither=Dither::Ordered;});
    auto blue=test.add([=](Frame& f) {ramp(f); f.fx.palette.dither=Dither::BlueNoise;});
    auto blue2=test.add([=](Frame& f) {ramp(f); f.fx.palette.dither=Dither::BlueNoise;});
    auto cycle=test.add([=](Frame& f) {
        ramp(f); f.fx.palette.cycleStart=1; f.fx.palette.cycleCount=3;
        f.fx.palette.cycleHz=1; f.fx.time=1;
    });
    const auto sky=test.add([](Frame& f){
        f.canvas.gradient(0,40,rgb(0xe89a56),rgb(0x293557));
        f.reflect({40,rgb(0x061a33),.25f,0});
    });
    const auto ripple=test.add([](Frame& f){
        f.canvas.gradient(0,40,rgb(0xe89a56),rgb(0x293557));
        f.reflect({40,rgb(0x061a33),.25f,0});
        f.ripple({{64,62},21,5,7,14});
    });
    auto bright=[](Frame& f) { f.canvas.rect(55,33,16,14,rgb(0xffffff)); };
    const auto halo=test.add([=](Frame& f) {bright(f); f.fx.optics.halation=1.9f;});
    const auto bloom=test.add([=](Frame& f) {bright(f); f.fx.bloom=.9f;});
    const auto block=test.add([=](Frame& f) {bright(f); f.fx.bloom=.9f; f.fx.optics.bloomPixel=5;});
    const auto ghost=test.add([](Frame& f) { f.fx.display.ghosting=.52f; f.fx.resetHistory=true; f.canvas.clear(rgb(0xff0000)); });
    test.add([](Frame& f) {f.fx.display.ghosting=.52f;f.canvas.clear(rgb(0x0000ff));});
    test.add([](Frame& f) {f.fx.display.ghosting=.52f;f.fx.resetHistory=true;f.canvas.clear(rgb(0x0000ff));});
    const auto gpu=test.add([](Frame& f) {
        f.fx.particles.count=500;f.fx.particles.origin={64,65};
        f.fx.particles.spread={13,12};
    });
    test.add([](Frame& f) {
        f.fx.particles.count=500;f.fx.particles.origin={64,65};
        f.fx.particles.spread={13,12};
    });
    const auto meter=test.add([](Frame& f){
        f.fx.grade.autoExposure=1;f.fx.grade.middleGray=.5f;f.canvas.clear(rgb(0x202020));
    });
    const auto adapt=test.add([](Frame& f){
        f.fx.grade.autoExposure=1;f.fx.grade.middleGray=.5f;f.canvas.clear(rgb(0xb0b0b0));
    });
    const auto clipped=test.add([](Frame& f){
        f.fx.hdr=false;
        Surface s;s.emission=rgb(0xffffff);s.radiance=6;
        f.surface().fill({0,0,128,80},s);
        f.fx.grade.toneMap=ToneMap::Reinhard;
    });
    const auto gaussian=test.add([](Frame& f){
        f.canvas.pixel(40,40,rgb(0xffffff));f.fx.optics.gaussian=2;
    });
    const auto constant=test.add([](Frame& f){
        f.canvas.clear(rgb(0x703b5d));f.fx.optics.gaussian=4;
    });
    const auto masked=test.add([](Frame& f){
        Surface m;m.lightMask=1;
        f.surface().fill({0,0,64,80},m);
        m.lightMask=2;
        f.surface().fill({64,0,64,80},m);
        Light torch{64,40,66,rgb(0xffffff),1};
        torch.mask=2;
        f.light(torch);
    });
    auto air=[](Frame& f,bool cloud,bool beam) {
        f.fx.atmosphere.volumeLight=beam?1.f:0;
        f.fx.atmosphere.volumeFog=cloud?.92f:0;
        f.light({48,38,76,rgb(0xffaf55),.5f});
    };
    auto clear=test.add([&](Frame& f){air(f,false,false);});
    auto fog=test.add([&](Frame& f){air(f,true,false);});
    auto volume=test.add([&](Frame& f){air(f,true,true);});
    const auto split=test.add([](Frame& f){
        f.canvas.clear(rgb(0x111133));
        auto& other=f.view({4,4},{8,8,48,48},.75f,rgb(0x33bbcc));
        other.canvas.clear(rgb(0x112233));
        other.fx.grade.invert=1;
        other.overlay({8,8}).pixel(2,2,rgb(0x17e6bb));
    });
    auto twoTracks=[](Frame& f,Color first,Color second,bool reset,bool freeze) {
        auto& view=f.view({64,40},{0,0,128,80},.5f);
        f.canvas.clear(first);
        view.canvas.clear(second);
        for(auto* target:{&view,&f}) {
            target->fx.display.ghosting=.5f;
            target->fx.resetHistory=reset;
            target->fx.holdHistory=freeze;
        }
    };
    auto independent=test.add([&](Frame& f){twoTracks(f,rgb(0xff0000),rgb(0x00ff00),true,false);});
    test.add([&](Frame& f){twoTracks(f,rgb(0),rgb(0),false,false);});
    test.add([&](Frame& f){twoTracks(f,rgb(0xffffff),rgb(0xffffff),false,true);});
    const auto reverse=test.add([](Frame& f){
        f.canvas.clear(rgb(0));
        f.fx.palette.colors={rgb(0xff0000),rgb(0x00ff00),rgb(0x0000ff)};
        f.fx.palette.mode=PaletteMode::IndexedRed;
        f.fx.palette.cycleHz=-1;f.fx.palette.cycleCount=3;f.fx.time=1;
    });
    const auto mirror=test.add([](Frame& f) {
        f.canvas.rect(0,30,128,2,rgb(0xff0000));
        Water water{40,rgb(0),0,0};
        water.mirrorScale=1;
        f.reflect(water);
    });
    test.runAll();
    const auto& t=test.frames;
    expect(t[dual].w==256 && t[dual].h==160 && pixel(t[dual],2,2)==rgb(0x00ff00)
        && pixel(t[dual],3,2)==rgb(0xf0ab56) && pixel(t[dual],3,3)==rgb(0xf0ab56),"dual resolution");
    expect(red(pixel(t[nearest],1,1))==255 && red(pixel(t[linear],1,1))<220,"pixel perfect");
    expect(red(pixel(t[lit],68,40))>50 && red(pixel(t[dark],68,40))<18 &&
           red(pixel(t[moved],68,40))>35,"moving occluder shadow");
    expect(red(pixel(t[colored],68,40))>50 && green(pixel(t[colored],68,40))<18,"colored transmission");
    expect(changes(t[dark],t[soft])>150,"penumbra");
    expect(red(pixel(t[hdr],9,2))>160 && red(pixel(t[hdr],98,2))>210,"HDR highlights survive tone mapping");
    expect(pixel(t[lut],35,27)==rgb(0x993366),"trilinear LUT");
    for(auto i:{plain,ordered,blue,cycle}) {
        std::set<Color> colors(t[i].pixels.begin(),t[i].pixels.end());
        std::cout<<"palette case "<<i<<" has "<<colors.size()<<" colors";
        for(auto c:colors) std::cout<<" "<<std::hex<<c<<std::dec;
        std::cout<<'\n';
        expect(colors==std::set<Color>{rgb(0x151529),rgb(0x8f512c),rgb(0xdda545),rgb(0xfff0b0)},"palette leakage");
    }
    expect(changes(t[plain],t[ordered])>200 && changes(t[blue],t[ordered])>200,"dither type");
    expect(changes(t[blue],t[blue2])==0,"blue-noise pattern must be stable");
    expect(pixel(t[cycle],1,1)==pixel(t[plain],1,1) && changes(t[cycle],t[plain])>2048,"palette cycle range");
    expect(changes(t[sky],t[ripple])>100,"ripples");
    expect(red(pixel(t[halo],53,40))>green(pixel(t[halo],53,40)),"halation tint");
    expect(red(pixel(t[bloom],53,40))>0 && changes(t[bloom],t[block])>70,"pixel bloom");
    expect(red(pixel(t[ghost+1],3,3))>100 && red(pixel(t[ghost+2],3,3))==0,"history reset");
    expect(changes(t[gpu],t[gpu+1])>80,"GPU particle integration");
    expect(std::abs(red(pixel(t[meter],3,3))-128)<2,"exposure meter");
    expect(red(pixel(t[adapt],3,3))>200,"exposure changes gradually");
    expect(std::abs(red(pixel(t[clipped],98,2))-128)<2,"LDR lighting limit");
    auto g=[&](int x,int y) {return red(pixel(t[gaussian],x,y));};
    expect(g(40,40)>g(39,40) && g(39,40)>g(38,40) && g(39,40)==g(40,41) &&
           g(38,40)==g(42,40) && g(44,40)==0,"Gaussian impulse response");
    for(auto c:t[constant].pixels) expect(c==rgb(0x703b5d),"blur preserves a constant image");
    expect(red(pixel(t[masked],61,40))==0 && red(pixel(t[masked],67,40))>100,"light group membership");
    expect(changes(t[clear],t[fog])>5000 && changes(t[fog],t[volume])>1500,"scattering and fog");
    expect(pixel(t[split],9,9)==rgb(0xeeddcc) && pixel(t[split],20,20)==rgb(0x17e6bb) &&
           pixel(t[split],44,31)==rgb(0x33bbcc) && pixel(t[split],45,31)==rgb(0x111133) &&
           pixel(t[split],5,31)==rgb(0x111133),"scaled offscreen view with its own color correction and overlay");
    auto left=pixel(t[independent+1],10,9),right=pixel(t[independent+1],100,9);
    expect(green(left)>120 && red(left)==0 && red(right)>120 && green(right)==0,"independent view histories");
    expect(changes(t[independent+1],t[independent+2])==0,"freeze temporal history");
    expect(pixel(t[reverse],16,16)==rgb(0x0000ff),"negative palette cycling direction");
    expect(red(pixel(t[mirror],45,49))>180 && red(pixel(t[mirror],45,51))<90,"mirror coordinates");
    std::cout<<"GPU pixel checks passed across "<<t.size()<<" frames\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"Vulkan effects test: "<<e.what()<<'\n';
    return 1;
}
