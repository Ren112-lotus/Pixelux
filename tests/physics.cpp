#include "check.hpp"
#include <pixelux/physics.hpp>
#include <pixelux/observation.hpp>
#include <pixelux/input.hpp>

using namespace px;
using test::near;
namespace {
void physics() {
    World world;
    Physics2D physics;
    auto floor=physics.create({BodyKind::Static,{120,140}},Shape::box({240,20}));
    auto e=world.create("ball",{{100,10}});
    auto ball=physics.attach(world,e,{},Shape::circle(8));
    World otherWorld;
    auto otherEntity=otherWorld.create("ball");
    CHECK(e.localId()==otherEntity.localId() && e!=otherEntity && !world.alive(otherEntity));
    Physics2D other;
    auto otherFloor=other.create({BodyKind::Static},Shape::box({240,20}));
    CHECK(otherFloor.id==floor.id && otherFloor!=floor && !physics.valid(otherFloor));
    CHECK(!physics.destroy(otherFloor) && physics.valid(floor));
    REJECTS(physics.position(otherFloor));
    REJECTS(other.detach(world,e));
    int touches=0;
    auto token=world.events.on<Contact>([&](auto& hit){
        if(hit.began && !hit.sensor && (hit.first==e || hit.second==e)) {
            ++touches;
            CHECK(near(std::abs(hit.normal.y),1));
            const auto event=observeContacts(std::span(&hit,1)).at(0);
            CHECK(event.at("normal")==Json(hit.normal) && event.at("point")==Json(hit.point));
            CHECK((event.at("first")==e.localId() || event.at("second")==e.localId()) &&
                  !event.contains("owner"));
        }
    });
    for(int i=0;i<180;++i) {
        physics.step(world,1.f/120,2);
        world.events.dispatch();
    }
    CHECK(touches>0 && near(physics.position(ball).y,122,.6f));
    CHECK(near(world.get<Transform>(e).position.y,physics.position(ball).y));
    auto hit=physics.ray({100,2},{100,160});
    CHECK(hit && hit->body==ball && hit->entity==e && near(hit->point.y,114,.6f));
    CHECK(!physics.ray({100,2},{100,160},2));
    CHECK(physics.query({90,116},{110,128}).size()==1);
    CHECK(physics.query({-5,-5},{20,10}).empty());
    physics.impulse(ball,{20,-40});
    CHECK(physics.velocity(ball).y<0);
    Canvas c({240,180});
    physics.debug(c);
    CHECK(c.get(1,130)!=0);
    auto joint=physics.link(floor,ball,{100,140},physics.position(ball),2);
    auto otherJoint=other.hinge(otherFloor,other.create({},Shape::circle(4)),{0,0});
    CHECK(joint.id==otherJoint.id && !physics.unlink(otherJoint));
    CHECK(physics.unlink(joint) && !physics.unlink(joint));
    auto hinge=physics.hinge(floor,ball,{100,120});
    world.destroy(e);
    physics.step(world,.01f);
    CHECK(!physics.valid(ball) && !physics.unlink(hinge) && physics.count()==1);
    REJECTS(physics.velocity(ball));
    REJECTS(physics.create({},Shape::circle(-1)));
    REJECTS(physics.create({},Shape::polygon({{0,0},{2,0},{1,1},{2,2},{0,2}})));
    CHECK(physics.count()==1);
    auto tri=physics.create({BodyKind::Dynamic,{0,0}},Shape::polygon({{0,0},{20,0},{10,20}}));
    auto sensor=Shape::box({64,64}); sensor.sensor=true; sensor.category=2;
    physics.create({BodyKind::Static,{0,0}},sensor);
    physics.step(.01f);
    CHECK(!physics.contacts().empty() && physics.contacts()[0].sensor && physics.contacts()[0].began);
    const auto sensorEvent=observeContacts(physics.contacts()).at(0);
    CHECK(sensorEvent.at("sensor") && sensorEvent.at("first").is_null() && !sensorEvent.contains("normal"));
    auto sensorHit=physics.ray({0,-50},{0,45},2,true);
    CHECK(sensorHit && near(sensorHit->point.y,-32));
    physics.teleport(tri,{150,0});
    physics.step(.01f);
    CHECK(!physics.contacts().empty() && !physics.contacts()[0].began);
    auto mover=world.create();
    auto m=physics.attach(world,mover,{BodyKind::Kinematic},Shape::box({8,10}));
    world.get<Transform>(mover).position={76,16};
    physics.step(world,.01f);
    CHECK(near(physics.position(m).x,76));
    physics.detach(world,mover);
    CHECK(!physics.valid(m) && !world.has<RigidBody>(mover));
}
void movingOrigin() {
    Physics2D p({0,0});
    World w,other;
    auto e=w.create("root",{{600,15}});
    auto child=w.create("local",{{6,3}},e);
    auto id=p.attach(w,e,{},Shape::circle(3));
    auto shape=Shape::box({10,10});shape.sensor=true;
    auto zone=p.create({BodyKind::Static,{600,15}},shape);
    auto anchor=p.create({BodyKind::Static,{630,15}},Shape::circle(3));
    auto joint=p.link(anchor,id,{630,15},{600,15});
    REJECTS(p.destroy(id));
    REJECTS(p.shiftOrigin(other,{1,0}));
    CHECK(p.position(id).x==600 && w.has<RigidBody>(e));
    p.step(w,.01f);
    CHECK(p.contacts().size()==1 && p.contacts()[0].began);
    p.shiftOrigin(w,{512,-32});
    CHECK(p.position(id).x==88 && p.position(zone).y==47);
    CHECK(w.matrix(child).origin.x==94 && w.get<Transform>(child).position.x==6);
    p.step(w,.01f);
    CHECK(p.contacts().empty() && near(p.position(id).x,88));
    CHECK(near(p.position(anchor).x-p.position(id).x,30));
    CHECK(p.unlink(joint));
    p.detach(w,e);
    p.step(w,.01f);
    CHECK(p.contacts().size()==1 && !p.contacts()[0].began && p.contacts()[0].sensor);
    p.step(w,.01f);
    CHECK(p.contacts().empty());
}
void controls() {
    ActionMap map;
    map.bind("move",{Binding::key(Key::A,-1),Binding::key(Key::D),Binding::axis(PadAxis::LeftX)});
    map.bind("accept",{Binding::key(Key::Enter),Binding::button(PadButton::A,1),Binding::mouse(0)});
    map.bind("zoom",{Binding::wheel()});
    Input in;
    in.held[int(Key::A)]=true;
    in.pads[1].connected=true; in.pads[1].held[0]=true;
    map.update(in);
    CHECK(map["move"].pressed && map["move"].value==-1 && map["accept"].pressed);
    map.update(in);
    CHECK(!map["move"].pressed && map["accept"].down);
    in={};
    in.pads[0].connected=true;
    in.pads[0].axes[0]=.1f;
    map.update(in);
    CHECK(map["move"].released && map["move"].value==0 && map["accept"].released);
    in.pads[0].axes[0]=.58f;
    in.edge[int(Key::Enter)]=true;
    in.scroll=-2;
    map.update(in);
    CHECK(near(map["move"].value,.5f) && map["accept"].pressed && !map["accept"].down);
    CHECK(map["zoom"].pressed && map["zoom"].value==-1);
    test::Sandbox tmp("input");
    map.save(tmp.path/"keys.json");
    ActionMap restored;
    restored.load(tmp.path/"keys.json");
    restored.update(in);
    CHECK(near(restored["move"].value,.5f) && restored["accept"].pressed);
    REJECTS(restored.bind("bad",{Binding::mouse(10)}));
}
}
int main() { return test::run([]{physics();movingOrigin();controls();}); }
