#include <pixelux/agent.hpp>
#include <pixelux/performance.hpp>
#include <pixelux/condition.hpp>
#include "input_codec.hpp"
#include "json_line.hpp"
#include "ticks.hpp"
#include <algorithm>
#include <utility>
#include <optional>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace px {
namespace {
namespace fs=std::filesystem;
using Timer=std::chrono::steady_clock;
void accept(const Json& request,std::initializer_list<std::string_view> keys) {
    for(auto& [name,_]:request.items())
        if(name!="cmd" && name!="id" && std::find(keys.begin(),keys.end(),name)==keys.end())
            throw std::invalid_argument("Unknown request member: "+name);
}
unsigned count(const Json& value,unsigned min,unsigned max) {
    if(!value.is_number_integer() || value.get<uint64_t>()<min || value.get<uint64_t>()>max)
        throw std::invalid_argument("Expected an integer from "+std::to_string(min)+" to "+std::to_string(max));
    return value.get<unsigned>();
}
auto keys(const auto& registry) {
    Fields list;
    for(const auto& [key,_]:registry) list.push_back(key);
    return list;
}
fs::path fileIn(const fs::path& dir,const Json& path,const char* extension) {
    const auto name=path.get<std::string>();
    if(name.empty() || name[0]=='.' || name.find_first_of("/\\:")!=std::string::npos ||
        name.find('\0')!=std::string::npos || name.size()>240)
        throw std::invalid_argument("Expected a file name without a directory");
    auto file=dir/fs::path(std::u8string(name.begin(),name.end()));
    if(file.extension()!=extension) throw std::invalid_argument(std::string("Expected a ")+extension+" file");
    if(fs::is_symlink(file) || (fs::exists(file) && (!fs::is_regular_file(file) || fs::hard_link_count(file)!=1)))
        throw std::invalid_argument("Expected an unlinked regular file");
    return file;
}
// Names are a convenience of the Agent. A tape stores numbers only.
void spell(Json& row,const char* member,int(*code)(std::string_view)) {
    if(!row.is_object() || !row.contains(member) || !row.at(member).is_array()) return;
    for(auto& value:row.at(member)) if(value.is_string()) {
        const auto& name=value.get_ref<const std::string&>();
        const int number=code(name);
        if(number<0) throw std::invalid_argument("Unknown name in "+std::string(member)+": "+name);
        value=number;
    }
}
Input decodeInput(Json row,const AgentGame& session) {
    if(!row.is_object()) throw std::invalid_argument("input must be an object");
    Json extra=Json::object();
    for(auto& [key,_]:session.controls) if(row.contains(key)) {
        extra[key]=std::move(row.at(key));
        row.erase(key);
    }
    for(const char* member:{"held","edge","repeat"}) spell(row,member,keyCode);
    for(const char* member:{"buttons","clicks"}) spell(row,member,mouseCode);
    if(row.contains("pads") && row.at("pads").is_array()) for(auto& pad:row.at("pads"))
        for(const char* member:{"held","edge"}) spell(pad,member,padCode);
    Input result=detail::InputCodec::decode(row);
    if(!row.contains("mouseDown")) result.mouseDown=result.buttons[0];
    if(!row.contains("clicked")) result.clicked=result.clicks[0];
    for(auto& [key,value]:extra.items()) session.controls.at(key)(result,value);
    return result;
}
Json error(std::string message) {
    return {{"ok",false},{"error",std::move(message)}};
}
// "hit.png" and 105 give "hit-000105.png", which sorts in order of time.
Json numbered(const Json& name,uint64_t tick) {
    const auto text=name.get<std::string>();
    char digits[24];
    std::snprintf(digits,sizeof digits,"-%06llu",static_cast<unsigned long long>(tick));
    const auto dot=text.rfind('.');
    return text.substr(0,dot)+digits+(dot==std::string::npos?"":text.substr(dot));
}
// Whether `name` is a file that numbered(base, ...) can produce. Windows
// treats names that differ only in case as one file.
bool numberedFrom(const Json& name,const Json& base) {
    const auto fold=[](std::string text) {
        for(auto& c:text) if(c>='A' && c<='Z') c=char(c-'A'+'a');
        return text;
    };
    const auto text=fold(name.get<std::string>()),from=fold(base.get<std::string>());
    const auto dot=from.rfind('.');
    const auto stem=from.substr(0,dot)+"-",tail=dot==std::string::npos?std::string():from.substr(dot);
    if(text.size()<=stem.size()+tail.size() || text.compare(0,stem.size(),stem) ||
       text.compare(text.size()-tail.size(),tail.size(),tail)) return text==from;
    return std::all_of(text.begin()+stem.size(),text.end()-tail.size(),[](char c) {return c>='0' && c<='9';});
}
// How to draw one capture.
struct Shot {
    bool debug=false;
    Fields layers;
    int scale=1;
};
} // namespace

