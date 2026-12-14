#include "check.hpp"
#include <pixelux/pixelux.hpp>
using namespace px;
namespace {
struct Test final:Game {
    int frame=0;
    std::shared_ptr<const Sprite> tile=std::make_shared<Sprite>(Sprite{3,1,{rgb(0),rgb(0),rgb(0)}});
    std::shared_ptr<const Sprite> white=std::make_shared<Sprite>(Sprite{1,1,{rgb(0xffffff)}});
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        f.canvas.clear(rgb(0));
        auto mat=std::make_shared<Material2D>();
        if(frame==0) {
            mat->emission=std::make_shared<Sprite>(Sprite{3,1,{rgb(0xff0000),rgb(0x00ff00),rgb(0x0000ff)}});
            mat->mask=std::make_shared<Sprite>(Sprite{3,1,{rgb(0xffffff),0,rgb(0xffffff,128)}});
            Surface base;base.radiance=1;base.emission=rgb(0xff0000);
            f.surface().fill({4,3,3,1},base);
            auto id=f.sprites.texture(tile,mat);
            CHECK(id==f.sprites.texture(tile,mat) && id!=f.sprites.texture(tile));
            f.sprites.draw(id,Transform{{4,3}}.matrix());
            f.sprites.draw(id,Transform{{12,9}}.matrix(),{2,0,1,1},rgb(0xffffff,128));
            f.sprites.draw(tile,Transform{{20,2}}.matrix());
        } else if(frame==1 || frame==2) {
            auto n=std::make_shared<Sprite>(Sprite{1,1,{rgb(0xff8080)}});
            mat->normals=n;
            auto id=f.sprites.texture(white,mat);
            f.sprites.draw(id,{{1,0},{0,1},{4,3}});
            f.sprites.draw(id,{{-1,0},{0,1},{7,3}});
            f.sprites.draw(id,{{0,1},{-1,0},{9,3}});
            f.sprites.draw(id,{{5,0},{0,5},{10,3}});
            f.fx.lighting.ambient={};
            f.fx.lighting.diffuse=1;
            Light l;l.kind=LightKind::Directional;l.elevation=0;
            l.direction=frame==1?Vec2{-1,0}:Vec2{0,-1};
            f.light(l);
        } else if(frame==3) {
            World world;
            mat->base.occlusion=1;
            auto e=world.create("wall",{{22,0},0,{1,53}});
            auto& s=world.add<SpriteRenderer>(e);
            s.image=white;s.material=mat;
            drawSprites(f.sprites,world);
            f.fx.lighting.sdfShadows=true;
            Light l{6,25,150,rgb(0xffffff),4};
            l.shadows=true;f.light(l);
        } else if(frame==4) {
            mat->base.emission=rgb(0xff0000);
            mat->base.radiance=2;
            f.sprites.draw(white,{{3,0},{0,50},{6,1}},{},rgb(0),Blend::Normal,mat);
            f.fx.lighting.cascades.strength=1;
            f.fx.lighting.cascades.indirectOnly=true;
        }
    }
    void check(Size size,std::span<const Color> data) {
        auto at=[&](int x,int y){return data[y*size.w+x];};
        if(frame==0) {
            CHECK((at(4,3)&255)>240 && (at(5,3)&255)>240);
            CHECK((at(5,3)>>8&255)==0);
            CHECK(std::abs(int(at(6,3)&255)-128)<4);
            CHECK(std::abs(int(at(6,3)>>16&255)-128)<4);
            CHECK(std::abs(int(at(12,9)>>16&255)-64)<6);
            CHECK(at(20,2)==rgb(0));
        } else if(frame==1 || frame==2) {
            CHECK((at(4,3)&255)==(frame==1?255:0));
            CHECK(at(6,3)==rgb(0));
            CHECK((at(8,3)&255)==(frame==2?255:0));
            CHECK(at(12,5)==at(4,3));
        } else if(frame==3) {
            CHECK((at(15,25)&255)>220 && at(40,25)==rgb(0));
        } else if(frame==4) {
            CHECK((at(22,25)&255)>60 && (at(22,25)>>8&255)==0);
        } else CHECK(std::all_of(data.begin(),data.end(),[](Color c){return c==rgb(0);}));
        ++frame;
    }
};
}
int main() {return test::run([]{
    Test t;
    Config c;c.hidden=true;c.limitFrames=6;c.resolution={71,53};c.window={280,210};
    c.readback=[&](Size s,auto data){t.check(s,data);};
    run(t,c);
    CHECK(t.frame==6);
});}
