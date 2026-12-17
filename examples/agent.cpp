#include "cli_help.hpp"
// The same platform game as PixeluxStarter, driven by a JSONL pipe or a tape.
#include "starter_game.hpp"
#include <pixelux/agent.hpp>
#include <pixelux/performance.hpp>
#ifdef PIXELUX_WITH_VULKAN
#include <pixelux/capture.hpp>
#endif
#include <charconv>
#include <iostream>
#include <optional>

namespace {
using namespace px;
AgentGame makeGame(const std::vector<std::string>& args,uint32_t seed) {
    if(!args.empty()) throw std::invalid_argument("This game has no startup flags");
    AgentGame app;
    auto instance=std::make_unique<starter::Starter>();
    auto* g=instance.get();
    app.game=std::move(instance);
    app.config.resolution={320,180};
    app.config.seed=seed;
    app.state.field("position",[g]{return g->actor().position;});
    app.state.field("velocity",[g]{return g->actor().velocity;});
    app.state.field("grounded",[g]{return g->contacts.below;});
    app.state.field("collision",[g] {
        const auto& c=g->contacts;
        return Json{{"left",c.left},{"right",c.right},{"above",c.above},{"below",c.below}};
    });
    app.state.field("gravity",[g]{return g->gravity;});
    app.state.field("speed",[g]{return g->speed;});
    app.state.part("actor",[g] {
        const auto& b=g->actor();
        const auto& c=g->contacts;
        return StateHash().all(b.position.x,b.position.y,b.velocity.x,b.velocity.y,
                               c.left,c.right,c.above,c.below,g->left()).value();
    });
    app.state.part("rules",[g]{return StateHash().all(g->speed,g->gravity).value();});
    app.controls["axis"]=[](Input& in,const Json& value) {
        if(!inIntegerRange(value,-1,1)) throw std::invalid_argument("axis must be -1, 0 or 1");
        in.held[size_t(Key::D)]=value==1;
        in.held[size_t(Key::A)]=value==-1;
    };
    app.controls["jump"]=[](Input& in,const Json& value){in.edge[size_t(Key::Space)]=value.get<bool>();};
    app.notes={{"axis","-1 left, 0 or 1 right, held"},{"jump","true presses jump on the first update"},
               {"position","top left corner of the actor in pixels, y down"},{"grounded","standing on a platform"}};
    app.debugLayers={{"actor","the actor's collision box"},{"velocity","one tenth of a second of travel"}};
    app.debug=[g](DebugDraw& d) {
        const auto& b=g->actor();
        const Vec2 centre=b.position+b.size*.5f;
        d.box("actor",b.position,b.position+b.size,rgb(0x40ff80),g->contacts.below?"ground":"air");
        d.arrow("velocity",centre,centre+b.velocity*.1f,rgb(0xffd040));
    };
    auto tune=[](float& setting,const Json& value) {
        if(!value.is_number()) throw std::invalid_argument("Expected a numeric setting");
        const auto n=value.get<double>();
        if(!(n>0 && n<=2000) || float(n)==0) throw std::invalid_argument("Expected 0 < value <= 2000");
        setting=float(n);
    };
    app.parameters["speed"]=[g,tune](const Json& value){tune(g->speed,value);};
    app.parameters["gravity"]=[g,tune](const Json& value){tune(g->gravity,value);};
    return app;
}

unsigned number(std::string_view s,bool zero=false) {
    unsigned n=0;
    auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
    if(ec!=std::errc{} || end!=s.data()+s.size() || (!n && !zero)) throw std::invalid_argument("Invalid count");
    return n;
}
constexpr std::string_view usage=
    "PixeluxAgent --agent [--output-dir DIR] [--seed N] [--gpu-capture]\n"
    "PixeluxAgent [--headless | --no-render] (--ticks N | --frames N | --replay FILE)\n"
    "             [--seed N] [--record FILE] [--hash FILE] [--hash-every N] [--verify FILE]\n"
    "             [--trace FILE] [--trace-fields FIELD,...] [--trace-when CONDITION]\n"
    "             [--profile FILE] [--capture FILE.png]\n"
    "Interactive: one JSON request per line. Send {\"cmd\":\"info\"} for controls.\n"
    "Batch: exit 0 on success, 1 for invalid input, 2 for a mismatch. See --help-json.\n";
} // namespace

