#include "check.hpp"
#include <pixelux/ui.hpp>
using namespace px;
namespace {
void exercise(const std::filesystem::path& output) {
    std::string title="神社と風鈴";
    CHECK(encodeUtf8(decodeUtf8(title))==title);
    CHECK(decodeUtf8("\xff")==U"\ufffd");
    auto font=Font::system();
    CHECK(font.supports('A'));
    Canvas frame({380,252});
    auto partial=font.draw(frame,{4,8},title,{.size=24,.reveal=0});
    CHECK(partial.characters==5 && partial.width>0);
    CHECK(std::all_of(frame.data().begin(),frame.data().end(),[](auto c){return c==0;}));
    auto wrapped=font.measure("WIDE TEXT",{.size=18,.wrap=30});
    CHECK(wrapped.height>18);
    UI ui(font);
    Input in;
    in.inside=true;
    in.cursor={.2f,.34f};
    bool checked=false,clicked=false;
    float value=.3f,offset=0;
    std::string text;
    auto draw=[&] {
        frame.clear(rgb(0x0c1321));
        ui.begin(frame,in);
        font.ruby(frame,{24,10},title,"じんじゃとふうりん",{.size=26,.outline=1});
        Layout list({20,66,340,175},Layout::Axis::Column,5);
        clicked=ui.button(1,list.next(30),"Continue");
        ui.checkbox(2,list.next(30),"Music",checked);
        ui.slider(3,list.next(24),value,0,1,.1f);
        ui.field(4,list.next(32),text);
        auto area=ui.scroll(list.next(30),offset,120);
        ui.panel(area,rgb(0x123442));
        ui.label({area.x,area.y+90,area.w,30},"Pixelux  /  6.0",Align::Center);
        ui.popClip();
        ui.end();
    };
    in.clicked=in.mouseDown=true;
    draw();
    CHECK(!clicked && ui.focused()==1);
    in.clicked=in.mouseDown=false;
    draw();
    CHECK(clicked);
    in.edge[int(Key::Tab)]=true;
    in.edge[int(Key::Space)]=true;
    draw();
    CHECK(!clicked && checked && ui.focused()==2);
    in.edge.fill(false);
    in.cursor={.5f,.58f};
    in.clicked=in.mouseDown=true;
    draw();
    CHECK(test::near(value,.5f));
    in.cursor={1.2f,.58f};in.clicked=false;in.inside=false;
    draw();
    CHECK(value==1);
    in={};
    in.typed=U"星明かり";
    ui.focus(4);
    draw();
    CHECK(text=="星明かり" && ui.editing() && value==1);
    in.typed.clear();
    in.edge[int(Key::Backspace)]=true;
    draw();
    CHECK(text=="星明か");
    in={};
    in.cursor={.4f,.88f};
    in.inside=true;
    in.scroll=-6;
    draw();
    CHECK(offset==90 && frame.get(22,245)==rgb(0x0c1321));
    if(!output.empty()) frame.snapshot().save(output);
}
}
int main(int argc,char** argv){return test::run([&]{exercise(argc==2?argv[1]:"");});}