Json agentHelp() {
    return {{"protocol","pixelux-agent/1"},{"transport","stdio-jsonl"},
            {"commands",{"info","query","step","measure","until","events","input","hash","set","call",
                         "capture","debug","compare","save","replay","reset","perf","quit"}},
            {"input",{"held","edge","repeat","mouse","cursor","scroll","buttons","clicks",
                      "mouseDown","clicked","inside","cancelled","typed","pads"}},
            {"names","held, edge and repeat take key numbers or names (\"F\", \"Space\", \"F5\", \"Num1\", \"RightShift\"). "
                     "buttons and clicks take \"Left\", \"Right\", \"Middle\". Pad held and edge take \"A\", \"LB\", \"Start\"."},
            {"condition","path == value, != < <= > >=, && || ! ( ), changed(path), rose(path), fell(path). "
                         "A path is a field with .member or [index]: collision.dummyHit, velocity[1]."},
            {"time","tick counts finished updates. t is tick-1, the zero-based number of the update "
                    "that produced a state, and matches t in the trace and hash files of ReplayTrace. "
                    "A game that writes its own files says in notes how it counts."},
            {"examples",Json::array({Json{{"cmd","step"},{"ticks",30},{"input",{{"held",{"D"}}}}},
                                    Json{{"cmd","until"},{"condition","changed(hits)"},{"maxTicks",600},
                                         {"capture","hit.png"},{"before",8},{"after",8}},
                                    Json{{"cmd","events"},{"ticks",600},{"condition","changed(hits)"},{"fields",{"hits"}}},
                                    Json{{"cmd","capture"},{"path","frame.png"},{"debug",true},{"scale",3}},
                                    Json{{"cmd","compare"},{"a","before.png"},{"b","after.png"},{"diff","diff.png"}},
                                    Json{{"cmd","reset"}}})}};
}

