#include "check.hpp"
#include <pixelux/scene.hpp>
#include <pixelux/data.hpp>
using namespace px;
using test::near;

namespace {
struct Health {
    int hp=0;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE(Health,hp)
};
struct Speed { Vec2 v{}; };
void ecs() {
    World w,other;
    auto root=w.create("tree",{{10,5},1.570796327f,{2,1}});
    auto child=w.create("nest",{{3,1}},root);
    auto egg=w.create("egg",{{0,-1}},child);
    auto m=w.matrix(egg);
    CHECK(near(m.origin.x,10) && near(m.origin.y,11));
    auto p=m.inverse().point(m.point({7,9}));
    CHECK(near(p.x,7) && near(p.y,9));
    REJECTS(w.parent(root,egg));
    REJECTS(other.add<Health>(root));
    CHECK(!other.alive(root));
    w.parent(egg,root);
    CHECK(w.children(child).empty() && w.children(root).size()==2);
    w.add<Health>(child,23);
    REJECTS(w.add<Health>(child,1));
    CHECK(w.destroy(root) && w.size()==0 && !w.destroy(root));
    auto fresh=w.create();
    CHECK(fresh.index==root.index && fresh!=root && !w.alive(child));
    REJECTS(w.get<Transform>(root));
    CHECK(!w.find<Health>(fresh));
    for(int i=0;i<4096;++i) {
        auto e=w.create();
        w.add<Health>(e,i);
        if(i%2==0) w.add<Speed>(e,Vec2{1,2});
    }
    int iterated=0;
    REJECTS(w.each<Health>([&](Entity e,Health&){w.destroy(e);}));
    w.each<Health,Speed,Transform>([&](Entity e,Health& hp,Speed& speed,Transform& t){
        CHECK(hp.hp%2==0);
        t.position=t.position+speed.v;
        w.defer([e](World& game){game.destroy(e);});
        ++iterated;
    });
    CHECK(iterated==2048 && w.size()==4097);
    w.flush();
    CHECK(w.size()==2049);
    std::as_const(w).each<Health>([&](Entity e,const Health& h){CHECK(h.hp%2==1 && !w.has<Speed>(e));});
    Systems systems;
    std::string sequence;
    systems.add("post",[&](World&,float){sequence+='C';},20);
    systems.add("pre",[&](World&,float){sequence+='A';},-2);
    systems.add("movement",[&](World&,float){sequence+='B';});
    systems.run(w,.016f);
    systems.enable("movement",false);
    systems.run(w,.016f);
    CHECK(sequence=="ABCAC");
    Events::Connection otherListener;
    auto c=w.events.on<int>([&](int value){
        sequence+='0'+value;
        otherListener.disconnect();
        if(value==1) w.events.post(2);
    });
    otherListener=w.events.on<int>([&](int){sequence+='X';});
    w.events.post(1);
    w.events.dispatch();
    CHECK(sequence=="ABCAC1");
    w.events.dispatch();
    CHECK(sequence=="ABCAC12");
}
void storage() {
    test::Sandbox tmp("runtime");
    World w;
    Prefabs prefabs;
    prefabs.component<Health>("health");
    Json tree={{"name","unit"},{"components",{{"health",{{"hp",33}}}}},
               {"children",Json::array({Json{{"name","lamp"}}})}};
    auto a=prefabs.spawn(w,tree);
    w.get<Transform>(a).position={1.25f,-77};
    CHECK(w.get<Health>(a).hp==33);
    tree["children"][0]["components"]["missing"]=12;
    REJECTS(prefabs.spawn(w,tree));
    CHECK(w.size()==2);
    auto file=tmp.path/std::filesystem::path(u8"記録/s1.json");
    SaveFile v1;
    v1.save(file,prefabs.snapshot(w));
    v1.save(file,prefabs.snapshot(w));
    auto copy=prefabs.restore(v1.load(file));
    CHECK(copy->size()==2 && copy->parent(copy->named("lamp"))==copy->named("unit"));
    CHECK(copy->get<Health>(copy->named("unit")).hp==33);
    CHECK(near(copy->get<Transform>(copy->named("unit")).position.x,1.25f));
    SaveFile v2(2);
    REJECTS(v2.load(file));
    v2.migrate(1,[](Json& j){j[0]["name"]="changed";});
    CHECK(v2.load(file)[0]["name"]=="changed");
    CHECK(v1.load(file)[0]["name"]=="unit");
    auto bad=readJson(file);
    bad["data"][0]["name"]="different";
    writeJson(file,bad);
    REJECTS(v1.load(file));
    Jobs jobs(2);
    Assets assets(jobs,tmp.path);
    auto config=assets.load<Json>("values.json",[](auto& path){return readJson(path);});
    REJECTS(config.wait());
    CHECK(!config.ready() && !config.error().empty());
    writeJson(tmp.path/"values.json",Json{{"value",42}});
    assets.pump(true);
    auto old=config.wait();
    CHECK(config.ready() && config.revision()==1);
    {
        auto same=assets.load<Json>("./values.json",[](auto&){return Json(false);});
        CHECK(same.get()==old);
        writeJson(tmp.path/"values.json",Json{{"value",1101}});
        assets.pump(true);
        CHECK(same.wait()->at("value")==1101);
        CHECK(old->at("value")==42 && config.revision()==2);
        std::filesystem::remove(tmp.path/"values.json");
        assets.pump(true);
        REJECTS(same.wait());
        CHECK(same.get()->at("value")==1101);
    }
    config={};
    CHECK(assets.collect()==1);
}
struct Level final : Scene {
    std::string& steps;
    char symbol;
    Level(std::string& s,char ch):steps(s),symbol(ch){}
    void enter(Director& d) override { CHECK(d.current()==this); steps+=symbol; }
    void update(Director&,Context&,float) override { steps+='u'; }
    void suspend(Director&) noexcept override { steps+='s'; }
    void resume(Director&) noexcept override { steps+='r'; }
    void leave(Director&) noexcept override { steps+='x'; }
    void draw(Frame&,const Context&) override { steps+='d'; }
};
void stack() {
    std::string steps;
    Director game(".",1);
    Context c{};
    Frame frame;
    auto tick=[&]{game.update(c,.016f);};
    game.push(std::make_unique<Level>(steps,'A'));
    tick();
    auto overlay=std::make_unique<Level>(steps,'B');
    overlay->transparent=true;
    game.push(std::move(overlay));
    tick();
    game.draw(frame,c);
    game.pop();
    tick();
    CHECK(steps=="AusBuddxru");
    auto await=[&]{
        for(int i=0;i<3000 && game.loading();++i) {tick(); std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        CHECK(!game.loading());
    };
    game.load([]()->std::unique_ptr<Scene>{throw std::runtime_error("No level");});
    await();
    CHECK(game.depth()==1 && game.loadError()=="No level");
    game.load([&]{return std::make_unique<Level>(steps,'C');});
    await();
    CHECK(game.loadError().empty() && game.depth()==1 && steps.ends_with("sCxu"));
}
}
int main() {return test::run([]{ecs();storage();stack();});}
