#include <pixelux/gameplay.hpp>
#include <iostream>
#include <string_view>
using namespace px;

// A minimal, asset-free platform game. Replace the in-memory sprites with
// Sprite::load("atlas.png") to use artwork from your own project.
class Starter final : public Game {
    Tilemap map{40,8,std::vector<int>(40*23,-1)};
    Sprite tiles{8,8,std::vector<Color>(64,rgb(0x213957))};
    Sprite hero{16,8,std::vector<Color>(128)};
    Animation walk{8,8,2,0,2,7};
    Body body{{51,90},{8,8}};
    bool grounded=false, facingLeft=false;
public:
    Starter() {
        for(int x=0;x<40;x++) {
            map.cells[19*40+x]=0;
            if(x>=7 && x<=13) map.cells[15*40+x]=0;
            if(x>=18 && x<=25) map.cells[11*40+x]=0;
            if(x>=29 && x<=36) map.cells[7*40+x]=0;
        }
        for(int i=0;i<8;++i) tiles.pixels[i]=rgb(0x79eddf);
        for(int i=0;i<2;++i) {
            for(int y=0;y<7;++y) for(int x=0;x<8;++x) {
                bool eye=y==2 && (x==3 || x==6);
                hero.pixels[y*16+8*i+x]=rgb(eye?0x101421:0xffaf65);
            }
            hero.pixels[7*16+8*i+1+i]=hero.pixels[7*16+8*i+6-i]=rgb(0xd06c4e);
        }
    }
    void update(Context& c,float dt) override {
        const auto& in=c.input;
        if(in.pressed(Key::Escape)) c.quit=true;
        int direction=int(in.down(Key::D)||in.down(Key::Right))-int(in.down(Key::A)||in.down(Key::Left));
        if(direction) facingLeft=direction<0;
        body.velocity.x=direction*90.f;
        if(grounded && in.pressed(Key::Space)) body.velocity.y=-200;
        body.velocity.y+=400*dt;
        grounded=moveAndSlide(body,map,dt).below;
        body.position.x=std::clamp(body.position.x,0.f,312.f);
    }
    void draw(Frame& f,const Context& c) override {
        f.canvas.gradient(0,180,rgb(0x0e1134),rgb(0x794b89));
        map.draw(f.canvas,tiles);
        auto p=Camera{}.screen(body.position);
        auto src=walk.source(body.velocity.x?float(c.time):0);
        f.canvas.blit(hero,src,{p.x,p.y,8,8},facingLeft);
        f.light({body.position.x+4,body.position.y+4,28,rgb(0xff9645),.9f});
        f.fx.bloom=.28f;
    }
};
int main(int argc,char** argv) try {
    Starter game;
    Config config;
    config.title="Pixelux Starter";
    config.resolution={320,180};
    config.window={1280,720};
    if(argc==2 && std::string_view(argv[1])=="--help") {
        std::cout<<"PixeluxStarter [--capture file.png]\n";
        return 0;
    }
    if((argc==2 && !std::string_view(argv[1]).starts_with("--")) ||
       (argc==3 && std::string_view(argv[1])=="--capture")) {
        config.hidden=true;
        config.limitFrames=90;
        config.capture=argv[argc-1];
    } else if(argc!=1) {
        std::cerr<<"Usage: PixeluxStarter [--capture file.png]\n";
        return 2;
    }
    return run(game,config);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n'; return 1;
}