struct Agent::Impl {
    struct Session {
        AgentGame app;
        InputTape tape;
        std::optional<InputTape> replay;
        Headless simulation;
        Input held;
        std::deque<FrameStats> samples;
        bool modified=false;
        Config setup() {
            auto config=app.config;
            config.record=&tape;
            config.replay=replay?&*replay:nullptr;
            config.quitAfterReplay=false;
            return config;
        }
        Session(AgentGame game,TapeInfo info,std::optional<InputTape> playback):
            app(std::move(game)),tape(std::move(info)),replay(std::move(playback)),
            simulation(*app.game,setup()) {}
    };
    AgentFactory factory;
    AgentOptions options;
    std::unique_ptr<Session> current;
    bool closed=false;
    Impl(AgentFactory make,AgentOptions defaults):factory(std::move(make)),options(std::move(defaults)) {
        if(!factory || !options.maxTicks || !options.maxSamples || !options.maxEvents || !options.maxFrames)
            throw std::invalid_argument("Invalid Agent options");
        options.directory=fs::absolute(options.directory);
        reset(options.args,options.seed);
    }
    // A replay stops at `upTo` finished updates, or at the end of its tape.
    // Returns the session that this one replaces, which a caller may put back.
    std::unique_ptr<Session> reset(const Fields& args,uint32_t seed,std::optional<InputTape> replay={},
                                   uint64_t upTo=UINT64_MAX) {
        auto app=factory(args,seed);
        if(!app.game) throw std::invalid_argument("Agent factory returned no game");
        if(app.config.record || app.config.replay || app.config.limitFrames || app.config.limitTicks)
            throw std::invalid_argument("Agent manages input tapes and time limits");
        if(!app.debug && !app.debugLayers.empty()) throw std::invalid_argument("Debug layers without a debug callback");
        TapeInfo info{.app=options.app,.tickRate=app.config.timing.tickRate,.seed=seed,
                      .resolution=app.config.resolution,.args=args};
        auto session=std::make_unique<Session>(std::move(app),std::move(info),std::move(replay));
        if(session->replay) {
            if(session->replay->size()>options.maxTicks) throw std::length_error("Replay exceeds Agent tick limit");
            const auto count=std::min<uint64_t>(session->replay->size(),upTo);
            if(session->simulation.step(count)!=count)
                throw std::runtime_error("Game quit before the end of the tape");
        }
        return std::exchange(current,std::move(session));
    }
    uint64_t tick() const {return current->simulation.context().tick;}
    // The number that a trace gives to the update which produced this state.
    static Json index(uint64_t tick) {return tick?Json(tick-1):Json(nullptr);}
    Json sample(const Fields& fields) const {
        return {{"tick",tick()},{"t",index(tick())},{"state",current->app.state.read(fields)}};
    }
    Shot shot(const Json& request) const {
        Shot result;
        const auto& game=current->app;
        if(request.contains("scale")) result.scale=int(count(request.at("scale"),1,8));
        if(!request.contains("debug")) return result;
        const auto& debug=request.at("debug");
        if(debug.is_boolean()) result.debug=debug.get<bool>();
        else {
            result.layers=debug.get<Fields>();
            result.debug=true;
            if(result.layers.empty()) throw std::invalid_argument("debug takes true or a list of layers");
            for(const auto& layer:result.layers) if(!game.debugLayers.contains(layer))
                throw std::invalid_argument("Unknown debug layer: "+layer);
        }
        if(result.debug && !game.debug) throw std::invalid_argument("This game registers no debug shapes");
        return result;
    }
    Sprite picture(const Shot& shot) {
        auto& s=*current;
        auto image=options.capture?options.capture(*s.app.game,s.simulation.context()):s.simulation.capture();
        if(shot.debug) {
            DebugDraw shapes;
            s.app.debug(shapes);
            return shapes.render(image,shot.scale,shot.layers);
        }
        return shot.scale>1?DebugDraw().render(image,shot.scale,{},false):image;
    }
    Json save(const Sprite& image,const Json& name,const Shot& shot) {
        const auto path=fileIn(options.directory,name,".png");
        fs::create_directories(options.directory);
        image.save(path);
        Json info={{"path",name},{"width",image.w},{"height",image.h},{"tick",tick()},{"t",index(tick())},
                   {"backend",options.capture?options.captureBackend:"canvas"}};
        if(shot.scale>1) info["scale"]=shot.scale;
        if(shot.debug) info["debug"]=shot.layers.empty()?keys(current->app.debugLayers):shot.layers;
        return info;
    }
    Json capture(const Json& name,const Shot& shot={}) {return save(picture(shot),name,shot);}
    void advance(Input& input) {
        auto& s=*current;
        const auto begin=Timer::now();
        const bool stepped=s.simulation.step(1,input)!=0;
        FrameStats stats;
        stats.updateMs=std::chrono::duration<double,std::milli>(Timer::now()-begin).count();
        stats.tick=tick();
        stats.updateSteps=1;
        if(s.samples.size()==1024) s.samples.pop_front();
        s.samples.push_back(stats);
        if(stepped) {
            detail::clearEdges(input);
            detail::clearEdges(s.held);
        }
    }
    Json dispatch(const Json& request) {
        if(closed) throw std::logic_error("Agent is closed");
        const auto cmd=request.at("cmd").get<std::string>();
        if(cmd=="quit") {accept(request,{});closed=true;return Json::object();}
        if(cmd=="reset") {
            accept(request,{"args","seed"});
            reset(request.value("args",options.args),request.contains("seed")?
                count(request.at("seed"),0,UINT32_MAX):options.seed);
            return {{"state",current->app.state.read()}};
        }
        if(cmd=="replay") {
            accept(request,{"path"});
            auto tape=InputTape::load(fileIn(options.directory,request.at("path"),".tape"));
            const auto info=tape.info();
            reset(info.args,info.seed,std::move(tape));
            return {{"state",current->app.state.read()}};
        }
        if(cmd=="compare") {
            accept(request,{"a","b","diff","tolerance","view"});
            const int tolerance=int(count(request.value("tolerance",Json(0)),0,255));
            const auto view=request.value("view",std::string("panels"));
            if(view!="panels" && view!="marked") throw std::invalid_argument("view is \"panels\" or \"marked\"");
            const auto a=Sprite::load(fileIn(options.directory,request.at("a"),".png"));
            const auto b=Sprite::load(fileIn(options.directory,request.at("b"),".png"));
            Json result=compareImages(a,b,tolerance);
            if(request.contains("diff")) {
                const auto path=fileIn(options.directory,request.at("diff"),".png");
                for(const char* source:{"a","b"})
                    if(fs::exists(path) && fs::equivalent(path,fileIn(options.directory,request.at(source),".png")))
                        throw std::invalid_argument("diff would replace one of the pictures it compares");
                const auto image=diffImage(a,b,tolerance,view=="panels");
                image.save(path);
                result["diff"]={{"path",request.at("diff")},{"width",image.w},{"height",image.h},{"view",view}};
            }
            return result;
        }
        auto& s=*current;
        auto& sim=s.simulation;
        auto& game=s.app;
        auto& state=game.state;
        if(cmd=="info") {
            accept(request,{});
            auto info=agentHelp();
            info["app"]=options.app;
            info["fields"]=state.names();
            info["controls"]=keys(game.controls);
            info["parameters"]=keys(game.parameters);
            info["calls"]=keys(game.commands);
            info["notes"]=game.notes;
            info["debugLayers"]=game.debugLayers;
            info["tickRate"]=game.config.timing.tickRate;
            info["seed"]=sim.context().seed;
            info["captureBackend"]=options.capture?options.captureBackend:"canvas";
            info["engine"]=versionString;
            info["maxTicks"]=options.maxTicks;
            info["maxSamples"]=options.maxSamples;
            info["maxEvents"]=options.maxEvents;
            info["maxFrames"]=options.maxFrames;
            info["args"]=s.tape.info().args;
            return info;
        }
        if(cmd=="capture") {
            accept(request,{"path","debug","scale"});
            return {{"capture",capture(request.at("path"),shot(request))}};
        }
        if(cmd=="debug") {
            accept(request,{"layers"});
            if(!game.debug) throw std::invalid_argument("This game registers no debug shapes");
            const auto layers=request.value("layers",Fields{});
            for(const auto& layer:layers) if(!game.debugLayers.contains(layer))
                throw std::invalid_argument("Unknown debug layer: "+layer);
            DebugDraw shapes;
            game.debug(shapes);
            return {{"shapes",shapes.json(layers)},{"layers",game.debugLayers}};
        }
        if(cmd=="save") {
            accept(request,{"path"});
            if(s.modified) throw std::logic_error("Reset before recording again: external changes are not device input");
            const auto file=fileIn(options.directory,request.at("path"),".tape");
            s.tape.save(file);
            return {{"path",request.at("path")},{"ticks",s.tape.size()}};
        }
        if(cmd=="hash") {
            accept(request,{});
            return {{"hashes",hashStrings(state.hashes())}};
        }
        if(cmd=="perf") {
            accept(request,{});
            return {{"performance",performanceReport(s.samples,1000./game.config.timing.tickRate)}};
        }
        if(cmd=="input") {
            accept(request,{"input"});
            s.held=decodeInput(request.at("input"),game);
            return Json::object();
        }
        if(cmd=="set") {
            accept(request,{"name","value"});
            const auto name=request.at("name").get<std::string>();
            if(!game.parameters.contains(name)) throw std::invalid_argument("Unknown parameter: "+name);
            game.parameters.at(name)(request.at("value"));
            s.modified=true;
            return {{"state",state.read()}};
        }
        if(cmd=="call") {
            accept(request,{"name","args"});
            const auto name=request.at("name").get<std::string>();
            if(!game.commands.contains(name)) throw std::invalid_argument("Unknown command: "+name);
            auto result=game.commands.at(name)(request.value("args",Json::object()));
            s.modified=true;
            return {{"result",std::move(result)}};
        }
        const auto fields=request.value("fields",Fields{});
        state.validate(fields);
        if(cmd=="query") {
            accept(request,{"fields"});
            return {{"state",state.read(fields)}};
        }
        const bool measure=cmd=="measure",until=cmd=="until",events=cmd=="events";
        if(!measure && !until && !events && cmd!="step") throw std::invalid_argument("Unknown command: "+cmd);
        if(until) accept(request,{"condition","maxTicks","input","fields","capture","debug","scale","before","after","sheet"});
        else if(events) accept(request,{"condition","ticks","to","input","fields","capture","debug","scale","limit"});
        else accept(request,{"ticks","to","input","fields","capture","debug","scale"});

        // Everything is checked before the first update, so a rejected request changes nothing.
        const auto limit=measure?std::min(options.maxSamples,options.maxTicks):options.maxTicks;
        unsigned n=0;
        if(until) n=count(request.value("maxTicks",Json(std::min(limit,options.maxSamples))),1,limit);
        else if(request.contains("to")) {
            if(request.contains("ticks")) throw std::invalid_argument("Give ticks or to, not both");
            const auto& to=request.at("to");
            if(!to.is_number_integer() || to.get<int64_t>()<0 || to.get<uint64_t>()<=tick() || to.get<uint64_t>()-tick()>limit)
                throw std::invalid_argument("to must be a later tick, at most "+std::to_string(limit)+" ahead");
            n=unsigned(to.get<uint64_t>()-tick());
        } else n=count(request.value("ticks",Json(1)),1,limit);
        std::optional<Condition> condition;
        if(until || events) {
            condition.emplace(request.at("condition").get_ref<const std::string&>());
            state.validate(condition->fields());
        }
        const auto frame=shot(request);
        const bool pictures=request.contains("capture");
        if(pictures) fileIn(options.directory,request.at("capture"),".png");
        else if(frame.debug || frame.scale>1) throw std::invalid_argument("debug and scale need capture");
        const unsigned before=until?count(request.value("before",Json(0)),0,options.maxFrames-1):0;
        const unsigned after=until?count(request.value("after",Json(0)),0,options.maxFrames-1):0;
        if(before+after+1>options.maxFrames)
            throw std::invalid_argument("At most "+std::to_string(options.maxFrames)+" frames in one request");
        if((before || after) && !pictures) throw std::invalid_argument("before and after need capture");
        if(request.contains("sheet") && !before && !after) throw std::invalid_argument("sheet needs before or after");
        // Frames carry the number of their update. The longest name is checked now.
        if(before || after || (events && pictures)) fileIn(options.directory,numbered(request.at("capture"),tick()+n+after),".png");
        if(request.contains("sheet")) {
            fileIn(options.directory,request.at("sheet"),".png");
            if(numberedFrom(request.at("sheet"),request.at("capture")))
                throw std::invalid_argument("sheet would replace a frame; give it another name");
            // One picture of the present state gives the size of every frame.
            const auto probe=picture(frame);
            contactSheetSize({probe.w,probe.h},int(before+after+1));
        }
        if(before && s.modified)
            throw std::logic_error("Send reset first: frames before the match are replayed from the tape, "
                                   "and set or call changed this session outside its input");
        if(before && tick()+n>options.maxTicks)
            throw std::length_error("before replays this session from its start, which is limited to "+
                                    std::to_string(options.maxTicks)+" updates. Send reset first");
        const unsigned most=events?count(request.value("limit",Json(std::min(options.maxEvents,64u))),1,
                                         pictures?std::min(options.maxEvents,options.maxFrames):options.maxEvents):0;
        if(sim.finished()) throw std::logic_error("Game stopped; send reset");
        Input input=request.contains("input")?decodeInput(request.at("input"),game):s.held;
        Json last;
        if(condition) {
            // Reports a misspelt member now, instead of after the updates.
            last=state.read(condition->fields());
            condition->test(last,&last);
        }

        Json samples=Json::array(),found=Json::array();
        const auto start=tick();
        uint64_t matches=0;
        bool matched=false;
        for(unsigned i=0;i<n && !sim.finished();++i) {
            advance(input);
            if(measure) samples.push_back(sample(fields));
            if(!condition) continue;
            auto now=state.read(condition->fields());
            const bool hit=condition->test(now,&last);
            last=std::move(now);
            if(!hit) continue;
            ++matches;
            if(until) {matched=true;break;}
            if(found.size()<most) {
                auto event=sample(fields);
                if(pictures) event["capture"]=capture(numbered(request.at("capture"),tick()),frame);
                found.push_back(std::move(event));
            }
        }
        Json response={{"advanced",tick()-start}};
        if(measure) response["samples"]=std::move(samples);
        if(events) {
            response["events"]=std::move(found);
            response["matches"]=matches;
            response["truncated"]=matches>response.at("events").size();
        }
        if(until) {
            response["matched"]=matched;
            // The state of the matching update. "state" is read after the frames that follow it.
            if(matched) response["match"]=sample(fields);
        }
        if(until && matched && pictures && (before || after)) {
            const auto at=tick();
            std::vector<Sprite> cells;
            Fields captions;
            Json frames=Json::array();
            auto take=[&](int64_t offset) {
                auto image=picture(frame);
                auto info=save(image,numbered(request.at("capture"),tick()),frame);
                info["offset"]=offset;
                if(!offset) response["capture"]=info;
                frames.push_back(std::move(info));
                if(request.contains("sheet")) {
                    captions.push_back((offset>0?"+":"")+std::to_string(offset)+" TICK "+std::to_string(tick()));
                    cells.push_back(std::move(image));
                }
            };
            if(before) {
                // Play the recording again and stop early. A deterministic game
                // arrives at the same match, which the hashes confirm.
                const auto expected=state.hashes();
                auto tape=s.tape;
                const auto info=tape.info();
                const auto first=at>before?at-before:0;
                // The first pass stays alive until the second has proved to be the same run.
                auto original=reset(info.args,info.seed,std::move(tape),first);
                try {
                    current->held=original->held;
                    current->samples=original->samples;
                    Input none;
                    for(auto now=first;now<at;++now) {
                        take(int64_t(now)-int64_t(at));
                        if(current->simulation.step(1,none)!=1) throw std::runtime_error("Game quit during the second pass");
                    }
                    if(current->app.state.hashes()!=expected)
                        throw std::runtime_error("The second pass did not reach the same state. "
                                                 "This game is not deterministic; capture without before");
                } catch(...) {
                    current=std::move(original);
                    throw;
                }
            }
            take(0);
            for(unsigned i=1;i<=after && !current->simulation.finished();++i) {
                advance(input);
                take(i);
            }
            response["frames"]=std::move(frames);
            if(request.contains("sheet")) {
                const auto sheet=contactSheet(cells,captions);
                sheet.save(fileIn(options.directory,request.at("sheet"),".png"));
                response["sheet"]={{"path",request.at("sheet")},{"width",sheet.w},{"height",sheet.h},{"frames",cells.size()}};
            }
            response["advanced"]=tick()-start;
        } else if(pictures && !events && (!until || matched)) {
            response["capture"]=capture(request.at("capture"),frame);
        }
        response["state"]=current->app.state.read(fields);
        response["stopped"]=current->simulation.finished();
        return response;
    }
};

