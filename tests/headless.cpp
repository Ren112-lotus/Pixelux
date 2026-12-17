#include "check.hpp"
#include <pixelux/headless.hpp>
#include <pixelux/hash.hpp>
#include <pixelux/tape.hpp>
#include <pixelux/scene.hpp>
#include <future>
using namespace px;

namespace {
struct Walker final:Game {
    int x=0,jumps=0,draws=0;
    std::vector<std::string> hashes;
    void update(Context& ctx,float dt) override {
        CHECK(ctx.tick==hashes.size() && ctx.fixedDelta==dt && ctx.deterministic);
        CHECK(!ctx.input.textServices && ctx.input.preedit.empty());
        CHECK(std::abs(ctx.time-(2.+double(ctx.tick)/120))<1e-10);
        if(ctx.input.down(Key::D)) ++x;
        if(ctx.input.pressed(Key::Space)) ++jumps;
        if(ctx.tick==2) ctx.setResolution(81,49);
        if(ctx.tick==5) ctx.setResolution(80,48);
        hashes.push_back(StateHash().all(ctx.seed,ctx.tick,x,jumps,ctx.resolution.w).hex());
    }
    void draw(Frame& frame,const Context&) override {
        ++draws;
        frame.canvas.clear(rgb(0x243345));
        frame.canvas.pixel(x,0,rgb(0xff0011));
        frame.reflect({.y=22});
        frame.canvas.pixel(x,23,rgb(0x00aaff));
    }
};
void loop() {
    test::Sandbox box("headless");
    InputTape tape({.seed=42,.resolution={80,48}});
    Config c;
    c.resolution={80,48};
    c.startTime=2;
    c.record=&tape;
    c.limitTicks=240;
    int observations=0;
    c.onTick=[&](const Context& ctx) {
        CHECK(ctx.seed==42 && ctx.tick==uint64_t(observations++));
        CHECK(ctx.input.pressed(Key::Space)==(ctx.tick==0));
    };
    Walker original;
    Headless run(original,c);
    Input input;
    input.held[size_t(Key::D)]=input.edge[size_t(Key::Space)]=true;
    input.preedit=U"IME";
    input.textServices=std::make_shared<TextServices>();
    CHECK(run.step(0)==0 && run.step(30,input)==30 && original.jumps==1 && original.x==30);
    CHECK(run.step(999)==210 && run.step()==0 && run.finished() && original.draws==0);
    CHECK(observations==240 && tape.size()==240);
    auto shot=run.capture();
    CHECK(shot.w==80 && shot.h==48 && shot.pixels[30]==rgb(0xff0011));
    CHECK(shot.pixels[23*80+30]==rgb(0x00aaff) && original.draws==1);
    tape.save(box.path/"walk.tape");
    auto loaded=InputTape::load(box.path/"walk.tape");
    CHECK(loaded==tape);
    InputTape copy(loaded.info());
    c.record=&copy;
    c.limitTicks=0;
    c.replay=&loaded;
    c.quitAfterReplay=true;
    c.capture=box.path/"end.png";
    observations=0;
    Walker played;
    CHECK(runHeadless(played,c)==0 && played.hashes==original.hashes && played.draws==1);
    CHECK(copy==tape && observations==240 && Sprite::load(c.capture).pixels==shot.pixels);
    c.record=nullptr;
    c.onTick={};
    c.replay=nullptr;
    c.capture.clear();
    c.quitAfterReplay=false;
    REJECTS(runHeadless(played,c));
    c.limitFrames=60;
    Walker frames;
    CHECK(runHeadless(frames,c)==0 && frames.hashes.size()==119 && !frames.draws);
    c.timing.tickRate=60;
    c.replay=&loaded;
    REJECTS(Headless(played,c));
}

struct Stage final:Scene {
    std::vector<uint64_t>& visits;
    explicit Stage(std::vector<uint64_t>& ticks):visits(ticks){}
    void update(Director&,Context& ctx,float) override {visits.push_back(ctx.tick);}
};
void loads() {
    test::Sandbox box("scene-sync");
    InputTape tape({.resolution={480,270}});
    for(unsigned i=0;i<8;++i) {
        tape.record({});
        if(i<3) tape.sceneLoad(SceneLoad::Wait);
        else if(i==3) tape.sceneLoad(SceneLoad::Commit);
    }
    tape.save(box.path/"load.tape");
    const auto loaded=InputTape::load(box.path/"load.tape");
    CHECK(loaded==tape);
    for(bool slow:{false,true}) {
        std::vector<uint64_t> visits;
        Director game(box.path,1);
        game.load([&] {
            if(slow) std::this_thread::sleep_for(std::chrono::milliseconds(15));
            return std::make_unique<Stage>(visits);
        });
        if(!slow) game.jobs.submit([]{}).get();
        InputTape again(loaded.info());
        Config c;
        c.record=&again;
        c.replay=&loaded;
        c.quitAfterReplay=true;
        runHeadless(game,c);
        CHECK(visits==std::vector<uint64_t>({3,4,5,6,7}));
        CHECK(again==tape && !game.loading());
    }
    Director absent(box.path,1);
    Config c;
    c.replay=&loaded;
    c.quitAfterReplay=true;
    REJECTS(runHeadless(absent,c));
    Director game(box.path,1);
    std::vector<uint64_t> visits;
    game.load([&] {return std::make_unique<Stage>(visits);});
    c.replay=nullptr;
    c.limitTicks=1;
    InputTape first;
    c.record=&first;
    runHeadless(game,c);
    Input in;
    InputTape::TickInfo info;
    CHECK(first.apply(0,in,&info) && info.sceneLoad==SceneLoad::Commit && visits.front()==0);
}
}
int main() {return test::run([] {loop();loads();});}
