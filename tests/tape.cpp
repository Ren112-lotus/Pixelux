#include "check.hpp"
#include <pixelux/hash.hpp>
#include <pixelux/tape.hpp>
#include <fstream>
using namespace px;

namespace {
Input sample(unsigned tick) {
    Input in;
    in.held[size_t(Key::D)]=tick>=10 && tick<90;
    in.edge[size_t(Key::D)]=tick==10;
    in.edge[size_t(Key::Space)]=tick==40;
    in.repeat[size_t(Key::Backspace)]=tick==41;
    in.mouse={int(tick%7),int(tick/7)};
    in.cursor={tick/128.f,.1f*(tick%3)};
    in.inside=tick>=5;
    in.buttons[1]=tick>=60 && tick<64;
    in.clicks[1]=tick==60;
    in.mouseDown=in.buttons[0]=tick==70;
    in.clicked=in.clicks[0]=tick==70;
    in.scroll=tick==72?-1.5f:0.f;
    in.cancelled=tick==80;
    if(tick==81) in.typed=U"白凪";
    if(tick>=20) {
        auto& pad=in.pads[1];
        pad.connected=true;
        pad.held[size_t(PadButton::X)]=tick<30;
        pad.edge[size_t(PadButton::X)]=tick==20;
        pad.axes[size_t(PadAxis::LeftX)]=tick<50?-.3f:0.f;
        pad.axes[size_t(PadAxis::RightTrigger)]=.5f;
    }
    return in;
}
uint64_t digest(const Input& in) {
    StateHash h;
    for(bool b:in.held) h.add(b);
    for(bool b:in.edge) h.add(b);
    for(bool b:in.repeat) h.add(b);
    h.all(in.mouse.x,in.mouse.y,in.cursor.x,in.cursor.y,in.scroll,in.mouseDown,in.clicked,in.inside,in.cancelled);
    for(bool b:in.buttons) h.add(b);
    for(bool b:in.clicks) h.add(b);
    for(auto& pad:in.pads) {
        h.add(pad.connected);
        for(bool b:pad.held) h.add(b);
        for(bool b:pad.edge) h.add(b);
        for(float a:pad.axes) h.add(a);
    }
    for(auto c:in.typed) h.add(uint32_t(c));
    return h.value();
}
void write(const std::filesystem::path& file,const std::string& text) {
    std::ofstream out(file,std::ios::binary);
    out<<text;
}
}

int main(){return test::run([]{
    // FNV-1a reference values, and float bits rather than float equality.
    CHECK(StateHash().value()==0xcbf29ce484222325ull);
    CHECK(StateHash().add(uint8_t('a')).value()==0xaf63dc4c8601ec8cull);
    CHECK(StateHash().add(0.f).value()!=StateHash().add(-0.f).value());
    CHECK(StateHash().add(uint8_t('a')).hex()=="af63dc4c8601ec8c");

    test::Sandbox box("tape");
    InputTape tape({.app="tape test",.tickRate=120,.seed=7,.resolution={640,360},.args={"--mint","--unarmed"}});
    for(unsigned t=0;t<200;++t) tape.record(sample(t));
    CHECK(tape.size()==200 && tape.duration()==200./120);

    const auto file=box.path/"sample.tape";
    tape.save(file);
    const auto loaded=InputTape::load(file);
    CHECK(loaded==tape && loaded.info().args.size()==2 && loaded.info().engine==PIXELUX_VERSION);
    auto services=std::make_shared<const TextServices>();
    for(unsigned t=0;t<200;++t) {
        // Stale device state must not leak into the played tick.
        Input in=sample(199-t);
        in.textServices=services;
        in.preedit=U"x";
        CHECK(loaded.apply(t,in));
        CHECK(digest(in)==digest(sample(t)));
        CHECK(in.textServices==services && in.preedit==U"x");
    }
    Input after=sample(3);
    CHECK(!loaded.apply(200,after) && digest(after)==digest(sample(3)));

    // Saving a loaded tape reproduces the file byte for byte.
    const auto copy=box.path/"copy.tape";
    loaded.save(copy);
    auto bytes=[](const std::filesystem::path& p) {
        std::ifstream in(p,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    CHECK(bytes(file)==bytes(copy));

    // Identical ticks share one line.
    InputTape idle({.tickRate=60});
    for(int i=0;i<500;++i) idle.record({});
    idle.save(copy);
    const auto text=bytes(copy);
    CHECK(std::count(text.begin(),text.end(),'\n')==2 && text.find("\"n\":500")!=std::string::npos);

    // A file written by hand: run lengths, any index order, blank lines.
    const std::string head="{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n";
    write(copy,head+"{\"n\":3}\r\n\n{\"n\":2,\"held\":[68,32],\"edge\":[68]}\n{\"clicks\":[1],\"mouse\":[4,-2],\"inside\":true}\n");
    const auto hand=InputTape::load(copy);
    CHECK(hand.size()==6 && hand.info().app.empty());
    Input in;
    CHECK(hand.apply(3,in) && in.down(Key::D) && in.pressed(Key::D) && in.down(Key::Space) && !in.inside);
    CHECK(hand.apply(5,in) && !in.down(Key::D) && in.clicks[1] && in.mouse.x==4 && in.mouse.y==-2 && in.inside);

    for(const char* bad:{
        "{\"format\":\"other\",\"version\":1,\"tickRate\":120}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":3,\"tickRate\":120}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":2,\"tickRate\":120}\n{\"scene\":\"late\"}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":0}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120,\"ticks\":4}\n{\"n\":3}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"held\":[512]}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"held\":[68,68]}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"n\":0}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"hold\":[68]}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"pads\":[{\"slot\":4}]}\n",
        "{\"format\":\"pixelux-input-tape\",\"version\":1,\"tickRate\":120}\n{\"held\":[68]\n",
        ""}) {
        write(copy,bad);
        REJECTS(InputTape::load(copy));
    }
    REJECTS(InputTape::load(box.path/"missing.tape"));
    REJECTS(InputTape({.tickRate=0}));
    for(const char* row:{"{\"scroll\":1e100}", "{\"mouse\":[4294967295,0]}",
                         "{\"typed\":[55296]}","{\"pads\":[{\"slot\":0,\"axes\":[0,0,0,0,0,-1e200]}]}"}) {
        write(copy,head+row+"\n");
        REJECTS(InputTape::load(copy));
    }
    for(const char* suffix:{"\"tickRate\":120.2","\"tickRate\":4294967416","\"tickRate\":120,\"seed\":-1",
                            "\"tickRate\":120,\"resolution\":[-1,20]"}) {
        write(copy,std::string("{\"format\":\"pixelux-input-tape\",\"version\":1,")+suffix+"}\n");
        REJECTS(InputTape::load(copy));
    }
    Input invalid;
    invalid.cursor.x=INFINITY;
    REJECTS(idle.record(invalid));
});}
