#include <pixelux/reload.hpp>
#include "check.hpp"
#include <atomic>
#include <fstream>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef near
#undef far
#endif

namespace fs=std::filesystem;
using namespace std::chrono_literals;
namespace {
// Each write gets a later timestamp, so changes are seen even on coarse clocks.
void stamp(const fs::path& file) {
    static auto t=fs::file_time_type::clock::now();
    t+=2s;
    fs::last_write_time(file,t);
}
void put(const fs::path& file,std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file,std::ios::binary)<<text;
    stamp(file);
}
void png(const fs::path& file,int w,int h,px::Color c) {
    px::Sprite{w,h,std::vector<px::Color>(size_t(w)*h,c)}.save(file);
    stamp(file);
}
bool has(const std::vector<px::ReloadEvent>& events,px::ReloadStatus status,std::string_view code={}) {
    for(auto& e:events) if(e.status==status && (code.empty() || e.diagnostics.count(code))) return true;
    return false;
}
struct Stats {
    int hp=0;
    float speed=0;
};
void from_json(const px::Json& j,Stats& s) {
    s.hp=j.at("hp").get<int>();
    s.speed=j.at("speed").get<float>();
}
constexpr px::DiagnosticCode badHp{"GAME001",px::Severity::Error,"hp must be positive"};
}

