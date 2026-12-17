#include <pixelux/actions.hpp>
#include <pixelux/data.hpp>

namespace px {
namespace {
struct Named {std::string_view name;int code;};
constexpr Named keyNames[]={
    {"Space",32},{"Minus",45},{"Plus",61},
    {"Num0",48},{"Num1",49},{"Num2",50},{"Num3",51},{"Num4",52},{"Num5",53},{"Num6",54},{"Num7",55},{"Num8",56},{"Num9",57},
    {"Escape",256},{"Enter",257},{"Tab",258},{"Backspace",259},{"Insert",260},{"Delete",261},
    {"Right",262},{"Left",263},{"Down",264},{"Up",265},{"PageUp",266},{"PageDown",267},{"Home",268},{"End",269},
    {"F1",290},{"F2",291},{"F3",292},{"F4",293},{"F5",294},{"F6",295},{"F7",296},{"F8",297},{"F9",298},{"F10",299},
    {"F11",300},{"F12",301},{"Shift",340},{"Control",341},{"Alt",342},{"Super",343},
    {"RightShift",344},{"RightControl",345},{"RightAlt",346},{"RightSuper",347}};
static_assert(int(Key::End)==269 && int(Key::F12)==301 && int(Key::RightSuper)==347 && int(Key::Num9)==57);
constexpr Named mouseNames[]={{"Left",0},{"Right",1},{"Middle",2}};
constexpr Named padNames[]={{"A",0},{"B",1},{"X",2},{"Y",3},{"LB",4},{"RB",5},{"Back",6},{"Start",7},{"Guide",8},
    {"LeftStick",9},{"RightStick",10},{"Up",11},{"Right",12},{"Down",13},{"Left",14}};
static_assert(int(PadButton::Left)==14);
bool sameName(std::string_view a,std::string_view b) {
    const auto lower=[](char c) {return c>='A' && c<='Z'?char(c+32):c;};
    return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[&](char x,char y){return lower(x)==lower(y);});
}
int find(std::span<const Named> names,std::string_view name) {
    for(const auto& n:names) if(sameName(n.name,name)) return n.code;
    return -1;
}
} // namespace
int keyCode(std::string_view name) {
    if(name.size()==1) {
        const char c=name[0];
        if(c>='a' && c<='z') return c-32;
        if(c>='A' && c<='Z') return c;
    }
    return find(keyNames,name);
}
int mouseCode(std::string_view name) {return find(mouseNames,name);}
int padCode(std::string_view name) {return find(padNames,name);}
std::string_view keyName(int code) {
    static constexpr std::string_view letters="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if(code>='A' && code<='Z') return letters.substr(size_t(code-'A'),1);
    for(const auto& n:keyNames) if(n.code==code) return n.name;
    return {};
}
std::optional<Binding> captureBinding(const Input& in,const Input& previous,float threshold) {
    if(!(threshold>0 && threshold<=1)) throw std::invalid_argument("Invalid capture threshold");
    auto key=[&](int code) {return in.edge[code] || (in.held[code]&&!previous.held[code]);};
    int modifier=-1;
    for(int i=int(Key::Shift);i<=int(Key::RightSuper);++i) if(in.held[i]) {modifier=i;break;}
    for(int i=0;i<512;++i) if(key(i) && !(i>=int(Key::Shift)&&i<=int(Key::RightSuper))) {
        auto b=Binding::key(Key(i));b.modifier=modifier;return b;
    }
    for(int i=0;i<8;++i) if(in.clicks[i] || (i==0 && in.clicked)) {
        auto b=Binding::mouse(i);b.modifier=modifier;return b;
    }
    if(in.scroll!=0) return Binding::wheel(std::copysign(1.f,in.scroll));
    for(int i=0;i<4;++i) if(in.pads[i].connected) {
        auto& p=in.pads[i];
        for(int j=0;j<15;++j) if(p.edge[j]) return Binding::button(PadButton(j),i);
        for(int j=0;j<6;++j) if(std::abs(p.axes[j])>=threshold && std::abs(previous.pads[i].axes[j])<threshold)
            return Binding::axis(PadAxis(j),i,std::copysign(1.f,p.axes[j]));
    }
    return std::nullopt;
}
Vec2 radialStick(Vec2 v,float deadZone,float exponent) {
    if(!(deadZone>=0&&deadZone<1&&exponent>0&&std::isfinite(exponent)&&std::isfinite(length(v))))
        throw std::invalid_argument("Invalid stick response");
    float size=length(v);
    if(size<=deadZone) return {};
    return (v/size)*std::pow((std::min(1.f,size)-deadZone)/(1-deadZone),exponent);
}
void ActionMap::bind(std::string name,std::vector<Binding> bindings,float threshold) {
    if(name.empty() || !(threshold>0 && threshold<=1)) throw std::invalid_argument("Invalid action");
    for(auto b:bindings) {
        int limit=0;
        switch(b.kind) {
        case Binding::Kind::Keyboard: limit=512; break;
        case Binding::Kind::Mouse: limit=8; break;
        case Binding::Kind::Pad: limit=15; break;
        case Binding::Kind::Axis: limit=6; break;
        case Binding::Kind::Wheel: limit=1; break;
        }
        if(b.code<0 || b.code>=limit || b.player<0 || b.player>=4 || b.modifier< -1 || b.modifier>=512 ||
           !(b.deadZone>=0 && b.deadZone<1) || !std::isfinite(b.scale))
            throw std::invalid_argument("Invalid input binding");
    }
    entries_.insert_or_assign(std::move(name),Entry{std::move(bindings),{},threshold});
}
void ActionMap::unbind(std::string_view name) {
    auto it=entries_.find(name);
    if(it!=entries_.end()) entries_.erase(it);
}
void ActionMap::update(const Input& in) {
    for(auto& [name,e]:entries_) {
        float sum=0;
        bool tap=false;
        for(auto b:e.bindings) {
            if(b.modifier>=0 && !in.held[b.modifier]) continue;
            float value=0;
            bool edge=false;
            auto& pad=in.pads[b.player];
            switch(b.kind) {
            case Binding::Kind::Keyboard: value=in.held[b.code]; edge=in.edge[b.code]; break;
            case Binding::Kind::Mouse:
                value=b.code?in.buttons[b.code]:in.mouseDown;
                edge=b.code?in.clicks[b.code]:in.clicked;
                break;
            case Binding::Kind::Pad:
                value=pad.connected && pad.held[b.code];
                edge=pad.connected && pad.edge[b.code];
                break;
            case Binding::Kind::Axis:
                if(pad.connected) {
                    float a=pad.axes[b.code];
                    value=std::copysign(std::max(0.f,std::abs(a)-b.deadZone)/(1-b.deadZone),a);
                }
                break;
            case Binding::Kind::Wheel: value=in.scroll; edge=value!=0; break;
            }
            sum+=value*b.scale;
            tap|=edge && (value==0 || b.kind==Binding::Kind::Wheel) && std::abs(b.scale)>=e.threshold;
        }
        auto& state=e.action;
        bool active=std::abs(sum)>=e.threshold;
        state={std::clamp(sum,-1.f,1.f),active,(!state.down && active)||tap,(state.down||tap)&&!active};
    }
}
Action ActionMap::operator[](std::string_view name) const {
    auto it=entries_.find(name);
    return it==entries_.end()?Action{}:it->second.action;
}
Vec2 ActionMap::vector(std::string_view x,std::string_view y) const {
    Vec2 v{(*this)[x].value,(*this)[y].value};
    return v/std::max(1.f,length(v));
}
std::span<const Binding> ActionMap::bindings(std::string_view name) const {
    auto it=entries_.find(name);
    return it==entries_.end()?std::span<const Binding>{}:it->second.bindings;
}
void ActionMap::save(const std::filesystem::path& path) const {
    Json config=Json::object();
    for(auto& [name,entry]:entries_) {
        Json bindings=Json::array();
        for(auto b:entry.bindings)
            bindings.push_back({int(b.kind),b.code,b.scale,b.player,b.deadZone,b.modifier});
        config[name]={{"bindings",bindings},{"threshold",entry.threshold}};
    }
    writeJson(path,config);
}
void ActionMap::load(const std::filesystem::path& path) {
    auto config=readJson(path);
    if(!config.is_object()) throw std::invalid_argument("Expected input settings object");
    ActionMap result;
    for(auto& [name,data]:config.items()) {
        std::vector<Binding> bindings;
        if(!data.at("bindings").is_array()) throw std::invalid_argument("Expected bindings array");
        for(auto& b:data.at("bindings"))
            bindings.push_back({Binding::Kind(b.at(0).get<int>()),b.at(1),b.at(2),b.at(3),b.at(4),
                                b.size()>=6?b.at(5).get<int>():-1});
        result.bind(name,std::move(bindings),data.at("threshold"));
    }
    entries_.swap(result.entries_);
}
void PressBuffer::update(Action action,float dt,float window) {
    if(!(dt>=0 && std::isfinite(dt) && window>=0 && std::isfinite(window)))
        throw std::invalid_argument("Invalid input timing");
    pressed_=action.pressed;down_=action.down;
    prior_=pressed_?0:held_;
    held_=down_?prior_+dt:0;
    remaining_=pressed_?window:std::max(0.f,remaining_-dt);
}
bool PressBuffer::consume() {
    bool pending=pressed_||remaining_>0;pressed_=false;remaining_=0;return pending;
}
bool PressBuffer::repeat(float delay,float interval) const {
    if(!(delay>=0 && interval>0 && std::isfinite(delay) && std::isfinite(interval)))
        throw std::invalid_argument("Invalid repeat timing");
    return pressed_ || (down_ && held_>=delay && (prior_<delay ||
        std::floor((held_-delay)/interval)>std::floor((prior_-delay)/interval)));
}
ActionTape::ActionTape(uint32_t seed,float step):seed_(seed),step_(step) {
    if(!(step>0&&step<=1)) throw std::invalid_argument("Invalid recording interval");
}
void ActionTape::record(const ActionMap& map,float updateStep) {
    if(updateStep!=step_) throw std::invalid_argument("Action tape tick does not match update step");
    record(map);
}
void ActionTape::record(const ActionMap& map) {
    if(size()==SIZE_MAX) throw std::length_error("Action tape is full");
    if(map.entries_.empty() || map.entries_.size()>512) throw std::invalid_argument("Invalid recording channels");
    if(names_.empty()) for(auto& entry:map.entries_) names_.push_back(entry.first);
    if(map.entries_.size()!=names_.size()) throw std::invalid_argument("Action channels changed");
    size_t index=0;
    bool same=!runs_.empty();
    for(auto& [name,entry]:map.entries_) {
        if(name!=names_[index]) throw std::invalid_argument("Action channels changed");
        if(same && runs_.back().actions[index]!=entry.action) same=false;
        ++index;
    }
    if(same) {++runs_.back().end;return;}
    Run next{size()+1,{}};
    next.actions.reserve(names_.size());
    for(auto& e:map.entries_) next.actions.push_back(e.second.action);
    runs_.push_back(std::move(next));
}
void ActionTape::apply(size_t tick,ActionMap& map) const {
    if(tick>=size()) throw std::out_of_range("Playback tick outside tape");
    auto run=std::upper_bound(runs_.begin(),runs_.end(),tick,[](size_t t,const Run& r){return t<r.end;});
    for(auto& e:map.entries_) e.second.action={};
    for(size_t i=0;i<names_.size();++i)
        map.entries_.try_emplace(names_[i],ActionMap::Entry{{},{},.5f}).first->second.action=run->actions[i];
}
namespace {
double sourceRate(float step) {
    double hz=1./double(step);
    auto rounded=std::round(hz);
    return float(1./rounded)==step?rounded:hz;
}
}
double ActionTape::duration() const {return double(size())/sourceRate(step_);}
bool ActionTape::applyAtTick(uint64_t tick,unsigned tickRate,ActionMap& map) const {
    if(tickRate==0) throw std::invalid_argument("Zero playback rate");
    for(auto& e:map.entries_) e.second.action={};
    auto rate=sourceRate(step_);
    auto start=double(tick)*rate/tickRate;
    if(start>=double(size())) return false;
    auto end=(double(tick)+1.)*rate/tickRate;
    size_t first=size_t(std::ceil(start));
    size_t last=end>=double(size())?size():size_t(std::ceil(end));
    if(last==0) return false;
    if(first>=last) {
        apply(last-1,map);
        for(auto& e:map.entries_) e.second.action.pressed=e.second.action.released=false;
        return true;
    }
    auto run=std::upper_bound(runs_.begin(),runs_.end(),first,[](size_t t,const Run& r){return t<r.end;});
    for(;;++run) {
        for(size_t i=0;i<names_.size();++i) {
            auto& dst=map.entries_.try_emplace(names_[i],ActionMap::Entry{{},{},.5f}).first->second.action;
            auto v=run->actions[i];
            dst={v.value,v.down,dst.pressed||v.pressed,dst.released||v.released};
        }
        if(run->end>=last) break;
    }
    return true;
}
void ActionTape::save(const std::filesystem::path& file) const {
    Json rows=Json::array();
    for(auto& r:runs_) {
        Json values=Json::array();
        for(auto a:r.actions) {
            values.push_back(a.value);
            values.push_back(int(a.down)+2*int(a.pressed)+4*int(a.released));
        }
        rows.push_back({r.end,std::move(values)});
    }
    SaveFile{}.save(file,{{"seed",seed_},{"step",step_},{"names",names_},{"runs",std::move(rows)}});
}
ActionTape ActionTape::load(const std::filesystem::path& file) {
    auto j=SaveFile{}.load(file);
    if(!j.at("seed").is_number_unsigned() || j.at("seed").get<uint64_t>()>UINT32_MAX ||
       !j.at("step").is_number()) throw std::invalid_argument("Invalid recording header");
    ActionTape result(j.at("seed"),j.at("step"));
    result.names_=j.at("names").get<std::vector<std::string>>();
    auto& names=result.names_;
    if(!j.at("runs").is_array() || names.size()>512 || (!names.empty() && names.front().empty()) ||
       !std::is_sorted(names.begin(),names.end()) || std::adjacent_find(names.begin(),names.end())!=names.end())
        throw std::invalid_argument("Invalid recording channels");
    for(auto& r:j.at("runs")) {
        // Playback converts adjacent ticks to double precision. Reject a
        // position that cannot be represented exactly before narrowing it.
        if(!r.is_array() || r.size()!=2 || !r.at(0).is_number_unsigned() ||
           r.at(0).get<uint64_t>()>std::min<uint64_t>(SIZE_MAX,(uint64_t(1)<<53)-1))
            throw std::invalid_argument("Invalid recording position");
        Run row{r.at(0).get<size_t>(),{}};
        auto& v=r.at(1);
        if(row.end<=result.size() || !v.is_array() ||
           v.size()!=2*names.size() || names.empty()) throw std::invalid_argument("Invalid recording run");
        for(size_t i=0;i<v.size();i+=2) {
            if(!v.at(i).is_number() || !v.at(i+1).is_number_unsigned() || v.at(i+1).get<uint64_t>()>7)
                throw std::invalid_argument("Invalid recorded input");
            float x=v.at(i);int bits=v.at(i+1);
            if(!(std::abs(x)<=1)) throw std::invalid_argument("Invalid recorded input");
            row.actions.push_back({x,bool(bits&1),bool(bits&2),bool(bits&4)});
        }
        result.runs_.push_back(std::move(row));
    }
    return result;
}
} // namespace px
