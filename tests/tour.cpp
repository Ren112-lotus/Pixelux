#include "lake.hpp"
#include <iostream>
#include <stdexcept>
#include <cstdio>
using namespace px;
namespace {
void verify(bool test, const char* message) {
    if (!test) throw std::runtime_error(message);
}
struct Replay final: Game {
    int tick=0,frame=0;
    bool record=false;
    std::unique_ptr<Game> game=lake::makeLake();
    void update(Context& c,float dt) override {
        Input& in=c.input;
        in={};
        auto press=[&](Key k){in.edge[int(k)]=true;};
        if(record) {
            if(tick==78 || tick==146 || tick==217 || tick==1180 || tick==1270) press(Key::E);
            if(tick>=305 && tick<1020) {
                in.held[int(Key::D)]=true;
                in.held[int(Key::Shift)]=true;
            }
            if(tick==365 || tick==815) press(Key::Space);
            if(tick==340 || tick==765 || tick==1110) press(Key::T);
            if(tick==1040) in.held[int(Key::A)]=true;
            if(tick%2==0) {
                char file[64];
                std::snprintf(file,sizeof(file),"frames/%05d.png",tick/2);
                c.capture=file;
            }
        } else {
            constexpr Key keys[]={Key::Num1,Key::Num2,Key::Num3,Key::Num4,Key::Num5,Key::Num6,Key::Num3};
            if (tick%2==0 && tick<14) press(keys[tick/2]);
            if (tick==14) {press(Key::F1);press(Key::F2);press(Key::T);}
            if (tick==26) press(Key::F1); // Close the panel above the sampled moon.
            if (tick==17) {press(Key::E);press(Key::Space);}
            if (tick==28) {in.inside=true;in.clicked=true;in.mouse={42,40};}
            if (tick==35 || tick==42) press(Key::P);
            if (tick==45) press(Key::R);
            in.held[int(Key::D)]=tick>=16;
        }
        game->update(c,dt);
        ++tick;
    }
    void draw(Frame& f,const Context& c) override {
        if (!record && frame<7) {
            constexpr Size expected[]={{256,144},{320,180},{480,270},{640,360},{960,540},{1280,720},{480,270}};
            verify(f.canvas.size()==expected[frame],"Runtime resolution switch failed");
        }
        game->draw(f,c);
        verify(f.hasWater() && f.lights().size()>8,"Lake effects are missing");
        verify(f.background().size()==c.resolution,"Reflection layer extent mismatch");
        ++frame;
    }
};
}
int main(int argc,char** argv) try {
    Replay replay;
    replay.record=argc==2 && std::string(argv[1])=="--record";
    Config config;
    config.limitFrames=replay.record?720:27;
    config.hidden=true;
    if(!replay.record) config.capture="lake-test.png";
    run(replay,config);
    verify(replay.frame==config.limitFrames,"Missing frames");
    if(!replay.record) {
        auto img=Sprite::load(config.capture);
        verify(img.w==480 && img.h==270,"Invalid final capture");
        auto px=img.pixels[61*img.w+139];
        verify((px&255)>140 && ((px>>24)==255),"Expected luminous moon");
        std::filesystem::remove(config.capture);
    }
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