Agent::Agent(AgentFactory factory,AgentOptions options):p_(std::make_unique<Impl>(std::move(factory),std::move(options))) {}
Agent::~Agent()=default;
bool Agent::closed() const {return p_->closed;}
Json Agent::request(const Json& command) {
    Json result;
    try {
        if(!command.is_object()) throw std::invalid_argument("Expected an object");
        if(command.contains("id") && !command.at("id").is_primitive()) throw std::invalid_argument("Invalid request id");
        result=p_->dispatch(command);
        result["ok"]=true;
    } catch(const std::exception& e) {result=error(e.what());}
    result["tick"]=p_->tick();
    result["t"]=Impl::index(p_->tick());
    if(command.contains("id") && command.at("id").is_primitive()) result["id"]=command.at("id");
    return result;
}
int Agent::serve(std::istream& in,std::ostream& out) {
    std::string line;
    while(!closed()) {
        Json result;
        try {
            if(!detail::readLine(in,line,1024*1024)) break;
            result=request(detail::parseObject(line));
        } catch(const std::exception& e) {
            if(in.bad()) return 1;
            result=error(e.what());
            result["tick"]=p_->tick();
            result["t"]=Impl::index(p_->tick());
        }
        out<<result.dump(-1,' ',false,Json::error_handler_t::replace)<<'\n'<<std::flush;
        if(!out) return 1;
    }
    return 0;
}
} // namespace px
