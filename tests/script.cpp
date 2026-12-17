#include "check.hpp"
#include <pixelux/script.hpp>
#include <pixelux/tape.hpp>
using namespace px;
int main() {return test::run([]{
    {
        InputTape tape({.seed=377});
        ActionTape actions(377);
        Script a(tape),b(actions),c(5000,378);
        const char* source=R"(
            local initial=math.random()
            function sequence()
                return {initial,math.random(1,1000000),math.random()}
            end
            function reset() math.randomseed() return math.random() end
        )";
        for(auto* vm:{&a,&b,&c}) vm->load(source);
        const auto first=a.call("sequence");
        CHECK(first==b.call("sequence") && first!=c.call("sequence"));
        for(int i=0;i<30;++i) CHECK(a.call("sequence")==b.call("sequence"));
        CHECK(a.call("reset")==first.at(0));
        a.load(source);
        CHECK(a.call("sequence")==first);
    }
    Script script(5000);
    int calls=0;
    script.bind("multiply",[&](const Json& args)->Json{
        ++calls;return args.at(0).get<int>()*args.at(1).get<int>();
    });
    script.load(R"(
        function update(dt)
            local p=px.getPosition("cat")
            local action=px.action("walk")
            p[1]=p[1]+action.value*dt*60
            px.setPosition("cat",p)
            if action.pressed then
                px.spawn("dust",{p[1],1})
                px.emit("walk",{x=p[1],count=px.multiply(3,4)})
            end
        end
        function loop() while true do end end
        function bad() local t={} t.a=t return t end
        function nativeError() px.multiply("not-a-number") end
        function echo(a) return a end
        function check() return io==nil and os==nil and package==nil end
        function delete() px.despawn("dust") end
    )");
    CHECK(script.has("update") && !script.has("missing"));
    CHECK(script.call("check")==true);
    World world;
    auto cat=world.create("cat");
    ActionMap actions;
    actions.bind("walk",{Binding::key(Key::D)});
    Input input;
    input.held[int(Key::D)]=true;
    int steps=0;
    auto c=world.events.on<ScriptEvent>([&](auto& e){
        CHECK(e.name=="walk" && test::near(e.data.at("x"),1) && e.data.at("count")==12);
        ++steps;
    });
    for(int k=0;k<10;++k) {
        actions.update(input);
        script.tick(world,actions,1.f/60);
        world.events.dispatch();
    }
    CHECK(world.named("dust") && steps==1 && calls==1);
    CHECK(test::near(world.get<Transform>(cat).position.x,10));
    REJECTS(script.call("delete"));
    REJECTS(script.call("loop"));
    REJECTS(script.call("bad"));
    REJECTS(script.call("nativeError"));
    REJECTS(script.load("broken #"));
    REJECTS(script.load("while true do end"));
    Json data={{"music","風の音"},{"notes",Json::array({2,3,5})},{"ok",true}};
    CHECK(script.call("echo",Json::array({data}))==data);
    script.load("function update(dt) px.despawn('dust') end");
    script.tick(world,actions,.001f);
    CHECK(world.size()==1);
});}
