#include "gallery/controls.hpp"
#include <iostream>
#include <set>
#include <stdexcept>

using namespace gallery;
using namespace px;

namespace {
void expect(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}
Input keys(std::initializer_list<Key> pressed) {
    Input in;
    for(Key k:pressed) in.edge[int(k)]=true;
    return in;
}
Input pointer(int x,int y,bool down=true) {
    Input in;
    in.inside=true;
    in.cursor={(x+.5f)/dashboard.w,(y+.5f)/dashboard.h};
    in.clicked=in.mouseDown=down;
    return in;
}
Input click(Rect rect) { return pointer(rect.x+rect.w/2,rect.y+rect.h/2); }
void navigation() {
    Controls s({});
    auto apply=[&](Input in) { return s.update(in,1.f/120); };
    auto key=[&](Key k) { return apply(keys({k})); };
    key(Key::Home);
    for(auto& entry:catalog) {
        expect(s.options.feature==entry.id,"keyboard navigation order");
        int index=s.selected()-s.first;
        expect(index>=0 && index<ui::rowCount,"selection outside list");
        apply(click(ui::row(index)));
        expect(s.options.feature==entry.id,"pointer and keyboard disagree");
        key(Key::Right);
    }
    expect(int(s.options.feature)==1,"wrap last to first");
    key(Key::Left);
    expect(int(s.options.feature)==154,"wrap first to last");
    apply(click(ui::starsOnly));
    expect(s.options.starred && s.list.size()==19,"starred list");
    std::set<Id> seen;
    for(int i=0;i<stars;++i) {
        expect(item(s.options.feature).star,"unstarred item in starred list");
        seen.insert(s.options.feature);
        key(Key::Down);
    }
    expect(seen.size()==stars,"starred list has duplicates");
    key(Key::F);
    expect(!s.options.starred && s.list.size()==154,"reset filter");
    for(int n=0;n<groupCount;++n) {
        apply(click(ui::groupMenu));
        expect(s.menu,"open group chooser");
        apply(click(ui::row(n)));
        expect(item(s.options.feature).group==n && !s.menu,"jump to group");
        key(Key::PageDown);
        expect(item(s.options.feature).group==(n+1)%groupCount,"next group");
        key(Key::PageUp);
        expect(item(s.options.feature).group==n,"previous group");
    }
    key(Key::F);
    key(Key::Num1);key(Key::Num5);key(Key::Num4);key(Key::Enter);
    expect(int(s.options.feature)==154 && !s.options.starred && !s.jumping,"number clears incompatible filter");
    key(Key::Num1);key(Key::Num5);key(Key::Num5);key(Key::Enter);
    expect(s.jumping && int(s.options.feature)==154,"reject invalid number");
    key(Key::Backspace);key(Key::Num1);key(Key::Enter);
    expect(int(s.options.feature)==151,"correct a digit");
    apply(click(ui::jumpBox));
    expect(s.jumping && !key(Key::Escape) && !s.jumping,"cancel jump");
    key(Key::Home);
    auto wheel=pointer(150,355,false);
    wheel.scroll=-1;
    apply(wheel);
    expect(s.first==3 && int(s.options.feature)==1,"scroll without changing selection");
    apply(click(ui::row(0)));
    expect(int(s.options.feature)==4,"select after scroll");
    wheel=pointer(640,260,false);wheel.scroll=1;
    apply(wheel);
    expect(int(s.options.feature)==3,"wheel over scene");
    expect(key(Key::Escape),"leave browser");
}
void compare() {
    Controls s({});
    auto apply=[&](Input in,float dt=1.f/120) {s.update(in,dt);};
    expect(s.on(),"effect initially active");
    apply(click(ui::toggle));
    expect(!s.on(),"switch off");
    apply(keys({Key::Space}));
    Input held;
    held.held[int(Key::B)]=true;
    apply(held);
    expect(!s.on() && s.options.enabled,"hold original");
    apply({});
    expect(s.on(),"release original");
    apply(click(ui::compareMode));
    expect(s.options.split,"split button");
    apply(pointer(preview.x+240,preview.y+80));
    expect(s.options.divider==.25f,"set split");
    auto drag=pointer(preview.x+720,preview.y+120);
    drag.clicked=false;
    apply(drag);
    expect(s.options.divider==.75f,"drag split");
    drag.mouseDown=false;
    apply(drag);
    apply(click(ui::expand));
    expect(!s.options.panel,"hide controls");
    apply(pointer(360,240));
    expect(std::abs(s.options.divider-.25f)<.002f,"split in clean mode");
    apply(keys({Key::Tab}));
    apply(keys({Key::C}));
    expect(s.options.panel && !s.options.split,"leave split");
    apply(click(preview));
    expect(!s.on(),"scene click toggles");
    apply(click(ui::pause));
    float time=s.options.time;
    apply({},1.f);
    expect(s.options.time==time,"pause");
    apply(click(ui::autoAdvance));
    Id id=s.options.feature;
    apply({},4.1f);
    expect(s.options.tour && !s.options.paused && id!=s.options.feature,"auto advance");
    id=s.options.feature;
    apply(keys({Key::P}));
    apply({},5.f);
    expect(s.options.feature==id,"pause tour");
    apply(keys({Key::T}));
    expect(!s.options.tour,"stop tour");
}

struct Counter :Game {
    int updates=0;
    void update(Context&,float) override { ++updates; }
    void draw(Frame& frame,const Context&) override {frame.canvas.clear(rgb(0xf2ac27));}
};
void embedded() {
    auto original=std::make_unique<Counter>();
    auto* counter=original.get();
    auto wrapper=withGallery(std::move(original));
    Context c{};
    c.resolution={320,180};
    c.integerScale=true;c.pixelPerfect=false;
    Frame frame;
    auto step=[&](Input input) {
        c.input=input;
        wrapper->update(c,1.f/120);
        frame.begin(c.resolution,0);
        wrapper->draw(frame,c);
        frame.flushLayers();
    };
    step({});
    expect(counter->updates==1 && frame.canvas.size()==Size{320,180},"original");
    step(keys({Key::F3}));
    expect(frame.fx.resetHistory && frame.outputSize()==dashboard && c.pixelPerfect,"open embedded gallery");
    step(keys({Key::Num3}));
    step(keys({Key::Enter}));
    expect(frame.canvas.size()==integerStage && c.resolution==integerStage,"integer scaling resolution");
    step(keys({Key::C}));
    expect(frame.viewImage() && frame.viewImage()->outputSize()==solo,"subview");
    step(keys({Key::PageDown}));
    expect(frame.canvas.size()==stage && c.resolution==stage,"restore stage");
    step(keys({Key::Escape}));
    expect(!c.quit && c.integerScale && !c.pixelPerfect && c.resolution==Size{320,180},"restore context");
    expect(counter->updates==1 && frame.canvas.get(3,3)==rgb(0xf2ac27) && !frame.overlayImage()
        && !frame.viewImage() && frame.fx.resetHistory,"preserve simulation");
    step({});
    expect(counter->updates==2 && !frame.fx.resetHistory,"resume simulation");
    step(keys({Key::F3}));step(keys({Key::F3}));
    expect(frame.canvas.size()==Size{320,180} && !c.quit,"F3 return");
}
}
int main() try {
    navigation();compare();embedded();
    std::cout<<"Gallery keyboard, mouse, tour, comparison and embedded-mode tests passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
