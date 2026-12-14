#include "check.hpp"
#include "../examples/ui_sample.hpp"
using namespace px;
namespace {
Input mouse(int x,int y,bool press=false,bool held=false) {
    Input i;
    i.cursor={(x+.5f)/960,(y+.5f)/540};
    i.inside=true;i.clicked=press;i.mouseDown=held;
    return i;
}
Input key(Key k) {Input in;in.edge[int(k)]=true;return in;}
void play() {
    satchel::Satchel game;
    game.entrance.progress=1;
    game.forcedWidth=960;
    Frame f;
    Context c{};
    c.resolution={480,270};
    auto draw=[&](Input in=Input{},int ticks=2) {
        c.input=c.frameInput=in;
        for(int i=0;i<ticks;++i) {
            game.update(c,1.f/120);
            c.input={};
            c.time+=1./120;
        }
        f.begin(c.resolution,float(c.time));
        game.draw(f,c);
        CHECK(f.overlayImage() && f.overlayImage()->size()==Size{game.forcedWidth,game.forcedWidth*9/16});
    };
    draw();
    draw(mouse(128,212,true,true));draw(mouse(300,390,false,true));
    CHECK(game.ui.dragging());
    draw(mouse(300,390));
    CHECK(game.bag[0]==-1 && game.bag[12]==0 && game.selected==0);
    draw(key(Key::X));CHECK(game.ui.dragging());
    draw(key(Key::Right));CHECK(game.ui.focused()==113);
    draw(key(Key::Enter));CHECK(game.bag[13]==0 && game.bag[12]==-1);
    draw(mouse(450,145,true));
    CHECK(game.ui.isOpen(satchel::sortMenu));
    draw(mouse(440,232,true));
    CHECK(!game.ui.topPopup() && game.bag[0]==satchel::Leaf);
    draw(mouse(120,210,true));
    CHECK(game.selected==satchel::Leaf);
    draw(mouse(680,403,true));
    CHECK(game.ui.topPopup()==satchel::confirmBox);
    draw(mouse(215,213,true));CHECK(game.selected==satchel::Leaf);
    draw(mouse(550,334,true));
    CHECK(game.quick==satchel::Leaf && !game.ui.topPopup());
    draw(mouse(680,403,true));draw(key(Key::Escape));
    CHECK(game.open && !game.ui.topPopup() && game.quick==satchel::Leaf);
    draw(key(Key::F2));CHECK(game.settings&&game.page.active());
    draw({},32);CHECK(!game.page.active());
    draw(mouse(130,180,true));
    CHECK(game.ui.editing());
    auto all=key(Key::A);all.held[int(Key::Control)]=true;
    draw(all);
    Input typed=key(Key::M);typed.typed=U"そらm";
    draw(typed);CHECK(game.open && game.name=="そらm");
    draw(key(Key::Enter));CHECK(!game.ui.editing());
    draw(mouse(210,246,true));CHECK(game.dim>0 && game.dim<.3f);
    draw(key(Key::Num1));CHECK(game.forcedWidth==800);
    for(int i=0;i<8 && game.ui.focused()!=89;++i) draw(key(Key::Tab));
    CHECK(game.offset>0 && game.ui.focused()==89);
    draw(key(Key::Enter));CHECK(game.name=="星の旅人");
    draw(key(Key::Escape));draw({},32);CHECK(!game.settings && !game.page.active());
    draw(key(Key::Num3));CHECK(game.forcedWidth==1120);
    draw(key(Key::M));draw({},32);
    CHECK(!game.open && !game.entrance.visible());
    draw(key(Key::M));draw({},32);CHECK(game.entrance.progress==1);
}
}
int main(){return test::run(play);}
