#include "cli_help.hpp"
#include <pixelux/runtime.hpp>
#include <iostream>

// Small integration example. A scene owns its ECS, the director runs its
// systems at 120 Hz, and the view submits ordinary sprites and lit surfaces.
using namespace px;
namespace {
struct Lantern final : Scene {
    Entity lamp;
    ActionMap actions;
    bool indirect=true,distances=false,alone=false;
    void enter(Director&) override {
        lamp=world.create("lamp",{{94,87}});
        auto image=std::make_shared<Sprite>(Sprite{6,8,std::vector<Color>(48,rgb(0xffe6a4))});
        auto fire=std::make_shared<Material2D>();
        fire->base.radiance=5;
        fire->base.emission=rgb(0xff962d);
        world.add<SpriteRenderer>(lamp,SpriteRenderer{image,{}, {3,4}}).material=fire;
        actions.bind("x",{Binding::key(Key::A,-1),Binding::key(Key::D),Binding::axis(PadAxis::LeftX)});
        actions.bind("y",{Binding::key(Key::W,-1),Binding::key(Key::S),Binding::axis(PadAxis::LeftY)});
        systems.add("move",[this](World& w,float dt) {
            auto& pos=w.get<Transform>(lamp).position;
            pos=pos+actions.vector("x","y")*(85*dt);
            pos.x=std::clamp(pos.x,4.f,316.f);
            pos.y=std::clamp(pos.y,4.f,176.f);
        });
    }
    void update(Director&,Context& c,float) override {
        actions.update(c.input);
        if(c.input.pressed(Key::Escape)) c.quit=true;
        if(c.input.pressed(Key::Num1)) c.setResolution(320,180);
        if(c.input.pressed(Key::Num2)) c.setResolution(640,360);
        if(c.input.pressed(Key::F1)) distances=!distances;
        if(c.input.pressed(Key::F2)) {indirect=!indirect;alone=false;}
        if(c.input.pressed(Key::F3)) {alone=!alone;indirect=true;}
    }
    void draw(Frame& f,const Context& c) override {
        int k=c.resolution.w/320;
        f.canvas.gradient(0,180*k,rgb(0x11102d),rgb(0x24304c));
        Surface wall;wall.occlusion=1;
        for(auto r:{Rect{138,0,10,116},Rect{200,85,10,95},Rect{65,131,83,9}}) {
            Rect block{r.x*k,r.y*k,r.w*k,r.h*k};
            f.surface().fill(block,wall);
            f.canvas.rect(block.x,block.y,block.w,block.h,rgb(0x0a0d1b));
        }
        drawSprites(f.sprites,world,Camera{{},float(k)});
        auto p=snap(world.matrix(lamp).origin*float(k));
        Light light{float(p.x),float(p.y),float(147*k),rgb(0xff9752),.95f};
        light.shadows=true;
        light.softness=3.f*k;
        f.light(light);
        auto& lighting=f.fx.lighting;
        lighting.sdfShadows=true;
        lighting.showDistance=distances;
        lighting.cascades.strength=indirect?1.f:0.f;
        lighting.cascades.indirectOnly=alone;
        lighting.cascades.interval=4.f*k;
        lighting.cascades.falloff=96.f*k;
        lighting.cascades.spacing=2*k;
        if(!distances && !alone) f.fx.bloom=.24f;
    }
};
}
int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "PixeluxRuntime [--capture result.png]\n";
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    Director game;
    game.push(std::make_unique<Lantern>());
    Config c;
    c.title="Pixelux Runtime";
    c.resolution={320,180};
    c.window={960,540};
    if(argc==3 && std::string_view(argv[1])=="--capture") {
        c.hidden=true;c.limitFrames=3;c.capture=argv[2];
    } else if(argc!=1) {
        std::cerr<<usage;
        return 2;
    }
    return run(game,c);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
