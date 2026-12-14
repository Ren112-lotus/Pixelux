#include <pixelux/ecs.hpp>
#include <atomic>

namespace px {
Affine Affine::inverse() const {
    float det=x.x*y.y-x.y*y.x;
    if(!std::isfinite(det) || std::abs(det)<1e-10f) throw std::domain_error("Singular transform");
    Affine m{{y.y/det,-x.y/det},{-y.x/det,x.x/det},{}};
    m.origin=m.vector(origin)*-1;
    return m;
}
Affine Transform::matrix() const {
    float c=std::cos(rotation),s=std::sin(rotation);
    return {{scale.x*c,scale.x*s},{-scale.y*s,scale.y*c},position};
}

World::World() {
    static std::atomic_uint64_t next{1};
    owner_=next.fetch_add(1,std::memory_order_relaxed);
}
void World::writable() const {
    if(readers_) throw std::logic_error("Use World::defer for structural changes during each()");
}
bool World::alive(Entity e) const {
    return e.owner==owner_ && e.index<slots_.size() && slots_[e.index].live &&
           slots_[e.index].generation==e.generation;
}
void World::check(Entity e) const {
    if(!alive(e)) throw std::out_of_range("Entity belongs to a different world or has expired");
}
Entity World::create(std::string name,Transform local,Entity ancestor) {
    writable();
    if(ancestor) check(ancestor);
    uint32_t i;
    if(free_.empty()) {
        if(slots_.size()>=UINT32_MAX) throw std::length_error("Entity limit");
        i=uint32_t(slots_.size());
        slots_.emplace_back();
    } else {
        i=free_.back();
        free_.pop_back();
    }
    auto& s=slots_[i];
    Entity e{i,s.generation,owner_};
    s.name=std::move(name);
    s.live=true;
    try {
        add<Transform>(e,local);
        if(ancestor) {
            slots_[ancestor.index].children.push_back(e);
            s.parent=ancestor;
        }
    } catch(...) {
        if(auto* p=pool<Transform>()) p->erase(e);
        s.live=false;
        free_.push_back(i);
        throw;
    }
    return e;
}
bool World::destroy(Entity e) {
    writable();
    if(!alive(e)) return false;
    std::vector<Entity> subtree{e};
    for(size_t i=0;i<subtree.size();++i) {
        auto& children=slots_[subtree[i].index].children;
        subtree.insert(subtree.end(),children.begin(),children.end());
    }
    auto ancestor=parent(e);
    if(ancestor) std::erase(slots_[ancestor.index].children,e);
    for(auto i=subtree.rbegin();i!=subtree.rend();++i) {
        auto& s=slots_[i->index];
        for(auto& [_,p]:pools_) if(p) p->erase(*i);
        s.children.clear();
        s.live=false;
        s.parent={};
        s.name.clear();
        if(++s.generation==0) ++s.generation;
        free_.push_back(i->index);
    }
    return true;
}
std::string_view World::name(Entity e) const { check(e); return slots_[e.index].name; }
Entity World::named(std::string_view name) const {
    for(uint32_t i=0;i<slots_.size();++i) {
        auto& s=slots_[i];
        if(s.live && s.name==name) return {i,s.generation,owner_};
    }
    return {};
}
Entity World::parent(Entity e) const { check(e); return slots_[e.index].parent; }
void World::parent(Entity e,Entity next) {
    writable();
    check(e);
    if(next) check(next);
    auto& old=slots_[e.index].parent;
    if(old==next) return;
    for(auto p=next;p;p=parent(p)) if(p==e) throw std::logic_error("Parent cycle");
    if(next) slots_[next.index].children.push_back(e);
    if(old) std::erase(slots_[old.index].children,e);
    old=next;
}
std::span<const Entity> World::children(Entity e) const { check(e); return slots_[e.index].children; }
Affine World::matrix(Entity e) const {
    check(e);
    auto& transforms=*pool<Transform>();
    Affine result;
    for(;e;e=slots_[e.index].parent) result=transforms.find(e)->matrix()*result;
    return result;
}
std::vector<Entity> World::roots() const {
    std::vector<Entity> out;
    for(uint32_t i=0;i<slots_.size();++i) {
        auto& s=slots_[i];
        if(s.live && !s.parent) out.push_back({i,s.generation,owner_});
    }
    return out;
}
void World::shiftOrigin(Vec2 delta) {
    if(!std::isfinite(delta.x) || !std::isfinite(delta.y))
        throw std::invalid_argument("Non-finite world offset");
    each<Transform>([&](Entity e,Transform& t) {
        if(!slots_[e.index].parent) t.position=t.position-delta;
    });
}
void World::defer(std::function<void(World&)> action) {
    if(!action) throw std::invalid_argument("Empty command");
    commands_.push_back(std::move(action));
}
void World::flush() {
    writable();
    auto commands=std::exchange(commands_,{});
    for(auto& cmd:commands) cmd(*this);
}
void Systems::add(std::string name,Update update,int phase) {
    if(running_) throw std::logic_error("Cannot install a system during update");
    if(!update || name.empty()) throw std::invalid_argument("Missing system");
    for(auto& e:entries_) if(e.name==name) throw std::invalid_argument("Duplicate system: "+name);
    auto where=std::find_if(entries_.begin(),entries_.end(),[&](auto& e){return e.phase>phase;});
    entries_.insert(where,Entry{std::move(name),std::move(update),phase});
}
void Systems::enable(std::string_view name,bool enabled) {
    for(auto& entry:entries_) if(entry.name==name) { entry.enabled=enabled; return; }
    throw std::out_of_range("Unknown system");
}
void Systems::run(World& world,float seconds) {
    if(running_) throw std::logic_error("Recursive system update");
    if(!std::isfinite(seconds) || seconds<0) throw std::invalid_argument("Invalid timestep");
    struct Reset { bool& running; ~Reset(){running=false;} } reset{running_};
    running_=true;
    for(auto& entry:entries_) if(entry.enabled) {
        entry.update(world,seconds);
        world.flush();
    }
    world.events.dispatch();
    world.flush();
}
} // namespace px
