#include "check.hpp"
#include <pixelux/hash.hpp>
#include <pixelux/pixelux.hpp>
#include <pixelux/tape.hpp>
using namespace px;

// A walker driven by keys, a pad and the pointer. Its whole state goes into
// one hash per tick, so two runs can be compared without looking at pixels.
struct Walker final:Game {
    Vec2 position{40,24},velocity{};
    int jumps=0,clicks=0,draws=0;
    bool sawReplay=false,sawLive=false;
    std::vector<uint64_t> trail;
    void update(Context& ctx,float dt) override {
        const auto& in=ctx.input;
        (ctx.replaying?sawReplay:sawLive)=true;
        CHECK(ctx.tick==trail.size());
        const float axis=float(in.down(Key::D))-float(in.down(Key::A))+in.pads[0].axis(PadAxis::LeftX);
        velocity.x+=(axis*60.f-velocity.x)*.2f;
        if(in.pressed(Key::Space) || in.pads[0].pressed(PadButton::A)) {velocity.y=-90;++jumps;}
        velocity.y=std::min(velocity.y+240*dt,120.f);
        position=position+velocity*dt;
        if(position.y>24) {position.y=24;velocity.y=0;}
        if(in.clicks[1] && in.inside) {position.x=float(in.mouse.x);++clicks;}
        trail.push_back(StateHash().all(position.x,position.y,velocity.x,velocity.y,jumps,clicks).value());
    }
    void draw(Frame& frame,const Context&) override {
        frame.canvas.clear(rgb(0x101820));
        ++draws;
    }
};

int main(){return test::run([]{
    test::Sandbox box("replay");
    InputTape tape({.app="replay test",.tickRate=120,.resolution={80,48}});
    for(unsigned t=0;t<240;++t) {
        Input in;
        in.held[size_t(Key::D)]=t>=12 && t<100;
        in.held[size_t(Key::A)]=t>=140 && t<170;
        in.edge[size_t(Key::Space)]=t==30 || t==31 || t==150;
        // Shortcuts on the tape must not reach the window or the disk.
        in.edge[size_t(Key::F11)]=t==20;
        in.edge[size_t(Key::F12)]=t==21;
        in.inside=true;
        in.mouse={int(t%80),10};
        in.clicks[1]=t==200;
        if(t>=180) {
            in.pads[0].connected=true;
            in.pads[0].axes[size_t(PadAxis::LeftX)]=-.5f;
            in.pads[0].edge[size_t(PadButton::A)]=t==185;
        }
        tape.record(in);
    }
    tape.save(box.path/"walk.tape");
    const auto loaded=InputTape::load(box.path/"walk.tape");

    auto base=[] {
        Config c;
        c.hidden=true;
        c.resolution={80,48};
        c.window={320,192};
        return c;
    };
    // Simulation only: every tick of the tape, no drawing, then stop.
    Walker quick;
    InputTape again(loaded.info());
    {
        auto c=base();
        c.replay=&loaded;
        c.record=&again;
        c.quitAfterReplay=c.virtualTime=c.drawOnDemand=true;
        run(quick,c);
    }
    CHECK(quick.trail.size()==240 && quick.draws==0 && quick.sawReplay && !quick.sawLive);
    CHECK(quick.jumps==4 && quick.clicks==1);
    CHECK(again==tape);
    CHECK(!std::filesystem::exists("captures"));

    // Drawn at the capture rate. The last frame is saved after the last tick.
    Walker drawn;
    {
        auto c=base();
        c.replay=&loaded;
        c.quitAfterReplay=c.virtualTime=true;
        c.capture=box.path/"end.png";
        run(drawn,c);
    }
    CHECK(drawn.trail==quick.trail && drawn.draws>100);
    CHECK(Sprite::load(box.path/"end.png").w==80);

    // A longer run hands control back to the (silent, hidden) devices.
    Walker longer;
    {
        auto c=base();
        c.replay=&loaded;
        c.limitFrames=140;
        run(longer,c);
    }
    CHECK(longer.trail.size()==279 && longer.sawReplay && longer.sawLive);
    CHECK(std::equal(quick.trail.begin(),quick.trail.end(),longer.trail.begin()));

    // Different input, different state.
    Walker other;
    {
        auto c=base();
        c.limitFrames=121;
        run(other,c);
    }
    CHECK(other.trail.size()==241 && !other.sawReplay && other.trail[100]!=quick.trail[100]);

    {
        auto c=base();
        c.replay=&loaded;
        c.timing.tickRate=60;
        Walker wrong;
        REJECTS(run(wrong,c));
        c.timing.tickRate=120;
        c.record=&again;
        REJECTS(run(wrong,c));
    }
});}
