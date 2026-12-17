#include <pixelux/tape.hpp>
#include "input_codec.hpp"
#include "json_line.hpp"
#include <limits>
#include <algorithm>
#include <bit>
#include <fstream>
#include <set>

namespace px {
namespace {
constexpr std::string_view magic="pixelux-input-tape";
// The original format remains writable for sessions without v2 features.
constexpr int formatVersion=2;
constexpr uint64_t maxTicks=(uint64_t(1)<<53)-1;

bool bits(float a,float b) {return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
template<size_t N> std::vector<uint16_t> listOf(const std::array<bool,N>& flags) {
    std::vector<uint16_t> list;
    for(size_t i=0;i<N;++i) if(flags[i]) list.push_back(uint16_t(i));
    return list;
}
template<size_t N> unsigned maskOf(const std::array<bool,N>& flags) {
    unsigned mask=0;
    for(size_t i=0;i<N;++i) mask|=unsigned(flags[i])<<i;
    return mask;
}
template<size_t N> void spread(const std::vector<uint16_t>& list,std::array<bool,N>& flags) {
    flags.fill(false);
    for(auto i:list) flags[i]=true;
}
template<size_t N> void spread(unsigned mask,std::array<bool,N>& flags) {
    for(size_t i=0;i<N;++i) flags[i]=(mask>>i)&1;
}
Json indices(unsigned mask) {
    Json list=Json::array();
    for(unsigned i=0;mask>>i;++i) if((mask>>i)&1) list.push_back(i);
    return list;
}
[[noreturn]] void reject(size_t line,const std::string& why) {
    throw std::invalid_argument("Input tape line "+std::to_string(line)+": "+why);
}
// Accepts indices in any order. A repeated index is always a typing mistake.
std::vector<uint16_t> readList(const Json& value,unsigned limit,size_t line,const char* name) {
    if(!value.is_array()) reject(line,std::string(name)+" must be an array");
    std::vector<uint16_t> list;
    for(auto& item:value) {
        if(!item.is_number_integer() || item.get<uint64_t>()>=limit)
            reject(line,std::string(name)+" has an index outside 0.."+std::to_string(limit-1));
        list.push_back(item.get<uint16_t>());
    }
    std::sort(list.begin(),list.end());
    if(std::adjacent_find(list.begin(),list.end())!=list.end()) reject(line,std::string(name)+" repeats an index");
    return list;
}
unsigned readMask(const Json& value,unsigned limit,size_t line,const char* name) {
    unsigned mask=0;
    for(auto i:readList(value,limit,line,name)) mask|=1u<<i;
    return mask;
}
float readFloat(const Json& value,size_t line,const char* name) {
    if(!value.is_number()) reject(line,std::string(name)+" must be a number");
    const float f=value.get<float>();
    if(!std::isfinite(f)) reject(line,std::string(name)+" must be finite");
    return f;
}
int coordinate(const Json& j,size_t line) {
    if(!j.is_number_integer() || (j.is_number_unsigned()?j.get<uint64_t>()>uint64_t(INT32_MAX):
        j.get<int64_t>()<INT32_MIN || j.get<int64_t>()>INT32_MAX)) reject(line,"pixel coordinate out of range");
    return j.get<int>();
}
Size dimensions(const Json& value,size_t line) {
    if(!value.is_array() || value.size()!=2) reject(line,"resolution must be [w, h]");
    Size result{coordinate(value.at(0),line),coordinate(value.at(1),line)};
    if(result!=Size{} && !validResolution(result)) reject(line,"invalid resolution");
    return result;
}
bool readFlag(const Json& value,size_t line,const char* name) {
    if(!value.is_boolean()) reject(line,std::string(name)+" must be true or false");
    return value.get<bool>();
}
} // namespace

bool InputTape::State::same(const State& o) const {
    if(info.resolution!=o.info.resolution || info.sceneLoad!=o.info.sceneLoad || held!=o.held || edge!=o.edge || repeat!=o.repeat || mouse.x!=o.mouse.x || mouse.y!=o.mouse.y ||
       !bits(cursor.x,o.cursor.x) || !bits(cursor.y,o.cursor.y) || !bits(scroll,o.scroll) ||
       buttons!=o.buttons || clicks!=o.clicks || mouseDown!=o.mouseDown || clicked!=o.clicked ||
       inside!=o.inside || cancelled!=o.cancelled || typed!=o.typed || pads.size()!=o.pads.size()) return false;
    for(size_t i=0;i<pads.size();++i) {
        const auto& a=pads[i];
        const auto& b=o.pads[i];
        if(a.slot!=b.slot || a.held!=b.held || a.edge!=b.edge) return false;
        for(size_t j=0;j<a.axes.size();++j) if(!bits(a.axes[j],b.axes[j])) return false;
    }
    return true;
}

InputTape::InputTape(TapeInfo info):info_(std::move(info)) {
    if(info_.tickRate<1 || info_.tickRate>1000) throw std::invalid_argument("Invalid input tape rate");
}
void InputTape::append(State&& state,uint64_t count) {
    if(count>maxTicks-size()) throw std::length_error("Input tape is full");
    if(!runs_.empty() && runs_.back().state.same(state)) runs_.back().end+=count;
    else runs_.push_back({size()+count,std::move(state)});
}
void InputTape::record(const Input& in,Size resolution) {
    if(resolution!=Size{} && !validResolution(resolution)) throw std::invalid_argument("Invalid input resolution");
    if(!std::isfinite(in.scroll) || !std::isfinite(in.cursor.x) || !std::isfinite(in.cursor.y))
        throw std::invalid_argument("Non-finite pointer input");
    for(auto c:in.typed) if(c>0x10ffff || (c>=0xd800 && c<=0xdfff))
        throw std::invalid_argument("Invalid Unicode input");
    State s;
    if(resolution!=Size{} && resolution!=(size()?previousResolution_:info_.resolution))
        s.info.resolution=resolution;
    previousResolution_=resolution;
    s.held=listOf(in.held);
    s.edge=listOf(in.edge);
    s.repeat=listOf(in.repeat);
    s.mouse=in.mouse;
    s.cursor=in.cursor;
    s.scroll=in.scroll;
    s.buttons=uint8_t(maskOf(in.buttons));
    s.clicks=uint8_t(maskOf(in.clicks));
    s.mouseDown=in.mouseDown;
    s.clicked=in.clicked;
    s.inside=in.inside;
    s.cancelled=in.cancelled;
    s.typed=in.typed;
    for(size_t i=0;i<in.pads.size();++i) {
        const auto& pad=in.pads[i];
        if(!pad.connected) continue;
        for(float a:pad.axes) if(!std::isfinite(a)) throw std::invalid_argument("Non-finite pad axis");
        s.pads.push_back({uint8_t(i),uint16_t(maskOf(pad.held)),uint16_t(maskOf(pad.edge)),pad.axes});
    }
    append(std::move(s),1);
}
void InputTape::sceneLoad(SceneLoad decision) {
    if(runs_.empty() || decision==SceneLoad::None || runs_.back().state.info.sceneLoad!=SceneLoad::None)
        throw std::logic_error("Expected one load decision after recording input");
    const auto end=size();
    State last=runs_.back().state;
    last.info.sceneLoad=decision;
    if(end-(runs_.size()>1?runs_[runs_.size()-2].end:0)==1) runs_.pop_back();
    else --runs_.back().end;
    append(std::move(last),1);
}
bool InputTape::apply(uint64_t tick,Input& in,TickInfo* info) const {
    if(tick>=size()) return false;
    const auto& s=std::upper_bound(runs_.begin(),runs_.end(),tick,
        [](uint64_t t,const Run& r){return t<r.end;})->state;
    if(info) {
        *info=s.info;
        if(tick==0 && info->resolution==Size{}) info->resolution=info_.resolution;
    }
    spread(s.held,in.held);
    spread(s.edge,in.edge);
    spread(s.repeat,in.repeat);
    in.mouse=s.mouse;
    in.cursor=s.cursor;
    in.scroll=s.scroll;
    spread(s.buttons,in.buttons);
    spread(s.clicks,in.clicks);
    in.mouseDown=s.mouseDown;
    in.clicked=s.clicked;
    in.inside=s.inside;
    in.cancelled=s.cancelled;
    in.typed=s.typed;
    for(auto& pad:in.pads) pad={};
    for(const auto& p:s.pads) {
        auto& pad=in.pads[p.slot];
        pad.connected=true;
        spread(p.held,pad.held);
        spread(p.edge,pad.edge);
        pad.axes=p.axes;
    }
    return true;
}
bool InputTape::operator==(const InputTape& o) const {
    if(info_!=o.info_ || runs_.size()!=o.runs_.size()) return false;
    for(size_t i=0;i<runs_.size();++i)
        if(runs_[i].end!=o.runs_[i].end || !runs_[i].state.same(o.runs_[i].state)) return false;
    return true;
}

void InputTape::save(const std::filesystem::path& file) const {
    std::ofstream out;
    out.exceptions(std::ios::badbit|std::ios::failbit);
    if(file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
    out.open(file,std::ios::binary|std::ios::trunc);
    const bool extended=std::any_of(runs_.begin(),runs_.end(),[](const Run& r) {
        return r.state.info.resolution!=Size{} || r.state.info.sceneLoad!=SceneLoad::None;
    });
    Json head={{"format",std::string(magic)},{"version",extended?formatVersion:1},{"engine",info_.engine},{"app",info_.app},
               {"tickRate",info_.tickRate},{"seed",info_.seed},
               {"resolution",{info_.resolution.w,info_.resolution.h}},{"args",info_.args},{"ticks",size()}};
    out<<head.dump()<<'\n';
    uint64_t start=0;
    for(const auto& run:runs_) {
        const auto& s=run.state;
        Json row=Json::object();
        if(run.end-start>1) row["n"]=run.end-start;
        start=run.end;
        if(s.info.resolution!=Size{}) row["resolution"]={s.info.resolution.w,s.info.resolution.h};
        if(s.info.sceneLoad!=SceneLoad::None) row["scene"]=s.info.sceneLoad==SceneLoad::Commit?"commit":"wait";
        if(!s.held.empty()) row["held"]=s.held;
        if(!s.edge.empty()) row["edge"]=s.edge;
        if(!s.repeat.empty()) row["repeat"]=s.repeat;
        if(s.mouse.x || s.mouse.y) row["mouse"]={s.mouse.x,s.mouse.y};
        if(!bits(s.cursor.x,0) || !bits(s.cursor.y,0)) row["cursor"]={s.cursor.x,s.cursor.y};
        if(!bits(s.scroll,0)) row["scroll"]=s.scroll;
        if(s.buttons) row["buttons"]=indices(s.buttons);
        if(s.clicks) row["clicks"]=indices(s.clicks);
        if(s.mouseDown) row["mouseDown"]=true;
        if(s.clicked) row["clicked"]=true;
        if(s.inside) row["inside"]=true;
        if(s.cancelled) row["cancelled"]=true;
        if(!s.typed.empty()) {
            Json text=Json::array();
            for(auto c:s.typed) text.push_back(uint32_t(c));
            row["typed"]=std::move(text);
        }
        if(!s.pads.empty()) {
            Json pads=Json::array();
            for(const auto& p:s.pads) {
                Json pad={{"slot",p.slot},{"axes",p.axes}};
                if(p.held) pad["held"]=indices(p.held);
                if(p.edge) pad["edge"]=indices(p.edge);
                pads.push_back(std::move(pad));
            }
            row["pads"]=std::move(pads);
        }
        out<<row.dump()<<'\n';
    }
    out.close();
}

InputTape::State detail::InputCodec::parse(const Json& row,size_t line) {
    static const std::set<std::string_view> known{"held","edge","repeat","mouse","cursor","scroll","buttons",
        "clicks","mouseDown","clicked","inside","cancelled","typed","pads"};
    if(!row.is_object()) reject(line,"expected input object");
    for(auto& [key,value]:row.items()) if(!known.contains(key)) reject(line,"unknown member "+key);
    InputTape::State s;
    if(row.contains("held")) s.held=readList(row.at("held"),512,line,"held");
    if(row.contains("edge")) s.edge=readList(row.at("edge"),512,line,"edge");
    if(row.contains("repeat")) s.repeat=readList(row.at("repeat"),512,line,"repeat");
    if(row.contains("mouse")) {
        const auto& p=row.at("mouse");
        if(!p.is_array() || p.size()!=2 || !p.at(0).is_number_integer() || !p.at(1).is_number_integer())
            reject(line,"mouse must be [x, y] in whole pixels");
        s.mouse={coordinate(p.at(0),line),coordinate(p.at(1),line)};
    }
    if(row.contains("cursor")) {
        const auto& p=row.at("cursor");
        if(!p.is_array() || p.size()!=2) reject(line,"cursor must be [x, y]");
        s.cursor={readFloat(p.at(0),line,"cursor"),readFloat(p.at(1),line,"cursor")};
    }
    if(row.contains("scroll")) s.scroll=readFloat(row.at("scroll"),line,"scroll");
    if(row.contains("buttons")) s.buttons=uint8_t(readMask(row.at("buttons"),8,line,"buttons"));
    if(row.contains("clicks")) s.clicks=uint8_t(readMask(row.at("clicks"),8,line,"clicks"));
    if(row.contains("mouseDown")) s.mouseDown=readFlag(row.at("mouseDown"),line,"mouseDown");
    if(row.contains("clicked")) s.clicked=readFlag(row.at("clicked"),line,"clicked");
    if(row.contains("inside")) s.inside=readFlag(row.at("inside"),line,"inside");
    if(row.contains("cancelled")) s.cancelled=readFlag(row.at("cancelled"),line,"cancelled");
    if(row.contains("typed")) {
        const auto& typed=row.at("typed");
        if(!typed.is_array()) reject(line,"typed must be an array of code points");
        for(auto& c:typed) {
            if(!c.is_number_integer() || c.get<uint64_t>()>0x10ffff || (c>=0xd800 && c<=0xdfff)) reject(line,"typed has an invalid code point");
            s.typed.push_back(char32_t(c.get<uint32_t>()));
        }
    }
    if(row.contains("pads")) {
        const auto& pads=row.at("pads");
        if(!pads.is_array() || pads.size()>4) reject(line,"pads must list at most four controllers");
        for(auto& item:pads) {
            if(!item.is_object()) reject(line,"each pad must be an object");
            for(auto& [key,value]:item.items())
                if(key!="slot" && key!="axes" && key!="held" && key!="edge") reject(line,"unknown pad member "+key);
            InputTape::Pad pad;
            if(!item.contains("slot") || !item.at("slot").is_number_integer() || item.at("slot").get<uint64_t>()>3)
                reject(line,"pad slot must be 0..3");
            pad.slot=item.at("slot").get<uint8_t>();
            if(!s.pads.empty() && s.pads.back().slot>=pad.slot) reject(line,"pad slots must ascend");
            if(item.contains("axes")) {
                const auto& axes=item.at("axes");
                if(!axes.is_array() || axes.size()!=pad.axes.size()) reject(line,"pad axes must have six values");
                for(size_t i=0;i<pad.axes.size();++i) pad.axes[i]=readFloat(axes.at(i),line,"pad axes");
            }
            if(item.contains("held")) pad.held=uint16_t(readMask(item.at("held"),15,line,"pad held"));
            if(item.contains("edge")) pad.edge=uint16_t(readMask(item.at("edge"),15,line,"pad edge"));
            s.pads.push_back(pad);
        }
    }
    return s;
}
Input detail::InputCodec::decode(const Json& row) {
    InputTape tape;
    tape.append(parse(row,1),1);
    Input input;
    tape.apply(0,input);
    return input;
}

InputTape InputTape::load(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot open input tape "+file.string());
    std::string text;
    size_t line=0;
    auto parse=[&]() -> Json {
        try {
            return detail::parseObject(text);
        } catch(const std::exception& e) {
            reject(line,e.what());
        }
    };
    auto next=[&] {
        while(detail::readLine(in,text,4*1024*1024)) {
            ++line;
            if(!text.empty() && text.back()=='\r') text.pop_back();
            if(text.find_first_not_of(" \t")!=std::string::npos) return true;
        }
        return false;
    };
    if(!next()) throw std::invalid_argument("Empty input tape "+file.string());
    const auto head=parse();
    if(!head.contains("format") || head.at("format")!=magic) reject(line,"not a Pixelux input tape");
    if(!head.contains("version") || !head.at("version").is_number_unsigned() ||
       (head.at("version")!=1 && head.at("version")!=formatVersion)) reject(line,"unsupported tape version");
    if(!head.contains("tickRate") || !inIntegerRange(head.at("tickRate"),1,1000)) reject(line,"invalid tape rate");
    if(head.contains("seed") && !inIntegerRange(head.at("seed"),0,UINT32_MAX))
        reject(line,"invalid tape seed");
    if(head.contains("ticks") && !head.at("ticks").is_number_unsigned()) reject(line,"invalid tick count");
    TapeInfo info;
    try {
        info.engine=head.value("engine",std::string());
        info.app=head.value("app",std::string());
        info.tickRate=head.at("tickRate").get<unsigned>();
        info.seed=head.value("seed",uint32_t(0));
        if(head.contains("resolution")) info.resolution=dimensions(head.at("resolution"),line);
        if(head.contains("args")) info.args=head.at("args").get<std::vector<std::string>>();
    } catch(const Json::exception& e) {
        reject(line,e.what());
    }
    InputTape tape(std::move(info));
    while(next()) {
        auto row=parse();
        uint64_t count=1;
        if(row.contains("n")) {
            const auto& n=row.at("n");
            if(!n.is_number_unsigned() || n.get<uint64_t>()<1 || n.get<uint64_t>()>maxTicks) reject(line,"n must be a positive tick count");
            count=n.get<uint64_t>();
            row.erase("n");
        }
        TickInfo tick;
        if(head.at("version")==formatVersion) {
            if(row.contains("resolution")) {
                tick.resolution=dimensions(row.at("resolution"),line);
                if(tick.resolution==Size{}) reject(line,"empty tick resolution");
                row.erase("resolution");
            }
            if(row.contains("scene")) {
                if(row.at("scene")=="commit") tick.sceneLoad=SceneLoad::Commit;
                else if(row.at("scene")=="wait") tick.sceneLoad=SceneLoad::Wait;
                else reject(line,"unknown scene decision");
                row.erase("scene");
            }
        }
        auto s=detail::InputCodec::parse(row,line);
        s.info=tick;
        if(tick.resolution!=Size{}) tape.previousResolution_=tick.resolution;
        else if(!tape.size()) tape.previousResolution_=tape.info_.resolution;
        if(count>maxTicks-tape.size()) reject(line,"tape is too long");
        tape.append(std::move(s),count);
    }
    if(in.bad()) throw std::runtime_error("Cannot read input tape");
    if(head.contains("ticks") && head.at("ticks")!=tape.size())
        reject(1,"header says "+head.at("ticks").dump()+" ticks, file has "+std::to_string(tape.size()));
    return tape;
}
} // namespace px
