#include <pixelux/input.hpp>
#include <pixelux/data.hpp>

namespace px {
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
        if(b.code<0 || b.code>=limit || b.player<0 || b.player>=4 ||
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
            bindings.push_back({int(b.kind),b.code,b.scale,b.player,b.deadZone});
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
            bindings.push_back({Binding::Kind(b.at(0).get<int>()),b.at(1),b.at(2),b.at(3),b.at(4)});
        result.bind(name,std::move(bindings),data.at("threshold"));
    }
    entries_.swap(result.entries_);
}
} // namespace px
