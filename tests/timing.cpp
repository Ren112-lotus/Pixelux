#include "check.hpp"
#include <pixelux/controller.hpp>
#include <pixelux/scene.hpp>

using namespace px;
namespace {
void clocks() {
    FixedClock a;
    CHECK(!a.ready() && !a.consume() && a.fixedDelta()==defaultFixedDelta);
    a.prime();
    CHECK(a.consume() && a.tick()==1);
    REJECTS(a.prime());
    a.advance(.5/120);
    CHECK(!a.ready() && test::near(a.interpolation(),.5f));
    a.advance(.5/120);
    CHECK(a.consume() && !a.ready());
    a.advance(2);
    int n=0;
    while(a.consume()) ++n;
    CHECK(n==12 && std::abs(a.droppedSeconds()-1.9)<1.e-9);
    REJECTS(FixedClock(Timing{0}));
    REJECTS(FixedClock(Timing{120,0}));
    REJECTS(a.advance(-1));
    FixedClock almost;
    almost.advance((1.-1.e-8)/120.);
    CHECK(!almost.ready() && almost.interpolation()<1);
    for(auto rate:{24u,60u,100u,120u,144u,240u}) {
        FixedClock b({rate,59},7.5);
        for(int i=0;i<59*60;i++) {
            b.advanceCapture();
            while(b.consume()) {}
        }
        CHECK(b.tick()==rate*60 && b.time()==67.5 && b.interpolation()==0);
    }
}
void playback() {
    ActionMap actions,replay;actions.bind("jump",{Binding::key(Key::Space)});
    Input in;in.held[32]=true;
    ActionTape tape(5,1.f/60);
    for(int i=0;i<60;++i) {
        in.held[32]=i<37;
        actions.update(in);
        tape.record(actions,1.f/60);
    }
    REJECTS(tape.record(actions,1.f/120));
    CHECK(tape.duration()==1 && tape.size()==60);
    test::Sandbox tmp("timing");
    tape.save(tmp.path/"input.json");
    auto loaded=ActionTape::load(tmp.path/"input.json");
    for(unsigned hz:{30u,60u,120u,144u}) {
        int presses=0,releases=0;
        for(unsigned k=0;k<hz;++k) {
            CHECK(loaded.applyAtTick(k,hz,replay));
            presses+=replay["jump"].pressed;releases+=replay["jump"].released;
            if(hz==120) CHECK(replay["jump"].down==(k<74));
        }
        CHECK(presses==1 && releases==1);
        CHECK(!loaded.applyAtTick(hz,hz,replay) && !replay["jump"].down);
    }
    ActionTape quick;
    CHECK(quick.step()==defaultFixedDelta);
    in.held[32]=true;actions.update(in);quick.record(actions);
    in.held[32]=false;actions.update(in);quick.record(actions);
    CHECK(quick.applyAtTick(0,60,replay));
    auto jump=replay["jump"];CHECK(jump.pressed&&jump.released&&!jump.down);
    REJECTS(quick.applyAtTick(0,0,replay));
}
struct Walk final:Scene {
    ActionMap actions;
    ActionTape tape{42};
    PlatformController body;
    std::array<Platform,1> floor{Platform{1,{0,60},{1000,15}}};
    int count=0;
    Walk() {
        actions.bind("move",{Binding::key(Key::D)});
        body.teleport({20,42});
        body.body.velocity.x=body.tuning.speed;
        systems.add("walk",[this](World&,float dt){
            CHECK(dt==tape.step());
            body.step(dt,PlatformInput::actions(actions),floor);
            ++count;
        });
    }
    void update(Director&,Context& ctx,float dt) override {
        actions.update(ctx.input);tape.record(actions,dt);
    }
};
void integration() {
    Director director(".",1);
    auto walking=std::make_unique<Walk>();auto* current=walking.get();
    director.push(std::move(walking));
    FixedClock clock;
    Context ctx{};ctx.input.held[int(Key::D)]=true;
    for(int i=0;i<60;++i) {
        clock.advanceCapture();
        while(clock.consume()) director.update(ctx,clock.fixedDelta());
    }
    CHECK(current->count==120 && current->tape.duration()==clock.time());
    CHECK(test::near(current->body.body.position.x,130));
    PlatformController replay;replay.teleport({20,42});replay.body.velocity.x=replay.tuning.speed;
    ActionMap out;
    for(size_t i=0;i<current->tape.size();++i) {
        current->tape.apply(i,out);
        replay.step(current->tape.step(),PlatformInput::actions(out),current->floor);
    }
    CHECK(replay.body.position.x==current->body.body.position.x);
}
}
int main(){return test::run([]{clocks();playback();integration();});}
