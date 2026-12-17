#include "cli_help.hpp"
#include "showcase_scene.hpp"
#include "showcase_music.hpp"
#include <charconv>
#include <iostream>
namespace showcase {
constexpr Size output{960,540};
constexpr std::array<Size,4> sizes{{{320,180},{480,270},{640,360},{960,540}}};
constexpr Color mint=rgb(0x93f2ce),gold=rgb(0xffd997),cream=rgb(0xfff2d9),muted=rgb(0xb4c4d4);
struct Demo final:Game {
    Scene scene;
    Font font=Font::system();
    DebugOverlay debug{font};
    AdaptiveQuality scaler;
    World world;
    int mode=0;
    unsigned emitters=15,panels=15;
    static Rect effectKey(int i) {return {190+i*148,17,136,38};}
    bool active=true,paused=false,clean=false,split=false,adaptive=false;
    float progress=.5f,time=3.75f;
    bool verify=false,capture=false;
    int sample=0;
    std::vector<Color> baseline;
    Canvas enlargedHud{output};
    std::filesystem::path proof;
    bool japanese=font.supports(U'月');
#ifdef PIXELUX_WITH_AUDIO
    Music music;
#endif
    Demo() {
        world.create("lake",{{139,61}});
        debug.command("effect",[this](auto value){
            if(value=="on"||value=="off") active=value=="on";
            return std::string(titles[mode].en)+(active?" on":" off");
        });
    }
    static bool hit(Point p,Rect r) {return p.x>=r.x&&p.x<r.x+r.w&&p.y>=r.y&&p.y<r.y+r.h;}
    static Point pointer(const Input& in) {
        return in.inside?Point{int(in.cursor.x*output.w),int(in.cursor.y*output.h)}:Point{-1,-1};
    }
    void update(Context& c,float dt) override {
        auto& in=c.input;
        if(verify||capture) return;
        if(in.pressed(Key::F1)) debug.visible=!debug.visible;
        if(in.pressed(Key::Escape)) {
            if(debug.visible) debug.visible=false;else c.quit=true;
            return;
        }
        if(debug.visible) return;
        auto mouse=pointer(in);
        auto click=[&](Rect area){return !clean&&in.clicked&&hit(mouse,area);};
        int prev=mode;
        if(in.pressed(Key::Right)||in.pressed(Key::Tab)||in.pads[0].pressed(PadButton::RB)||
           click({820,454,42,44})||in.scroll<0) mode=(mode+1)%Count;
        if(in.pressed(Key::Left)||in.pads[0].pressed(PadButton::LB)||click({98,454,42,44})||in.scroll>0)
            mode=(mode+Count-1)%Count;
        if(click({415,455,17*Count,44})) mode=(mouse.x-415)/17;
        if(prev!=mode) {active=true;progress=.5f;}
        bool onKey=false;
        if(mode==Constellation) for(int i=0;i<4;++i) {
            if(!clean && hit(mouse,effectKey(i))) onKey=true;
            if(in.pressed(Key(int(Key::Num5)+i)) || click(effectKey(i))) {
                auto& mask=(in.down(Key::Shift)||in.down(Key::RightShift))?panels:emitters;
                mask^=1u<<i;
                active=true;
            }
        }
        bool was=active;
        if(in.pressed(Key::Space)||in.pads[0].pressed(PadButton::A)||click({689,454,108,45})) {
            if(split) {split=false;active=true;} else active=!active;
        }
        if(in.pressed(Key::H)) clean=!clean;
        if(in.pressed(Key::P)) paused=!paused;
        if(in.pressed(Key::C)) {split=!split;active=true;}
        if(in.pressed(Key::Q)) {adaptive=!adaptive;scaler.reset();}
        if(split&&!onKey&&in.mouseDown&&in.inside&&(clean||mouse.y<438)) progress=std::clamp(in.cursor.x,.04f,.96f);
        for(int i=0;i<4;++i) if(in.pressed(Key(int(Key::Num1)+i))) c.setResolution(sizes[i].w,sizes[i].h);
#ifdef PIXELUX_WITH_AUDIO
        try {
            if(in.pressed(Key::M)) music.toggle();
            if(in.pressed(Key::R)) music.room((music.space+1)%3);
            if(was!=active||prev!=mode||in.pressed(Key::M)) music.vary(active);
        } catch(const std::exception& ex) {
            music.audio.stopAll();music.layers.clear();music.playing=false;
            debug.log(ex.what());debug.visible=true;
        }
#else
        (void)was;
#endif
        if(!paused) time+=dt;
    }
    void hud(Frame& f,const Context& ctx,bool enabled,bool compare) {
        bool doubled=f.outputSize().w==output.w*2;
        auto& c=doubled?enlargedHud:f.overlay(output);
        if(doubled) c.clear();
        if(clean) return;
        auto pointerNow=pointer(ctx.frameInput);
        auto text=[&](Point p,std::string_view line,int height,Color ink) {font.draw(c,p,line,{height,ink});};
        auto plate=[&](Rect r,Color ink) {
            c.rect(r.x+4,r.y,r.w-8,r.h,ink);
            c.rect(r.x,r.y+4,4,r.h-8,ink);
            c.rect(r.x+r.w-4,r.y+4,4,r.h-8,ink);
        };
        auto key=[&](int x,int dir) {
            bool hot=hit(pointerNow,{x-20,454,42,44});
            plate({x-18,458,36,36},hot?rgb(0x498277):rgb(0x284055));
            for(int i=-6;i<=6;++i) c.rect(x+(3-std::abs(i))*dir-1,476+i,3,1,hot?cream:mint);
        };
        if(mode==Constellation) {
            static constexpr Caption labels[]={{"蛍","Fireflies"},{"火の粉","Embers"},{"雪","Snow"},{"魔法","Magic"}};
            static constexpr Color colors[]{rgb(0xbdff98),rgb(0xffbd79),rgb(0xa9deff),rgb(0xe1adff)};
            for(int i=0;i<4;++i) {
                auto area=effectKey(i);
                const bool show=enabled && (emitters&(1u<<i));
                const bool shader=enabled && (panels&(1u<<i));
                Color accent=colors[i];
                if(shader) {
                    OverlayFX panel;panel.region=area;panel.blur=2+i*.7f;
                    panel.tint=mix(rgb(0x051227,204),alpha(accent,196),.12f);
                    panel.shadow=.8f;panel.glow=show?.47f:.12f;panel.glowColor=accent;panel.radius=4;
                    f.overlayEffect(panel);
                }
                bool hot=hit(pointerNow,area);
                plate(area,shader?rgb(0x081525,110):rgb(0x0e192b,227));
                if(hot) plate(area,alpha(accent,42));
                c.rect(area.x+4,area.y,area.w-8,1,alpha(accent,shader?211:70));
                c.rect(area.x+8,area.y+9,20,20,show?accent:rgb(0x3a475c));
                text({area.x+14,area.y+10},std::to_string(i+5),16,show?rgb(0x152239):cream);
                text({area.x+36,area.y+8},japanese?labels[i].name:labels[i].en,japanese?19:16,show?cream:muted);
                c.ellipse(area.x+area.w-14,area.y+19,3,3,show?accent:rgb(0x53617a));
            }
        }
        if(mode==Panel) {
            if(enabled) {
                auto& panel=f.fx.overlay;
                panel.region={311,189,338,138};panel.blur=4;panel.glow=.52f;panel.shadow=.87f;
                panel.radius=7;panel.tint=rgb(0x132942,148);panel.glowColor=mint;
            }
            plate({311,189,338,138},rgb(0x101935,91));
            for(int y:{189,326}) {
                c.rect(316,y,328,1,alpha(gold,211));
                c.ellipse(480,y,3,3,gold);
            }
            c.blit(scene.charm,{0,0,61,61},{338,226,64,64});
            text({428,213},"LUMEN  /  03",15,gold);
            text({426,237},japanese?"夜明けの紋章":"Crest of Dawn",29,cream);
            text({428,281},japanese?"月の光を宿したお守り":"A moonlit charm",17,mint);
        }
        plate({88,445,784,76},rgb(0x080e1b,166));
        plate({88,443,784,76},rgb(0x192639,220));
        c.rect(93,443,774,1,rgb(0x87d6b7,180));
        c.rect(93,518,774,1,rgb(0x6b7e8d,160));
        key(119,-1);key(841,1);
        auto name=titles[mode];
        std::string id=(mode<9?"0":"")+std::to_string(mode+1);
        text({155,448},"PIXELUX  "+std::to_string(version.major)+"    /    "+id+"   OF   "+std::to_string(Count),14,gold);
        text({153,466},japanese?name.name:name.en,25,cream);
        if(japanese) text({155,495},name.en,15,muted);
        c.rect(393,457,1,48,rgb(0x466079));
        text({415,452},std::to_string(ctx.resolution.w)+" x "+std::to_string(ctx.resolution.h)+
            (adaptive?"     AUTO":"")+(paused?"     PAUSE":""),16,cream);
        for(int i=0;i<Count;++i) {
            bool hot=hit(pointerNow,{415+17*i,455,17,44});
            c.rect(416+17*i,478,12,mode==i?6:4,mode==i?mint:hot?gold:rgb(0x57697d));
        }
        std::string status=compare?"SPLIT":active?"ON":"OFF";
        plate({689,459,108,34},active?rgb(0x90f0c6):rgb(0x53617a));
        c.ellipse(707,476,4,4,active?rgb(0x117451):muted);
        text({722,466},status,16,active?rgb(0x112f29):cream);
        std::string hints=japanese?"Space 切替    C 比較    1-4 解像度    H UI    F1 計測":"Space  ON/OFF    C  A/B    1-4  DOT    H  UI    F1  DEBUG";
#ifdef PIXELUX_WITH_AUDIO
        hints+=music.playing?"    R  "+std::string(std::array{"FOREST","HALL","CAVE"}[music.space]):japanese?"    M 音楽":"    M  MUSIC";
#endif
        if(mode==Constellation) hints=japanese?"5-8 粒子    Shift+5-8 パネル    Space 切替    C 比較":"5-8  PARTICLES     Shift+5-8  UI     Space  ON/OFF     C  A/B";
        text({415,494},hints,japanese?15:13,muted);
        if(compare) {
            int x=enabled?output.w-82:24;
            plate({x,20,58,26},rgb(0x0e192b,216));
            text({x+12,24},enabled?"ON":"OFF",15,enabled?mint:gold);
        }
        if(doubled) {
            auto dst=f.overlay(f.outputSize()).data();
            for(int y=0;y<output.h;++y) {
                auto row=dst.data()+4*y*output.w;
                for(int x=0;x<output.w;++x) row[2*x]=row[2*x+1]=c.data()[y*output.w+x];
                std::copy_n(row,2*output.w,row+2*output.w);
            }
        }
    }
    void draw(Frame& f,const Context& ctx) override {
        auto zone=debug.profiler.zone("scene");
        if(verify) {mode=sample/2;active=bool(sample%2);}
        bool compare=split&&!debug.visible;
        // Demonstrating fractional movement requires more output pixels than
        // world pixels even at the largest selectable internal resolution.
        auto target=(mode==Tracking && ctx.resolution==output)?Size{1920,1080}:output;
        auto render=[&](Frame& frame,bool enabled) {
            scene.render(frame,mode,enabled,time,target,emitters);
            hud(frame,ctx,enabled,compare);
            if(adaptive) scaler.apply(frame);
        };
        render(f,compare||active);
        if(compare) {
            auto& other=f.view(ctx.resolution,{0,0,target.w,target.h},progress,rgb(0xffeda0,205));
            render(other,false);
        }
        if(debug.visible) debug.draw(f.overlay(target),ctx.frameInput,&world,nullptr,float(ctx.frameDelta));
    }
    void read(Size size,std::span<const Color> pixels) {
        if(size!=output && !(mode==Tracking && size==Size{1920,1080})) throw std::runtime_error("Incorrect comparison size");
        if(!proof.empty()) Sprite{size.w,size.h,{pixels.begin(),pixels.end()}}.save(
            proof/(std::to_string(mode+1)+(active?"-on.png":"-off.png")));
        if(!active) baseline.assign(pixels.begin(),pixels.end());
        else {
            int count=0;
            for(int y=0;y<(mode==Panel?output.h:434*(size.h/output.h));++y) for(int x=0;x<size.w;++x) {
                size_t i=size_t(y)*size.w+x;
                if(mode==Panel && x>=684 && x<800) continue;
                if(baseline.at(i)!=pixels[i]) ++count;
            }
            std::cout<<mode+1<<" "<<titles[mode].en<<"  "<<count<<" pixels changed\n";
            if(count<100) throw std::runtime_error("Effect comparison is visually empty");
        }
        ++sample;
    }
};
unsigned mask(std::string_view bits) {
    if(bits.size()!=4 || bits.find_first_not_of("01")!=std::string_view::npos)
        throw std::invalid_argument("Provide four switches, such as 1010");
    unsigned result=0;
    for(int i=0;i<4;++i) if(bits[i]=='1') result|=1u<<i;
    return result;
}
int parse(std::string_view value,int max) {
    int n=0;
    auto [ptr,ec]=std::from_chars(value.data(),value.data()+value.size(),n);
    if(ec!=std::errc() || ptr!=value.data()+value.size() || n<1 || n>max)
        throw std::invalid_argument("Option out of range");
    return n-1;
}
}
int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "PixeluxShowcase [--capture image.png] [--mode 1..15] [--emitters 1111] [--panels 1111] [--size 1..4] [--off] [--clean] [--split] [--debug] [--check | --proof folder]\n"
#ifdef PIXELUX_WITH_AUDIO
        "PixeluxShowcase --sound sound.wav\n"
