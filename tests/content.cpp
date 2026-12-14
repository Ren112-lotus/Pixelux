#include "check.hpp"
#include <pixelux/content.hpp>
#include <fstream>
using namespace px;
namespace {
void content() {
    test::Sandbox tmp("assets8");
    auto p=tmp.path;
    AtlasBuilder a;
    Sprite s{4,4,std::vector<Color>(16)};
    s.pixels[5]=rgb(0xffee55);s.pixels[6]=rgb(0x3399ff);
    a.add("item",s);a.add("second",s);
    REJECTS(a.add("item",s));
    REJECTS(a.pack({3,3}));
    auto atlas=a.pack({4,8});
    auto r=atlas.regions.at("item");
    CHECK(atlas.image.w==4 && atlas.image.h==6 && r.offset.x==1 && r.source.w==2);
    CHECK(atlas.image.pixels[0]==s.pixels[5] && atlas.image.pixels[3]==s.pixels[6]);
    atlas.save(p/"a.png",p/"a.json");
    auto round=SpriteAtlas::load(p/"a.png",p/"a.json");
    CHECK(round.image.pixels==atlas.image.pixels && round.regions.at("item").original.w==4);
    AssetPack pack;
    std::ofstream(p/"dialog")<<"Hello";
    pack.addFile("art",p/"a.png");pack.addFile("text",p/"dialog");pack.add("empty",{});
    REJECTS(pack.add("text",{}));
    pack.save(p/"pack");
    auto disk=AssetPack::load(p/"pack");
    CHECK(disk.size()==3 && disk.text("text")=="Hello" && disk.text("empty").empty());
    CHECK(disk.sprite("art").pixels==atlas.image.pixels);
    REJECTS(disk.read("bad"));
    std::filesystem::resize_file(p/"pack",9);
    REJECTS(AssetPack::load(p/"pack"));
    Jobs jobs(1);Assets cache(jobs,p);
    auto art=cache.load<SpriteAtlas>("a.json",[p](auto path){return SpriteAtlas::load(p/"a.png",path);});
    cache.watch(art,"a.png");
    auto first=art.wait();
    CHECK(cache.memoryBytes()==first->memoryBytes());
    auto text=cache.text("dialog");
    CHECK(*text.wait()=="Hello");
    text={};
    cache.budget(0);
    CHECK(cache.inspect().size()==1 && cache.inspect()[0].pinned);
    std::ofstream(p/"a.png")<<"bad";
    cache.pump(true);
    REJECTS(art.wait());
    CHECK(art.get()==first && art.revision()==1);
    atlas.image.save(p/"a.png");cache.pump(true);art.wait();
    CHECK(art.revision()==2);
    art={};cache.pump();CHECK(cache.memoryBytes()==0);
    Localization strings;
    strings.define("ja",{{"key","{name}のかばん × {n}"}});strings.define("en",{{"fallback","OK"}});
    strings.select("ja-JP","en");
    CHECK(strings.get("key",{{"name","夜"},{"n",5}})=="夜のかばん × 5");
    CHECK(strings.get("fallback")=="OK" && strings.get("none")=="none");
    REJECTS(strings.define("fr",{{"bad",3}}));
}
void saves() {
    test::Sandbox tmp("slots");
    SaveSlots slots(tmp.path,1,2);
    Json state={{"world",std::string(3000,'z')},{"count",1}};
    CHECK(slots.save(2,state)==1);
    state["count"]=2;slots.save(2,state);
    CHECK(std::filesystem::file_size(tmp.path/"2/2.pxs")<500);
    CHECK(slots.load(2).data==state);
    state["count"]=3;slots.save(2,state);
    std::ofstream(tmp.path/"2/3.pxs")<<"torn";
    CHECK(slots.load(2).recovered && slots.load(2).data["count"]==2);
    for(int i=4;i<=15;++i) {
        state["count"]=i;CHECK(slots.save(2,state)==uint64_t(i));CHECK(slots.load(2).data==state);
    }
    CHECK(std::distance(std::filesystem::directory_iterator(tmp.path/"2"),{})<=6);
    slots.save(0,{{"slot",0}});
    CHECK(slots.list().size()==2 && slots.list()[0].slot==0);
    SaveSlots upgrade(tmp.path,2);
    REJECTS(upgrade.load(2));
    upgrade.migrate(1,[](Json& v){v["added"]=true;});
    auto migrated=upgrade.load(2).data;
    CHECK(migrated["added"]==true);upgrade.save(2,migrated);
    REJECTS(slots.save(2,state));
    AutoSave timer(2);int saved=0;
    timer.dirty();CHECK(!timer.tick(1,[&]{++saved;}));
    REJECTS(timer.tick(1,[]{throw std::runtime_error("retry");}));
    CHECK(timer.pending() && timer.tick(.1f,[&]{++saved;}) && saved==1);
    CHECK(!timer.flush([&]{++saved;}));
}
}
int main(){return test::run([]{content();saves();});}
