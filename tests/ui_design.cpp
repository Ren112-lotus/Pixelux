#include "check.hpp"
#include <pixelux/ui.hpp>
using namespace px;
namespace {
bool same(Rect a,Rect b) {return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;}
void layouts() {
    CHECK(same(anchor({10,10,320,180},{50,20},{1,1},{1,1},{-8,-6}),{272,164,50,20}));
    CHECK(same(stretch({10,10,320,180},{.5f,0},{1,1},{2,4,6,8}),{172,14,152,168}));
    CHECK(inset({0,0,3,2},{5,10,3,1}).w==0);
    REJECTS(anchor({}, {},{1.1f,0}));
    REJECTS(stretch({},{1,.5f},{0,1}));
    auto p=Layout({5,6,300,30},Layout::Axis::Row,5).split({Track::fixed(50),{20,1,30},{20,2}});
    CHECK(p[0].w==50 && p[1].w==30 && p[2].w==210 && p[2].x==95);
    auto q=Layout({0,0,90,50},Layout::Axis::Column,0).split({Track::fixed(20),Track::fixed(80)});
    CHECK(q[0].h==10&&q[1].h==40);
    REJECTS(Layout({}).split({{1,2,0}}));
    for(int w=1;w<=1024;++w) {
        auto boxes=Layout({0,0,w,10},Layout::Axis::Row,3).split({{10,1},{10,2},{10,3}});
        CHECK(boxes[2].x+boxes[2].w==w);
        auto grid=Grid::responsive({0,0,w,80},12,36,{3,2});
        auto last=grid.cell(grid.columns()*grid.rows()-1);
        CHECK(last.x+last.w==w&&last.y+last.h==80);
        CHECK(grid.columns()==std::clamp((w+3)/39,1,12));
        CHECK(grid.cell(0,grid.columns(),grid.rows()).w==w);
    }
    REJECTS(Grid({},0,1));
    REJECTS(Grid({},2,2).cell(1,2));
    REJECTS(Grid({},2,2).cell(-1));
}
void art() {
    auto atlas=std::make_shared<Sprite>(Sprite{5,3,std::vector<Color>(15)});
    for(int i=0;i<15;++i) atlas->pixels[i]=rgb(i+1);
    NineSlice s{atlas,{1,1,1,1},{1,0,3,3}};
    Canvas c({22,14});
    s.draw(c,{2,1,18,12});
    CHECK(c.get(2,1)==rgb(2)&&c.get(19,1)==rgb(4)&&c.get(19,12)==rgb(14));
    CHECK(c.get(8,1)==rgb(3)&&c.get(9,9)==rgb(8)&&c.get(0,0)==0);
    s.scale=3;
    s.draw(c,{0,0,2,2});
    CHECK(c.get(0,0)==rgb(2)&&c.get(1,1)==rgb(14));
    c.clear();
    s={{atlas},{1,1,1,1},{},true};
    s.draw(c,{1,1,20,10},{3,3,12,6},.5f);
    CHECK(c.get(2,4)==0 && c.get(15,4)==0 && (c.get(4,4)>>24)==128);
    CHECK(c.get(4,4)==c.get(7,4) && c.get(4,4)!=c.get(5,4));
    s.border.left=4;
    REJECTS(s.draw(c,{1,1,20,10}));
    s.border={};s.source={2,2,9,9};
    REJECTS(s.draw(c,{1,1,20,10}));
}
void motion() {
    UIMotion motion{.duration=.5f,.offset={8,12},.scale=.5f,.curve=Ease::Linear};
    motion.advance(true,.25f);
    CHECK(motion.visible() && test::near(motion.opacity(),.5f));
    CHECK(same(motion.bounds({10,10,40,20}),{19,18,30,15}));
    motion.advance(false,.25f);
    CHECK(!motion.visible());
    motion.duration=0;
    motion.advance(true,0);
    CHECK(motion.opacity()==1);
    REJECTS(motion.advance(true,-1));
    Canvas old({2,1}),next({4,1});
    old.pixel(0,0,rgb(0xff0000));old.pixel(1,0,rgb(0x00ff00));
    ScreenTransition t;
    for(auto mode:{Transition::Fade,Transition::Wipe,Transition::Slide}) {
        next.clear(rgb(0x0000ff));
        t.start(old,mode,1);
        t.draw(next);
        CHECK(t.active() && next.get(0,0)==old.get(0,0)&&next.get(3,0)==old.get(1,0));
        next.clear(rgb(0x0000ff));
        t.advance(.5f);t.draw(next);
        if(mode==Transition::Fade) CHECK(next.get(0,0)==rgb(0x800080));
        if(mode==Transition::Wipe) CHECK(next.get(0,0)==rgb(0xff)&&next.get(2,0)==old.get(1,0));
        if(mode==Transition::Slide) CHECK(next.get(1,0)==old.get(1,0)&&next.get(2,0)==rgb(0xff));
        t.advance(.5f);
        CHECK(!t.active());
    }
}
void rich() {
    auto font=Font::system();
    auto icon=std::make_shared<Sprite>(Sprite{2,2,std::vector<Color>(4,rgb(0xffffff))});
    auto rich=RichText::parse("[color=#ff0000]A[icon=a][/color][br][wave]空[/wave][[",
                              [&](std::string_view name){CHECK(name=="a");return icon;});
    auto m=font.measureRich(rich,{.size=20});
    CHECK(m.characters==4 && m.height==40);
    CHECK(font.carets("星🌙",16).size()==3);
    Canvas c({128,60});
    size_t count=0;
    rich.animate=[&](size_t i,float t,GlyphPose& p){
        CHECK(t==3 && i==count++);p.offset.x=1;
    };
    auto d=font.drawRich(c,{0,0},rich,{.size=20,.reveal=2},3);
    CHECK(d.width==m.width && d.height==m.height && count==2);
    CHECK(c.get(m.width-3,10)==rgb(0xff0000) && !c.get(3,30));
    RichText line;
    line.icon(icon,{12,15}).icon(icon,{14,24}).icon(icon,{10,10});
    auto b=font.measureRich(line,{.size=10,.wrap=26});
    CHECK(b.width==26 && b.height==34 && b.characters==3);
    c.clear();
    font.drawRich(c,{0,0},line,{.size=10,.wrap=26},1,{3,4,5,7});
    CHECK(!c.get(2,7) && c.get(3,7) && !c.get(8,7));
    CHECK(font.measureRich(RichText::parse("ab[shake]cd[/shake]e")).width==font.measure("abcde").width);
    REJECTS(RichText::parse("[wave]test[/shake]"));
    REJECTS(RichText::parse("[icon=a]"));
    REJECTS(RichText::parse("[color=#abcdef]"));
    REJECTS(RichText::parse("[color=#fxyz00]test[/color]"));
    REJECTS(RichText::parse("[x]"));
    REJECTS(line.icon(nullptr));
}
}
int main() {return test::run([]{layouts();art();motion();rich();});}
