#include "check.hpp"
#include <pixelux/pixelux.hpp>
#include <pixelux/animation.hpp>
#include <pixelux/tiles.hpp>
using namespace px;

namespace {
struct BatchTest : Game {
    std::shared_ptr<Sprite> image=std::make_shared<Sprite>(Sprite{2,2,{
        rgb(0xff0000),rgb(0x00ff00),rgb(0x0000ff),rgb(0xff00ff)}});
    std::shared_ptr<Sprite> white=std::make_shared<Sprite>(Sprite{1,1,{rgb(0xffffff)}});
    Canvas reference;
    int frame=0;
    uint64_t upload=0;
    int submitted=0,drawn=0;
    void update(Context&,float) override {}
    void draw(Frame& f,const Context&) override {
        reference.resize(f.canvas.size());
        reference.clear(rgb(0));
        submitted=drawn=0;
        auto& batch=f.sprites;
        if(frame<=1) {
            auto id=batch.texture(image);
            for(int i=0;i<128;++i) {
                Affine m=Transform{{float((i*71)%145-9)+.2f,float((i*23)%105-5)+.3f},
                    .83f*i,{2.25f,3.75f}}.matrix();
                batch.draw(id,m);
                drawAffine(reference,*image,{0,0,2,2},m);
            }
            submitted=128;
            drawn=-1;
        } else if(frame==2) {
            for(int i=0;i<1031;++i)
                batch.draw(white,Transform{{7,9}}.matrix(),{},rgb(0x553322));
            batch.draw(white,Transform{{7,9}}.matrix(),{},rgb(0xff0000));
            batch.draw(white,Transform{{7,9}}.matrix(),{},rgb(0x0000ff,128));
            reference.pixel(7,9,rgb(0xff0000));
            reference.pixel(7,9,rgb(0x0000ff,128));
            submitted=drawn=1033;
        } else if(frame==3 || frame==4) {
            auto id=batch.texture(white);
            for(int i=0;i<100000;++i) {
                bool visible=frame==3 && i%100==0;
                int x=visible?(i/100)%125:-(i+1),y=(i/100)/125;
                batch.draw(id,Transform{{float(x),float(y)}}.matrix());
                if(visible) reference.pixel(x,y,rgb(0xffffff));
            }
            submitted=100000;drawn=frame==3?1000:0;
        } else if(frame==5) {
            World w;
            auto child=w.create("child",{{5,3}},w.create("parent",{{10,8}}));
            w.add<SpriteRenderer>(child,SpriteRenderer{white,{}, {},rgb(0x16d497),2});
            w.add<SpriteRenderer>(w.create("behind",{{15,11}}),SpriteRenderer{image});
            drawSprites(batch,w);
            reference.sprite(*image,15,11);
            reference.pixel(15,11,rgb(0x16d497));
            submitted=drawn=2;
        } else if(frame==6) {
            batch.draw(image,Transform{{22,19}}.matrix());
            f.reflect({41,rgb(0),0,0});
            batch.draw(white,Transform{{6,56}}.matrix());
            submitted=drawn=2;
        } else if(frame==7) {
            TileWorld map;
            TileLayer ground;
            ground.cell={8,8};
            TileAtlas atlas;
            atlas.sprite=image;atlas.cell={2,2};
            map.atlases.push_back(atlas);
            for(int i=0;i<8;++i) ground.tiles.set(i,2,{0,0,unsigned(i)});
            map.layers.push_back(std::move(ground));
            map.draw(reference);
            map.visit(f.canvas.size(),{},[&](auto& a,Rect r,Affine m,Color tint){batch.draw(a.sprite,m,r,tint);});
            submitted=drawn=8;
        } else if(frame==8) {
            batch.texture(white);
        } else if(frame==9) {
            batch.draw(white,Transform{{34,50}}.matrix());
            reference.pixel(34,50,rgb(0xffffff));
            submitted=drawn=1;
        }
    }
    void check(Size size,std::span<const Color> pixels) {
        if(frame==6) {
            CHECK(pixels[19*size.w+22]==rgb(0xff0000));
            CHECK(pixels[56*size.w+6]==rgb(0xffffff));
            CHECK(std::any_of(pixels.begin()+42*size.w,pixels.end(),[](Color c){return (c&255)>100 && c!=rgb(0xffffff);}));
            return;
        }
        int mismatch=0;
        for(size_t i=0;i<pixels.size();++i) {
            int diff=0;
            for(unsigned shift=0;shift<24;shift+=8)
                diff=std::max(diff,std::abs(int(pixels[i]>>shift&255)-int(reference.data()[i]>>shift&255)));
            mismatch+=diff>1;
        }
        if(mismatch) std::cerr<<"Frame "<<frame<<", differences "<<mismatch<<'\n';
        CHECK(mismatch<=(frame<2?2:0));
    }
    void stats(const FrameStats& s) {
        std::cout<<"frame "<<frame<<" visible "<<s.visible<<"/"<<s.submitted<<" tiles "<<s.activeTiles
                 <<" GPU "<<s.gpuMs<<" ms upload "<<s.uploadedBytes<<" bytes\n";
        CHECK(s.submitted==unsigned(submitted));
        if(s.gpuMs>=0) {
            const auto& t=s.gpu;
            CHECK(std::abs(s.gpuMs-(t.secondary+t.sprites+t.lighting+t.indirect+t.post+t.present))<.001);
        }
        CHECK(s.recordMs>=0.0);
        if(drawn>=0) CHECK(s.visible==unsigned(drawn));
        if(!frame) upload=s.uploadedBytes;
        if(frame==1) CHECK(s.uploadedBytes+16==upload);
        if(frame==4) CHECK(s.activeTiles==0);
        if(frame==2) CHECK(s.activeTiles==1);
        ++frame;
    }
};
}
int main(){return test::run([]{
    BatchTest test;
    auto n=normalMap(Sprite{3,1,{rgb(0x000000),rgb(0x808080),rgb(0xffffff)}});
    CHECK((n.pixels[1]&255)<128 && ((n.pixels[1]>>8)&255)==128);
    Config c;c.resolution={129,97};c.window={320,240};c.hidden=true;c.limitFrames=10;
    c.profile=[&](auto& stats){test.stats(stats);};
    c.readback=[&](Size size,auto pixels){test.check(size,pixels);};
    run(test,c);
    CHECK(test.frame==10);
});}
