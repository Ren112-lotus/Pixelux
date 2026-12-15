#include "check.hpp"
#include <pixelux/controller.hpp>
#include <pixelux/data.hpp>
using namespace px;
using test::near;
namespace {
constexpr float dt=1.f/60;
void input() {
    Input i;
    i.held[int(Key::Control)]=true;i.edge[int(Key::K)]=i.held[int(Key::K)]=true;
    auto control=captureBinding(i);
    CHECK(control && control->modifier==int(Key::Control) && control->code==int(Key::K));
    ActionMap map;map.bind("key",{*control});map.bind("move",{Binding::key(Key::A,-1),Binding::key(Key::D)});
    map.update(i);CHECK(map["key"].pressed);
    test::Sandbox tmp("controller");
    map.save(tmp.path/"keys.json");
    ActionMap loaded;loaded.load(tmp.path/"keys.json");
    CHECK(loaded.bindings("key")[0].modifier==int(Key::Control));
    i.held[int(Key::Control)]=false;map.update(i);CHECK(map["key"].released);
    i={};i.pads[1].connected=true;i.pads[1].axes[2]=-.72f;
    auto axis=captureBinding(i);
    CHECK(axis && axis->kind==Binding::Kind::Axis && axis->scale<0 && !captureBinding(i,i));
    CHECK(near(length(radialStick({.1f,.03f})),0));
    CHECK(near(length(radialStick({1,1})),1));
    CHECK(near(length(radialStick({.6f,0},.2f,2)),.25f));
    PressBuffer buffer;buffer.update({1,true,true},dt);
    CHECK(buffer.repeat() && buffer.consume() && !buffer.consume());
    buffer.update({1,true},.4f);CHECK(buffer.repeat());
    buffer.update({1,true},.01f);CHECK(!buffer.repeat());
    buffer.update({0,false,true,true},.01f);buffer.update({},.05f);CHECK(buffer.consume());
    ActionTape tape(42,dt);
    for(int k=0;k<120;++k) {
        i.held[int(Key::D)]=k>3 && k<84;map.update(i);tape.record(map);
    }
    CHECK(tape.size()==120);
    tape.save(tmp.path/"run.json");auto replay=ActionTape::load(tmp.path/"run.json");
    CHECK(replay.size()==120 && replay.seed()==42 && near(replay.step(),dt));
    ActionMap channel;
    replay.apply(4,channel);CHECK(channel["move"].pressed);
    replay.apply(3,channel);CHECK(!channel["move"].down);
    replay.apply(83,channel);CHECK(channel["move"].down && !channel["move"].pressed);
    replay.apply(84,channel);CHECK(channel["move"].released);
    REJECTS(replay.apply(120,channel));
    map.unbind("key");REJECTS(tape.record(map));
    writeJson(tmp.path/"v1.json",{{"jump",{{"threshold",.5},{"bindings",Json::array({Json::array({0,32,1,0,0})})}}}});
    map.load(tmp.path/"v1.json");CHECK(map.bindings("jump")[0].modifier==-1);
}
void solid() {
    PlatformController player;
    std::array floor{Platform{1,{-10,100},{200,1}},Platform{2,{64,10},{1,90}}};
    player.teleport({0,2});player.body.velocity={0,1000};player.tuning.terminal=1000;
    CHECK(player.step(.11f,{},floor).landed);CHECK(near(player.body.position.y,82));
    player.tuning.speed=900;player.tuning.acceleration=1.e5f;
    CHECK(player.step(.12f,{1},floor).contact.right && near(player.body.position.x,54));
    player.tuning.speed=110;
    CHECK(player.step(dt,{0,true,true},floor).jumped);
    auto up=player.body.velocity.y;CHECK(up<0 && !player.state().ground);
    player.step(dt,{},floor);
    CHECK(player.body.velocity.y>up*.5f && player.body.velocity.y<0);
    player.teleport({2,82});player.step(dt,{},floor);
    player.step(dt,{},{});CHECK(!player.state().ground);
    CHECK(player.step(dt,{0,true,true},{}).jumped);
    CHECK(!player.step(dt,{0,true,true},{}).jumped);
    player.teleport({2,78});player.body.velocity.y=100;
    CHECK(!player.step(dt,{0,true,true},floor).jumped);
    player.step(dt,{0,false,true},floor);
    CHECK(player.step(dt,{0,false,true},floor).jumped && player.state().landed);
    REJECTS(player.step(-dt,{},floor));
    floor[0].id=2;REJECTS(player.step(dt,{},floor));
}
void platforms() {
    PlatformController p;
    std::array ledge{Platform{1,{8,80},{60,6},PlatformKind::OneWay}};
    p.teleport({20,96});p.body.velocity.y=-235;
    bool landed=false;
    for(int i=0;i<60&&!landed;++i) {
        p.step(dt,{},ledge);
        if(i==14) CHECK(p.body.position.y<62 && !p.state().ground);
        landed=p.state().landed;
    }
    CHECK(landed && near(p.body.position.y,62));
    auto drop=p.step(dt,{0,true,true,true},ledge);
    CHECK(drop.dropped && !drop.ground && !drop.jumped);
    for(int i=0;i<20;i++) p.step(dt,{},ledge);
    CHECK(p.body.position.y>86);
    p.teleport({13,62});p.step(dt,{},ledge);
    ledge[0].delta={1,-.5f};
    for(int i=0;i<30;i++) {
        CHECK(p.step(dt,{},ledge).ground==1);
        ledge[0].position=ledge[0].position+ledge[0].delta;
    }
    CHECK(near(p.body.position.x,43)&&near(p.body.position.y,47));
    std::array ramp{Platform{1,{-100,100},{130,10}},Platform{2,{30,80},{40,20},PlatformKind::Ascending},
                    Platform{3,{70,80},{30,12}},Platform{4,{100,80},{40,20},PlatformKind::Descending},
                    Platform{5,{140,100},{120,10}}};
    p.teleport({10,82});
    for(int i=0;i<100;++i) {
        auto state=p.step(dt,{1},ramp);float center=p.body.position.x+5;
        if(center>37&&center<64) CHECK(state.ground==2 && state.normal.x<0);
        if(center>108&&center<134) CHECK(state.ground==4 && state.normal.x>0);
        CHECK(!state.contact.right);
    }
    CHECK(p.body.position.x>162 && near(p.body.position.y,82));
    for(int i=0;i<110;++i) p.step(dt,{-1},ramp);
    CHECK(p.body.position.x<20 && near(p.body.position.y,82));
    Canvas c({200,126});p.debug(c,ramp);
    CHECK(std::count_if(c.data().begin(),c.data().end(),[](auto c){return c!=0;})>200);
}
}
int main(){return test::run([]{input();solid();platforms();});}