#ifdef _WIN32
int wmain(int argc,wchar_t** argv)
#else
int main(int argc,char** argv)
#endif
try {
    using namespace px;
    AgentOptions options{.app="PixeluxStarter"};
    TraceOptions trace;
    std::filesystem::path record,replay,capture,profile;
    unsigned frames=0,ticks=0;
    bool agent=false,gpu=false,batch=false;
    for(int i=1;i<argc;++i) {
        const auto arg=std::filesystem::path(argv[i]).string();
        auto value=[&]() {
            if(++i>=argc) throw std::invalid_argument("Missing argument after "+std::string(arg));
            return std::filesystem::path(argv[i]);
        };
        if(arg=="--help") {std::cout<<usage;return 0;}
        else if(arg=="--help-json") {
            auto help=px::cli::describe(usage);
            help.update(agentHelp());
            help["fields"]=makeGame({},0).state.names();
#ifdef PIXELUX_WITH_VULKAN
            help["vulkan"]=true;
#else
            help["vulkan"]=false;
#endif
            std::cout<<help.dump()<<'\n';
            return 0;
        }
        else if(arg=="--agent") agent=true;
        else if(arg=="--gpu-capture") gpu=true;
        else if(arg=="--output-dir") options.directory=value();
        else if(arg=="--seed") options.seed=number(value().string(),true);
        else if(arg=="--headless" || arg=="--no-render") {}
        else {
            batch=true;
            if(arg=="--ticks") ticks=number(value().string());
            else if(arg=="--frames") frames=number(value().string());
            else if(arg=="--replay") replay=value();
            else if(arg=="--record") record=value();
            else if(arg=="--trace") trace.trace=value();
            else if(arg=="--trace-fields") trace.fields=traceFields(value().string());
            else if(arg=="--trace-when") trace.when=value().string();
            else if(arg=="--hash") trace.hash=value();
            else if(arg=="--hash-every") trace.hashEvery=number(value().string());
            else if(arg=="--verify") trace.verify=value();
            else if(arg=="--capture") capture=value();
            else if(arg=="--profile") profile=value();
            else throw std::invalid_argument("Unknown argument "+std::string(arg));
        }
    }
    if(agent) {
        if(batch) throw std::invalid_argument("Use JSON commands for Agent captures and tapes");
        if(gpu) {
#ifdef PIXELUX_WITH_VULKAN
            options.capture=vulkanCapture();
            options.captureBackend="vulkan";
#else
            throw std::invalid_argument("Vulkan not built");
#endif
        }
        Agent session(makeGame,options);
        return session.serve(std::cin,std::cout);
    }
    if((!frames && !ticks && replay.empty()) || (frames && ticks) || frames>INT32_MAX || gpu || options.directory!=".")
        throw std::invalid_argument(std::string(usage));
    checkOutputPaths({record,capture,profile,trace.trace,trace.hash},{replay,trace.verify});
    std::optional<InputTape> input;
    if(!replay.empty()) input=InputTape::load(replay);
    auto app=makeGame(input?input->info().args:options.args,input?input->info().seed:options.seed);
    auto& config=app.config;
    config.limitFrames=int(frames);
    config.limitTicks=ticks;
    config.capture=capture;
    InputTape tape({.app=options.app,.seed=config.seed,.resolution=config.resolution});
    if(input) {config.replay=&*input;config.quitAfterReplay=true;}
    if(!record.empty()) config.record=&tape;
    ReplayTrace writer(app.state,trace);
    config.onTick=[&](const Context&){writer.sample();};
    std::deque<FrameStats> stats;
    if(!profile.empty()) config.profile=[&](const FrameStats& s) {
        if(stats.size()==1024) stats.pop_front();
        stats.push_back(s);
    };
    runHeadless(*app.game,config);
    auto report=writer.finish();
    if(!record.empty()) tape.save(record);
    if(!profile.empty()) writeJson(profile,performanceReport(stats,1000./config.timing.captureRate));
    report["state"]=app.state.read();
    report["hashes"]=hashStrings(app.state.hashes());
    std::cout<<report.dump()<<'\n';
    return report.at("ok").get<bool>()?0:2;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