int main() {
    return test::run([] {
        test::Sandbox box("reload");
        auto root=box.path;
        px::ReloadOptions fast;
        fast.interval=0ms;
        fast.settle=0ms;

        // Embedded defaults remain active until a change or a forced read.
        {
            auto lazy=fast;
            lazy.loadOnWatch=false;
            px::HotReload hot(root,lazy);
            put(root/"a.txt","old");
            put(root/"b.txt","old");
            auto a=hot.text("a.txt");
            auto b=hot.text("b.txt");
            CHECK(!a.ready() && !b.ready() && hot.poll().empty());
            put(root/"b.txt","new");
            CHECK(hot.pollSome(0).empty() && hot.pollSome(1).empty());
            CHECK(hot.pollSome(1).size()==1 && *b.get()=="new" && !a.ready());
            CHECK(hot.reload().size()==2 && *a.get()=="old" && hot.poll().empty());
        }

        // JSON: valid -> invalid -> valid. Invalid data never reaches the game.
        {
            put(root/"config.json",R"({"volume":3})");
            px::HotReload hot(root,fast);
            int applied=0,lastVolume=0;
            std::vector<px::ReloadEvent> heard;
            hot.listen([&](const px::ReloadEvent& e){heard.push_back(e);});
            auto live=hot.json("config.json",{},[&](const px::Json& j){++applied;lastVolume=j.at("volume");});
            CHECK(live.ready() && live.revision()==1 && applied==1 && lastVolume==3 && !live.failed());
            auto first=live.get();

            CHECK(hot.poll().empty());                          // nothing changed
            put(root/"config.json",R"({"volume":3})");          // touched, same bytes
            CHECK(hot.poll().empty() && applied==1);

            put(root/"config.json","{\"volume\": 7,,}");
            auto events=hot.poll();
            CHECK(events.size()==1 && events[0].status==px::ReloadStatus::Rejected);
            CHECK(events[0].diagnostics.count("PX2001")==1 && events[0].revision==1);
            CHECK(events[0].diagnostics.items()[0].line==1 && events[0].diagnostics.items()[0].file=="config.json");
            CHECK(live.get()==first && live.revision()==1 && applied==1 && lastVolume==3);
            CHECK(live.failed() && live.diagnostics().failed());
            CHECK(hot.diagnostics().count("PX2001")==1);
            CHECK(hot.poll().empty());                          // the same bad file is reported once
            put(root/"config.json","{\"volume\": 7,,}");
            CHECK(hot.poll().empty());

            put(root/"config.json",R"({"volume":9})");
            events=hot.poll();
            CHECK(events.size()==1 && events[0].status==px::ReloadStatus::Applied && events[0].revision==2);
            CHECK(live.revision()==2 && applied==2 && lastVolume==9 && !live.failed());
            CHECK(first->at("volume")==3);                      // old snapshots stay valid
            CHECK(hot.diagnostics().empty());
            CHECK(heard.size()==3 && heard[0].status==px::ReloadStatus::Applied);  // first load is heard too
            CHECK(px::reloadStatusName(heard[1].status)=="rejected");

            // Forced reload decodes again even when the bytes are unchanged.
            events=hot.reload(live);
            CHECK(events.size()==1 && live.revision()==3 && applied==3);
        }

        // Typed data and custom checks: schema errors and game rules both reject.
        {
            put(root/"slime.json",R"({"hp":5,"speed":1.5})");
            px::HotReload hot(root,fast);
            Stats game;
            auto stats=hot.data<Stats>("slime.json",[&](const Stats& s){game=s;});
            CHECK(stats.ready() && game.hp==5 && test::near(game.speed,1.5f));
            put(root/"slime.json",R"({"hp":"many","speed":2})");
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Rejected,"PX2004") && game.hp==5 && stats.get()->hp==5);
            put(root/"slime.json",R"({"hp":8,"speed":2})");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && game.hp==8 && stats.get()->hp==8);

            put(root/"boss.json",R"({"hp":100})");
            int bossHp=0;
            auto boss=hot.json("boss.json",[](const px::Json& j,px::ReloadSource& s) {
                if(j.value("hp",0)<=0) s.report(badHp,"hp must be positive","/hp");
            },[&](const px::Json& j){bossHp=j.at("hp");});
            put(root/"boss.json",R"({"hp":-4})");
            events=hot.poll();
            CHECK(events.size()==1 && has(events,px::ReloadStatus::Rejected,"GAME001"));
            CHECK(events[0].diagnostics.items()[0].pointer=="/hp" && bossHp==100);
            CHECK(boss.get()->at("hp")==100 && boss.failed());
            CHECK(hot.unwatch(boss) && hot.size()==1 && !hot.unwatch(boss));
            put(root/"boss.json",R"({"hp":50})");
            CHECK(hot.poll().empty() && bossHp==100);
        }

        // An apply handler that throws discards the update without swapping the value.
        {
            put(root/"level.json",R"({"rooms":2})");
            px::HotReload hot(root,fast);
            bool explode=false;
            auto level=hot.json("level.json",{},[&](const px::Json&){if(explode) throw std::runtime_error("room graph broken");});
            explode=true;
            put(root/"level.json",R"({"rooms":3})");
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Rejected,"PX5003") && level.get()->at("rooms")==2 && level.revision()==1);
            CHECK(events[0].diagnostics.items()[0].message=="room graph broken");
            explode=false;
            put(root/"level.json",R"({"rooms":4})");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && level.get()->at("rooms")==4);
        }

        // Decoder exceptions become PX5002.
        {
            put(root/"custom.dat","abc");
            px::HotReload hot(root,fast);
            auto custom=hot.watch<size_t>("custom.dat",[](px::ReloadSource& s) -> size_t {
                if(s.text().find('!')!=std::string_view::npos) throw std::runtime_error("no shouting");
                return s.bytes().size();
            });
            CHECK(*custom.get()==3);
            put(root/"custom.dat","hey!");
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX5002") && *custom.get()==3);
        }

        // Replacing a manifest releases files the new version no longer reads.
        {
            put(root/"name.txt","a.txt");
            put(root/"a.txt","old");
            put(root/"b.txt","new");
            px::HotReload hot(root,fast);
            auto asset=hot.watch<char>("name.txt",[](px::ReloadSource& s) {
                return char(s.read(s.text()).front());
            });
            CHECK(*asset.get()=='o');
            put(root/"name.txt","b.txt");
            CHECK(hot.poll().size()==1 && *asset.get()=='n');
            put(root/"a.txt","unused");
            CHECK(hot.poll().empty() && asset.revision()==2);
        }

        // PNG: corrupt or oversized images are rejected and the old pixels stay.
        {
            png(root/"hero.png",2,2,0xff0000ffu);
            px::ValidationOptions limits;
            limits.maxImageSide=8;
            px::HotReload hot(root,fast);
            hot.validate(std::make_shared<px::Validator>(limits));
            int uploads=0;
            auto hero=hot.sprite("hero.png",[&](const px::Sprite&){++uploads;});
            CHECK(hero.ready() && hero.get()->w==2 && uploads==1);
            put(root/"hero.png","definitely not a png");
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX3001") && hero.get()->pixels[0]==0xff0000ffu);
            png(root/"hero.png",16,16,0xff00ff00u);
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX3003") && hero.get()->w==2 && uploads==1);
            png(root/"hero.png",3,1,0xff00ff00u);
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && hero.get()->w==3 && uploads==2);
        }

        // Atlas: metadata and image are one unit. Changing only the image
        // reloads it, and a smaller image that breaks the regions is refused.
        {
            px::AtlasBuilder builder;
            builder.add("hero",px::Sprite{6,4,std::vector<px::Color>(24,0xffffffffu)});
            builder.add("coin",px::Sprite{3,3,std::vector<px::Color>(9,0xff00ffffu)});
            auto packed=builder.pack({64,64},1,false);
            packed.save(root/"ui/atlas.png",root/"ui/atlas.json");
            stamp(root/"ui/atlas.png");stamp(root/"ui/atlas.json");
            px::HotReload hot(root,fast);
            auto atlas=hot.atlas("ui/atlas");
            CHECK(atlas.ready() && atlas.get()->regions.size()==2 && atlas.get()->regions.contains("coin"));
            auto width=atlas.get()->image.w;
            png(root/"ui/atlas.png",2,2,0xff000000u);
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Rejected,"PX4002") && atlas.get()->image.w==width);
            packed.image.save(root/"ui/atlas.png");
            stamp(root/"ui/atlas.png");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && atlas.revision()==2);
            put(root/"ui/atlas.json",R"({"hero":[0,0,1,1,0,0,1,1],"bad":[1,2]})");
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX4001") && atlas.get()->regions.size()==2);
            fs::remove(root/"ui/atlas.png");
            put(root/"ui/atlas.json",R"({"hero":[0,0,1,1,0,0,1,1]})");
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX1001") && atlas.get()->regions.size()==2);
        }

        // Removal keeps the last good value; a restored file loads again.
        {
            put(root/"items.json",R"(["sword"])");
            px::HotReload hot(root,fast);
            auto items=hot.json("items.json");
            fs::remove(root/"items.json");
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Removed,"PX5001") && items.get()->size()==1 && items.failed());
            CHECK(hot.poll().empty());
            CHECK(hot.diagnostics().count("PX5001")==1);
            put(root/"items.json",R"(["sword","shield"])");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && items.get()->size()==2 && items.revision()==2);
        }

        // A handler registered before its file exists starts empty and fills in later.
        {
            px::HotReload hot(root,fast);
            std::vector<px::ReloadEvent> heard;
            hot.listen([&](const px::ReloadEvent& e){heard.push_back(e);});
            auto later=hot.text("story/intro.txt");
            CHECK(!later.ready() && later.failed() && heard.size()==1 && heard[0].diagnostics.count("PX1001")==1);
            put(root/"story/intro.txt","bad \xff");
            CHECK(has(hot.poll(),px::ReloadStatus::Rejected,"PX1004") && !later.ready());
            put(root/"story/intro.txt","むかしむかし");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && *later.get()=="むかしむかし" && later.revision()==1);
        }

        // Locale files get the doctor's checks; with a Validator, sibling checks too.
        {
            put(root/"locale/en.json",R"({"hello":"Hello {name}","bye":"Bye"})");
            put(root/"locale/ja.json",R"({"hello":"こんにちは {name}","bye":"さようなら"})");
            px::HotReload hot(root,fast);
            hot.validate(std::make_shared<px::Validator>());
            px::Localization text;
            auto ja=hot.locale("locale/ja.json",[&](const px::Json& j){text.define("ja",j);});
            text.select("ja");
            CHECK(text.get("hello",{{"name","ルナ"}})=="こんにちは ルナ");
            put(root/"locale/ja.json",R"({"hello":"やあ {player}","bye":7})");
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Rejected,"PX4101") && events[0].diagnostics.count("PX4104")==1);
            CHECK(text.get("hello",{{"name","ルナ"}})=="こんにちは ルナ");
            put(root/"locale/ja.json",R"({"hello":"やあ {name}"})");
            events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Applied,"PX4102") && !events[0].diagnostics.failed());
            CHECK(text.get("hello",{{"name","ルナ"}})=="やあ ルナ");
        }

        // Interval and settle time: a burst of writes is read once, after it stops.
        {
            put(root/"burst.json","1");
            px::ReloadOptions slow;
            slow.interval=100ms;
            slow.settle=300ms;
            px::HotReload hot(root,slow);
            auto value=hot.json("burst.json");
            auto t=std::chrono::steady_clock::now()+1h;
            CHECK(hot.poll(t).empty());
            put(root/"burst.json","2");
            CHECK(hot.poll(t+50ms).empty());     // inside the interval: no scan
            CHECK(hot.poll(t+100ms).empty());    // change seen, settling
            put(root/"burst.json","{");          // half written
            CHECK(hot.poll(t+250ms).empty());    // changed again, settle restarts
            put(root/"burst.json","3");
            CHECK(hot.poll(t+400ms).empty());
            CHECK(hot.poll(t+600ms).empty());    // 200 ms since the last change
            auto events=hot.poll(t+700ms);
            CHECK(events.size()==1 && events[0].status==px::ReloadStatus::Applied && *value.get()==3 && value.revision()==2);
        }

        // Snapshots can be read from another thread while updates are applied.
        {
            put(root/"shared.json","0");
            px::HotReload hot(root,fast);
            auto shared=hot.json("shared.json");
            std::atomic<bool> stop=false;
            std::atomic<int> reads=0;
            std::thread reader([&] {
                while(!stop) {
                    auto v=shared.get();
                    if(v && v->is_number()) ++reads;
                }
            });
            for(int i=1;i<=20;++i) {
                put(root/"shared.json",std::to_string(i));
                hot.poll();
            }
            stop=true;
            reader.join();
            CHECK(*shared.get()==20 && shared.revision()==21 && reads>0);
        }

        // Size limits apply before decoding.
        {
            put(root/"huge.json",std::string(2048,' ')+"{}");
            px::ReloadOptions tight=fast;
            tight.maxFileBytes=1024;
            px::HotReload hot(root,tight);
            auto huge=hot.json("huge.json");
            CHECK(!huge.ready() && huge.diagnostics().count("PX1002")==1);
        }
#ifdef _WIN32
        // A file locked by an editor is retried, and reported only if it stays locked.
        {
            put(root/"locked.json","1");
            px::ReloadOptions retry=fast;
            retry.readRetries=2;
            px::HotReload hot(root,retry);
            auto locked=hot.json("locked.json");
            auto lock=[&] {
                return CreateFileW((root/"locked.json").c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            };
            put(root/"locked.json","2");
            auto handle=lock();
            CHECK(handle!=INVALID_HANDLE_VALUE);
            CHECK(hot.poll().empty() && hot.poll().empty());   // two retries
            CloseHandle(handle);
            auto events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Applied) && *locked.get()==2);
            put(root/"locked.json","3");
            handle=lock();
            CHECK(hot.poll().empty() && hot.poll().empty());
            events=hot.poll();
            CHECK(has(events,px::ReloadStatus::Rejected,"PX1001") && *locked.get()==2 && locked.failed());
            CHECK(hot.poll().empty());                         // reported once
            CloseHandle(handle);
            put(root/"locked.json","4");
            CHECK(has(hot.poll(),px::ReloadStatus::Applied) && *locked.get()==4);
        }
#endif
        REJECTS(px::HotReload(root,{-1ms,0ms}));
    });
}
