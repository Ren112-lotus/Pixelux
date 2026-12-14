#include <pixelux/pixelux.hpp>
#include <iostream>
using namespace px;
struct Probe:Game {
    int n=0;
    void update(Context& c,float) override {
        if (++n==3) c.setResolution(640,360);
        if (n==6) c.setResolution(480,270);
    }
    void draw(Frame& f,const Context&) override {
        auto& c=f.canvas;
        c.gradient(0,170,rgb(0x142345),rgb(0xff5b6c));
        c.ellipse(120,78,36,36,rgb(0xffebce));
        f.reflect({170,rgb(0x134765),.3,1,120});
        f.light({120,78,100,rgb(0xff8022),.8});
        c.rect(218,170,100,8,rgb(0xf7c282));
        f.fx.bloom=.5;
        c.rect(0,0,4,4,rgb(0x112233));
    }
};
int main() try {
    Probe g;
    Config c;
    c.hidden=true; c.limitFrames=8; c.capture="probe.png";
    run(g,c);
    const auto img=Sprite::load(c.capture);
    if (img.w!=480 || img.h!=270 || img.pixels.front()!=rgb(0x112233)) return 2;
    if ((img.pixels[78*480+120]&255)<235) return 3;
    if (img.pixels[215*480+120]==img.pixels[215*480+40]) return 4;
    std::filesystem::remove(c.capture);
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
