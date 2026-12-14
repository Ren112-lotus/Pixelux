#include "check.hpp"
#include <pixelux/ui.hpp>
using namespace px;
namespace {
Input pointer(int x,int y,bool down=false,bool click=false) {
    Input in;
    in.inside=true;in.mouseDown=down;in.clicked=click;
    in.cursor={(x+.25f)/300,(y+.25f)/200};
    return in;
}
Input key(Key k,bool ctrl=false,bool shift=false) {
    Input in;
    in.edge[int(k)]=true;
    in.held[int(Key::Control)]=ctrl;in.held[int(Key::Shift)]=shift;
    return in;
}
Input pad(PadButton b) {
    Input in;
    in.pads[0].edge[size_t(b)]=true;
    return in;
}
void navigation(Font font) {
    Canvas c({300,200});
    UI ui(font);
    auto draw=[&](Input input,bool links=false) {
        int action=0;
        ui.begin(c,input);
        Grid grid({0,0,300,150},3,2,{2,2});
        for(int i=1;i<=6;++i) {
            ui.enabled=i!=5;
            if(ui.button(i,grid.cell(i-1),"item")) action=i;
            if(links && i==3) ui.neighbors(i,{.right=1});
        }
        ui.enabled=true;
        ui.end();
        return action;
    };
    draw({});
    draw(key(Key::Tab));
    CHECK(ui.focused()==1);
    draw(pad(PadButton::Right));
    CHECK(ui.focused()==2);
    draw(key(Key::Right),true);
    CHECK(ui.focused()==3);
    draw(key(Key::Right));
    CHECK(ui.focused()==1);
    draw(key(Key::Down));
    CHECK(ui.focused()==4);
    draw(key(Key::Right));
    CHECK(ui.focused()==6 && draw(pad(PadButton::A))==6);
    draw(key(Key::Tab,true,true));
    CHECK(ui.focused()==4);
    CHECK(!draw(pointer(120,90,true,true)) && !draw(pointer(120,90)));
    CHECK(!ui.focused());
    Input stick;stick.pads[0].axes[0]=1;
    draw(stick);CHECK(ui.focused()==1);
    draw(stick);CHECK(ui.focused()==1);
    for(int n=0;n<22;++n) draw(stick);
    CHECK(ui.focused()==2);
    ui.focus(0);
    draw({});
    CHECK(!ui.gameInput(pointer(10,12,true,true)).clicked);
    CHECK(ui.gameInput(pointer(10,180,true,true)).clicked);
    ui.begin(c,{});
    ui.button(20,{1,2,5,5},"");
    REJECTS(ui.button(20,{20,2,5,5},""));
    REJECTS(ui.interact(0,{1,2,5,5}));
    ui.end();
}
void dialogs(Font font) {
    Canvas c({300,200});
    UI ui(font);
    bool base=false,modal=false,menu=false;
    auto draw=[&](Input input) {
        ui.begin(c,input);
        base=ui.button(1,{0,0,250,130},"background");
        modal=menu=false;
        if(ui.beginPopup(10,{30,20,160,100})) {
            modal=ui.button(2,{40,40,110,50},"ok");
            ui.endPopup();
        }
        if(ui.beginPopup(11,{50,40,80,80})) {
            menu=ui.button(3,{50,40,80,80},"menu");
            ui.endPopup();
        }
        ui.end();
    };
    draw({});ui.focus(1);
    ui.openPopup(10,Popup::Modal);
    draw({});
    CHECK(ui.focused()==2 && ui.capturesKeyboard() && ui.capturesMouse());
    draw(pointer(45,45,false,true));
    CHECK(!base && modal);
    CHECK(!ui.gameInput(key(Key::A)).pressed(Key::A));
    ui.openPopup(11);
    draw({});CHECK(ui.focused()==3);
    draw(key(Key::Enter));CHECK(menu && !modal && !base);
    draw(pointer(10,10,false,true));
    CHECK(ui.topPopup()==10 && ui.focused()==2 && !base && !modal);
    draw(pointer(8,8,false,true));
    CHECK(ui.isOpen(10) && !base);
    draw({});draw(pad(PadButton::B));
    CHECK(!ui.topPopup() && ui.focused()==1 && !base);
    draw(key(Key::Enter));CHECK(base);
    ui.begin(c,pointer(5,5,false,true));
    ui.blockInput();
    CHECK(!ui.button(1,{0,0,100,100},"blocked"));
    ui.end();
    ui.openPopup(20,Popup::Modal);
    ui.focus(21);
    std::string name="Alice";
    ui.begin(c,key(Key::Enter));
    CHECK(ui.beginPopup(20,{10,10,220,140}));
    ui.field(21,{20,20,160,30},name);
    CHECK(!ui.button(22,{20,60,160,40},"Apply"));
    ui.endPopup();
    ui.end();
    ui.closePopup();
    ui.begin(c,{});
    ui.captureMouse({50,40,190,120});
    ui.end();
    CHECK(!ui.gameInput(pointer(60,60,true,true)).clicked);
    CHECK(ui.gameInput(pointer(10,180,true,true)).clicked);
}
void dragging(Font font) {
    Canvas c({300,200});
    UI ui(font);
    auto icon=std::make_shared<Sprite>(Sprite{4,4,std::vector<Color>(16,rgb(0xffff00))});
    bool clicked=false;
    auto draw=[&](Input input) {
        c.clear();ui.begin(c,input);
        Rect dest{180,0,110,110};
        // Target rendered before the source, including the release frame.
        CHECK(!ui.dropTarget(dest,4));
        auto drop=ui.dropTarget(dest,5);
        CHECK(!ui.dropTarget(dest,5));
        clicked=ui.imageButton(1,{0,0,100,100},*icon);
        ui.dragSource(1,{5,22,icon,{24,24}});
        ui.tooltip(1,"test",.1f);
        ui.end();
        return drop;
    };
    draw(pointer(40,40,true,true));
    draw(pointer(41,42,true));CHECK(!ui.dragging());
    draw(pointer(41,42));CHECK(clicked);
    draw(pointer(40,40,true,true));
    draw(pointer(240,40,true));
    CHECK(ui.dragging() && ui.dragId()==1 && c.get(240,40));
    auto d=draw(pointer(240,40));
    CHECK(d && d->source==1 && d->data.value==22 && !clicked && !ui.dragging());
    CHECK(!draw(pointer(240,40)));
    draw(pointer(40,40,true,true));
    draw(pointer(220,40,true));
    CHECK(!draw(key(Key::Escape)) && !ui.dragging());
    draw(pointer(40,40,true,true));
    Input lost=pointer(240,40);lost.cancelled=true;
    CHECK(!draw(lost));
    for(int i=0;i<10;++i) draw(pointer(97,97));
    CHECK(c.get(109,113)==ui.theme.accent);
}
void keyboardDrag(Font font) {
    UI ui(font);Canvas c({300,200});
    auto draw=[&](const Input& in) {
        ui.begin(c,in);
        CHECK(!ui.button(1,{4,4,50,50},"a"));
        if(in.pressed(Key::X)) CHECK(ui.carry(1,{2,64}));
        CHECK(!ui.button(2,{65,4,50,50},"b"));
        CHECK(!ui.dropTarget({65,4,50,50},3,2));
        auto result=ui.dropTarget({65,4,50,50},2,2);
        ui.end();return result;
    };
    ui.focus(1);draw(key(Key::X));CHECK(ui.dragging());
    draw(pad(PadButton::Right));CHECK(ui.focused()==2);
    auto r=draw(pad(PadButton::A));
    CHECK(r && r->source==1 && r->data.value==64 && !ui.dragging());
    ui.focus(1);draw(key(Key::X));draw(pad(PadButton::B));
    CHECK(!ui.dragging() && ui.focused()==1);
}
void scrolling(Font font) {
    Canvas c({300,200});
    UI ui(font);
    float offset=0;
    auto draw=[&](Input v) {
        ui.begin(c,v);
        auto r=ui.scroll(77,{0,0,200,80},offset,200);
        for(int i=0;i<5;++i) {
            ui.button(1+i,{0,r.y+40*i,r.w,40},"scroll");
        }
        ui.popClip();ui.end();
    };
    draw({});draw(key(Key::Tab));draw(key(Key::Down));draw(key(Key::Down));
    CHECK(ui.focused()==3 && offset==40);
    draw(pointer(195,4,true,true));CHECK(offset==0);
    draw(pointer(195,79,true));CHECK(offset==120);
    draw(pointer(195,79));
    CHECK(ui.capturesMouse());
    c.clear();ui.begin(c,{});
    ui.pushClip({10,10,10,10});ui.pushOpacity(.5f);
    ui.panel({0,0,40,40},rgb(0xffffff));ui.popOpacity();ui.popClip();
    ui.end();
    CHECK(!c.get(9,10) && (c.get(19,19)>>24)==128);
    ui.begin(c,{});ui.pushClip({2,3,4,5});REJECTS(ui.end());
    ui.begin(c,{});ui.end();
}
void editing(Font font) {
    UI ui(font);Canvas c({300,200});
    auto services=std::make_shared<TextServices>();
    std::string data="abc",clip;
    Vec2 ime{};
    services->readClipboard=[&]{return clip;};
    services->writeClipboard=[&](std::string_view s){clip=s;};
    services->placeIme=[&](Vec2 p){ime=p;};
    ui.focus(12);
    auto draw=[&](Input in,size_t max=50) {
        in.textServices=services;
        ui.begin(c,in);
        bool result=ui.field(12,{5,10,200,30},data,max);
        ui.end();
        return result;
    };
    draw(key(Key::Left));
    CHECK(ui.selection().first==2 && ime.x>0 && ime.y>.06f);
    Input unicode;unicode.typed=U"旅";
    CHECK(draw(unicode)&&data=="ab旅c");
    draw(key(Key::Left,false,true));
    CHECK(ui.selection()==std::pair<size_t,size_t>{2,3});
    CHECK(!draw(key(Key::C,true)) && clip=="旅");
    CHECK(draw(key(Key::X,true)) && data=="abc");
    draw(key(Key::Home));
    CHECK(draw(key(Key::V,true)) && data=="旅abc");
    CHECK(draw(key(Key::Z,true)) && data=="abc");
    CHECK(draw(key(Key::Y,true)) && data=="旅abc");
    draw(key(Key::End));draw(key(Key::Left));
    CHECK(draw(key(Key::Delete)) && data=="旅ab");
    draw(key(Key::A,true));
    clip="ほ\nしの森";
    CHECK(draw(key(Key::V,true),3)&&data=="ほしの");
    Input composition;composition.preedit=U"森";
    CHECK(!draw(composition)&&data=="ほしの" && ui.editing());
    composition.edge[int(Key::Escape)]=true;
    CHECK(!draw(composition)&&ui.editing());
    composition.edge.fill(false);
    composition.preedit.clear();composition.typed=U"森";
    CHECK(draw(composition)&&data=="ほしの森");
    CHECK(!ui.gameInput(composition).typed.size());
    draw(key(Key::A,true));
    unicode.typed=U"か\u3099🌲";
    draw(unicode);CHECK(data=="か\u3099🌲");
    draw(key(Key::Backspace));CHECK(data=="か\u3099");
    draw(key(Key::Backspace));CHECK(data.empty());
    data="abcd";draw(pointer(11,20,true,true));draw(pointer(192,20,true));
    CHECK(ui.selection()==std::pair<size_t,size_t>{0,4});
    draw(pointer(192,20));draw(key(Key::Enter));
    CHECK(!ui.editing() && ui.capturesKeyboard());
    draw({});CHECK(!ui.capturesKeyboard());
}
void skin(Font font) {
    Canvas c({300,200});
    UI ui(font);
    auto skin=[](int i){return NineSlice{std::make_shared<Sprite>(Sprite{1,1,{rgb(i)}})};};
    ui.theme.button={skin(1),skin(2),skin(3),skin(4),skin(5),skin(6)};
    auto draw=[&](Input in) {
        ui.begin(c,in,{},.1f);ui.button(1,{50,50,100,100},"");
        auto state=ui.state(1);
        ui.end();return state;
    };
    draw({});CHECK(c.get(90,90)==rgb(1));
    draw(pointer(90,90));CHECK(c.get(90,90)==rgb(2));
    draw(pointer(90,90,true,true));CHECK(c.get(90,90)==rgb(3));
    draw({});CHECK(c.get(90,90)==rgb(4));
    ui.enabled=false;draw({});CHECK(c.get(90,90)==rgb(6));
    ui.enabled=true;ui.theme.response=.2f;ui.theme.glow=4;
    CHECK(test::near(draw(pointer(90,90)).highlight,.5f));
    CHECK(c.get(49,65)!=0);
}
}
int main(){return test::run([]{
    auto font=Font::system();
    navigation(font);dialogs(font);dragging(font);keyboardDrag(font);scrolling(font);editing(font);skin(font);
});}
