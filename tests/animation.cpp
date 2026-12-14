#include "check.hpp"
#include <pixelux/animation.hpp>
#include <pixelux/timeline.hpp>
#include <fstream>

using namespace px;
using test::near;
namespace {
Routine sequence(std::string& log) {
    log+='a';
    co_yield Wait{.25f};
    log+='b';
    co_yield Wait{};
    log+='c';
}
Routine faulty() {
    throw std::runtime_error("routine error");
    co_return;
}
void timeline() {
    Timeline t;
    float v=0;
    std::string log;
    auto a=t.start(sequence(log));
    auto id=t.tween(.5f,[&](float f){v=f;},Ease::Smooth,.25f,[&]{log+='!';});
    t.after(.25f,[&]{t.after(0,[&]{log+='+';});});
    t.update(.25f);
    CHECK(v==0 && log=="a" && t.active(a));
    t.update(.25f);
    CHECK(near(v,.5f) && log=="ab+");
    t.update(.25f);
    CHECK(v==1 && log=="ab+c!" && !t.active(a) && !t.active(id));
    auto r=t.after(0,[&]{log+='?';});
    CHECK(t.cancel(r) && !t.active(r));
    t.update(0);
    CHECK(log=="ab+c!");
    t.start(faulty());
    REJECTS(t.update(.012f));
    t.update(0);
}
void animation() {
    test::Sandbox tmp("animation");
    auto path=tmp.path/"atlas.json";
    std::ofstream(path)<<R"({
      "frames":{
        "z":{"frame":{"x":0,"y":0,"w":4,"h":4},"spriteSourceSize":{"x":1,"y":2},"duration":50},
        "a":{"frame":{"x":4,"y":0,"w":4,"h":4},"duration":120},
        "b":{"frame":{"x":8,"y":0,"w":4,"h":4},"duration":90}},
      "meta":{"image":"walk.png","frameTags":[{"name":"walk","from":0,"to":2,"direction":"pingpong"}]}
    })";
    auto sheet=SpriteSheet::aseprite(path);
    auto clip=sheet.clips.at("walk");
    CHECK(clip.frames.size()==4 && clip.frames.back().source.x==4 && near(clip.duration(),.38f));
    CHECK(clip.sample(.11f).source.x==4);
    clip.frames[1].marker=clip.frames[3].marker="step";
    Animator animator;
    animator.state("walk",clip);
    animator.state("stand",Clip{{Cel{{0,0,4,4},.1f}}});
    bool stop=false;
    animator.transition("walk","stand",[&]{return stop;});
    Sprite atlas{12,4,std::vector<Color>(48,rgb(0xff1111))};
    Canvas c({24,24});
    animator.draw(c,atlas,{});
    CHECK(c.get(1,2)==rgb(0xff1111) && c.get(0,0)==0);
    animator.update(.1f);
    CHECK(animator.frame().source.x==4 && animator.markers()[0]=="step");
    animator.update(.09f);
    CHECK(animator.frame().source.x==8);
    stop=true;
    animator.update(.01f);
    CHECK(animator.current()=="stand");
    clip.loop=false;
    animator.state("once",clip);
    animator.transition("once","stand",{},true);
    animator.play("once");
    animator.update(.5f);
    CHECK(animator.current()=="stand" && animator.markers().size()==2);
    Skeleton rig;
    rig.add({-1,{}});
    rig.add({0,{{4,0}}});
    Motion motion;
    motion.tracks={{{0,{{0,0},0}},{1,{{10,0},1.5707963f}}}};
    motion.loop=false;
    auto pose=rig.sample(motion,1);
    auto tip=rig.matrices(pose)[1].origin;
    CHECK(near(tip.x,10) && near(tip.y,4));
    auto blend=rig.blend(rig.sample(motion,0),pose,.5f);
    CHECK(near(rig.matrices(blend)[1].origin.x,7.828427f));
    std::array<Attachment,1> attachments{{{1,{0,0,4,4}}}};
    rig.draw(c,atlas,attachments,pose);
    CHECK(c.get(8,6)==rgb(0xff1111));
    CameraRig cam;
    cam.zoom=2; cam.response=0; cam.bounds=Rect{0,0,200,100};
    cam.follow({180,100},{160,90},.01f);
    CHECK(near(cam.center.x,160) && near(cam.center.y,77.5f));
    cam.shake(6,.1f);
    cam.follow({180,100},{160,90},.05f);
    auto p=cam.camera({160,90}).project({30,40});
    CHECK(near(cam.worldPoint(p,{160,90}).y,40));
    cam.follow({180,100},{160,90},.05f);
    CHECK(near(cam.camera({160,90}).origin.x,120));
}
}
int main(){return test::run([]{timeline();animation();});}