#endif
        ;
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    using namespace showcase;
#ifdef PIXELUX_WITH_AUDIO
    if(argc==3&&std::string_view(argv[1])=="--sound") {Music{}.render(argv[2]);return 0;}
#endif
    Demo demo;
    Config cfg;cfg.title="Pixelux " PIXELUX_VERSION "   /   Moonlit lake";
    cfg.resolution=sizes[1];cfg.window={1440,810};cfg.integerScale=false;
    for(int i=1;i<argc;++i) {
        std::string_view option=argv[i];
        if(option=="--capture"&&i+1<argc){demo.capture=true;cfg.capture=argv[++i];cfg.hidden=true;cfg.limitFrames=2;}
        else if(option=="--mode"&&i+1<argc) demo.mode=parse(argv[++i],Count);
        else if(option=="--size"&&i+1<argc) cfg.resolution=sizes[parse(argv[++i],int(sizes.size()))];
        else if(option=="--emitters"&&i+1<argc) demo.emitters=mask(argv[++i]);
        else if(option=="--panels"&&i+1<argc) demo.panels=mask(argv[++i]);
        else if(option=="--off") demo.active=false;
        else if(option=="--clean") demo.clean=true;
        else if(option=="--debug") demo.debug.visible=true;
        else if(option=="--split") demo.split=true;
        else if(option=="--check") demo.verify=true;
        else if(option=="--proof"&&i+1<argc) {demo.proof=argv[++i];demo.verify=true;}
        else throw std::invalid_argument(std::string(usage));
    }
    if(demo.verify) {
        if(!demo.proof.empty()) std::filesystem::create_directories(demo.proof);
        cfg.limitFrames=Count*2;cfg.hidden=true;demo.clean=demo.split=demo.debug.visible=false;
        cfg.readback=[&](Size s,auto pixels){demo.read(s,pixels);};
    }
    cfg.profile=[&](const FrameStats& stats){
        demo.debug.profiler.record(stats);
        if(demo.adaptive) demo.scaler.observe(stats);
    };
    cfg.deviceReady=[&](auto& device){demo.debug.log(device.name);};
    int code=run(demo,cfg);
    return demo.verify&&demo.sample!=Count*2?1:code;
} catch(const std::exception& ex) {
    std::cerr<<ex.what()<<'\n';return 1;
}
