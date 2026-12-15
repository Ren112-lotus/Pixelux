#include "check.hpp"
#include <pixelux/controller.hpp>
using namespace px;
struct Check final:Game {
    ActionTape tape;
    ActionMap actions;
    PlatformController player;
    std::array<Platform,1> floor{Platform{1,{0,60},{1000,16}}};
    unsigned rate;
    unsigned draws=0;
    explicit Check(unsigned hz):tape(42,1.f/hz),rate(hz) {
        actions.bind("move",{Binding::key(Key::D)});
        player.teleport({20,42});
        player.body.velocity.x=player.tuning.speed;
    }
    void update(Context& ctx,float dt) override {
        CHECK(!ctx.quit && ctx.tick==tape.size() && dt==ctx.fixedDelta);
        CHECK(std::abs(ctx.time-(5.+double(ctx.tick)/rate))<1.e-9);
        Input in;in.held[int(Key::D)]=true;
        actions.update(in);tape.record(actions,dt);
        player.step(dt,PlatformInput::actions(actions),floor);
        if(tape.size()==rate) ctx.quit=true;
    }
    void draw(Frame&,const Context& c) override {
        CHECK(c.tick==tape.size() && c.interpolation>=0 && c.interpolation<1);
        ++draws;
    }
};
int main(){return test::run([]{
    for(auto hz:{120u,60u,144u}) {
        Config c;c.hidden=true;c.resolution={80,48};c.window={320,192};
        c.shortcuts=false;c.limitFrames=67;c.startTime=5.;c.timing.tickRate=hz;
        Check game(hz);
        uint64_t previous=0;
        c.profile=[&](const FrameStats& s) {
            CHECK(s.tick==previous+s.updateSteps && s.tick==game.tape.size());
            CHECK(s.droppedSeconds==0);
            previous=s.tick;
        };
        run(game,c);
        CHECK(previous>0 && previous<hz);
        CHECK(game.draws>0 && game.tape.size()==hz && game.tape.duration()==1);
        CHECK(test::near(game.player.body.position.x,130,.003f));
    }
});}
