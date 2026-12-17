#pragma once
#include <pixelux/canvas.hpp>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>

namespace px {

// Affine transforms use pixels and clockwise radians in a Y-down coordinate system.
// Composition is exact even for rotated children under non-uniform scale.
struct Affine {
    Vec2 x{1,0}, y{0,1}, origin{};
    Vec2 vector(Vec2 v) const { return x*v.x+y*v.y; }
    Vec2 point(Vec2 v) const { return vector(v)+origin; }
    Affine operator*(const Affine& b) const { return {vector(b.x),vector(b.y),point(b.origin)}; }
    Affine inverse() const;
};
struct Transform {
    Vec2 position{};
    float rotation=0;
    Vec2 scale{1,1};
    Affine matrix() const;
};
struct Entity {
    uint32_t index=0, generation=0;
    uint64_t owner=0;
    // Stable across otherwise identical worlds. The owner is only a lifetime
    // guard and must never enter a replay hash.
    uint64_t localId() const {return (uint64_t(generation)<<32)|index;}
    explicit operator bool() const { return owner!=0; }
    bool operator==(const Entity&) const = default;
};

// A subscription remains active while its move-only token is held. The token
// may outlive its bus. New subscribers do not run in the current emission.
class Events {
    struct Listener { std::function<void(const void*)> call; };
    using List=std::vector<std::weak_ptr<Listener>>;
    std::unordered_map<std::type_index,List> lists_;
    std::vector<std::function<void(Events&)>> queue_;
public:
    class Connection {
        friend class Events;
        std::shared_ptr<Listener> slot_;
    public:
        Connection()=default;
        Connection(Connection&&)=default;
        Connection& operator=(Connection&&)=default;
        void disconnect() { slot_.reset(); }
        explicit operator bool() const { return bool(slot_); }
    };
    Events()=default;
    Events(const Events&)=delete;
    Events& operator=(const Events&)=delete;
    template<class T,class F> [[nodiscard]] Connection on(F&& fn) {
        Connection c;
        c.slot_=std::make_shared<Listener>();
        c.slot_->call=[f=std::forward<F>(fn)](const void* p) mutable { f(*static_cast<const T*>(p)); };
        auto& list=lists_[typeid(T)];
        std::erase_if(list,[](const auto& l){return l.expired();});
        list.push_back(c.slot_);
        return c;
    }
    template<class T> void send(const T& event) {
        auto it=lists_.find(typeid(T));
        if(it==lists_.end()) return;
        auto copy=it->second;
        for(auto& weak:copy) if(auto p=weak.lock()) p->call(&event);
    }
    template<class T> void post(T value) {
        queue_.emplace_back([e=std::move(value)](Events& bus){ bus.send(e); });
    }
    void dispatch() {
        auto now=std::exchange(queue_,{});
        for(auto& deliver:now) deliver(*this);
    }
    void clearPending() { queue_.clear(); }
};

class World {
    struct Slot {
        uint32_t generation=1;
        bool live=false;
        std::string name;
        Entity parent;
        std::vector<Entity> children;
    };
    struct Storage {
        std::vector<Entity> entities;
        virtual void erase(Entity)=0;
        virtual ~Storage()=default;
    };
    // Dense values, sparse one-based indices. Structural operations can move
    // values. Keep Entity handles, not component references, between updates.
    template<class T> struct Pool final : Storage {
        std::vector<uint32_t> sparse;
        std::vector<T> values;
        T* find(Entity e) {
            if(e.index>=sparse.size() || !sparse[e.index]) return nullptr;
            auto n=sparse[e.index]-1;
            return entities[n]==e?&values[n]:nullptr;
        }
        template<class... A> T& add(Entity e,A&&... args) {
            static_assert(std::is_nothrow_move_assignable_v<T> && std::is_nothrow_move_constructible_v<T>,
                          "Dense components must be nothrow movable");
            if(find(e)) throw std::logic_error("Component already attached");
            if(e.index>=sparse.size()) sparse.resize(size_t(e.index)+1);
            entities.push_back(e);
            try { values.emplace_back(std::forward<A>(args)...); }
            catch(...) { entities.pop_back(); throw; }
            sparse[e.index]=uint32_t(entities.size());
            return values.back();
        }
        void erase(Entity e) override {
            if(!find(e)) return;
            uint32_t i=sparse[e.index]-1;
            if(i+1!=values.size()) {
                values[i]=std::move(values.back());
                entities[i]=entities.back();
                sparse[entities[i].index]=i+1;
            }
            entities.pop_back();
            values.pop_back();
            sparse[e.index]=0;
        }
    };
    uint64_t owner_;
    std::vector<Slot> slots_;
    std::vector<uint32_t> free_;
    std::unordered_map<std::type_index,std::unique_ptr<Storage>> pools_;
    std::vector<std::function<void(World&)>> commands_;
    mutable unsigned readers_=0;
    void writable() const;
    void check(Entity) const;
    template<class T> Pool<T>* pool() const {
        static_assert(std::is_same_v<T,std::remove_cvref_t<T>>,"Use an unqualified component type");
        auto it=pools_.find(typeid(T));
        return it==pools_.end()?nullptr:static_cast<Pool<T>*>(it->second.get());
    }
    template<class... T,class F> void visit(F&& fn) const {
        static_assert(sizeof...(T)>0);
        std::array<Storage*,sizeof...(T)> pools{pool<T>()...};
        Storage* smallest=nullptr;
        for(auto* p:pools) {
            if(!p) return;
            if(!smallest || p->entities.size()<smallest->entities.size()) smallest=p;
        }
        struct Guard { unsigned& depth; ~Guard(){--depth;} } guard{readers_};
        ++readers_;
        auto typed=std::make_tuple(pool<T>()...);
        for(Entity e:smallest->entities)
            std::apply([&](auto*... p) {
                auto match=[&](auto*... component) {
                    if((... && (component!=nullptr))) fn(e,*component...);
                };
                match(p->find(e)...);
            },typed);
    }
public:
    Events events;
    World();
    World(const World&)=delete;
    World& operator=(const World&)=delete;
    Entity create(std::string name={},Transform local={},Entity parent={});
    bool alive(Entity e) const;
    bool owns(Entity e) const { return e.owner==owner_; }
    bool destroy(Entity e); // also destroys descendants
    size_t size() const { return slots_.size()-free_.size(); }
    std::string_view name(Entity e) const;
    Entity named(std::string_view name) const;
    Entity parent(Entity e) const;
    void parent(Entity e,Entity newParent); // preserves the local transform
    std::span<const Entity> children(Entity e) const;
    Affine matrix(Entity e) const;
    std::vector<Entity> roots() const;
    void shiftOrigin(Vec2 delta); // subtract once from roots, preserving local child poses
    template<class T,class... A> T& add(Entity e,A&&... args) {
        writable();
        check(e);
        auto& p=pools_[typeid(T)];
        if(!p) p=std::make_unique<Pool<T>>();
        return static_cast<Pool<T>&>(*p).add(e,std::forward<A>(args)...);
    }
    template<class T> T* find(Entity e) {
        auto* p=pool<T>();
        return p?p->find(e):nullptr;
    }
    template<class T> const T* find(Entity e) const { return const_cast<World*>(this)->find<T>(e); }
    template<class T> bool has(Entity e) const { return find<T>(e)!=nullptr; }
    template<class T> T& get(Entity e) {
        auto* c=find<T>(e);
        if(!c) throw std::out_of_range("Missing component or stale entity");
        return *c;
    }
    template<class T> const T& get(Entity e) const { return const_cast<World*>(this)->get<T>(e); }
    template<class T> void remove(Entity e) {
        static_assert(!std::is_same_v<T,Transform>,"All entities have a transform");
        writable();
        check(e);
        if(auto* p=pool<T>()) p->erase(e);
    }
    template<class... T,class F> void each(F&& fn) { visit<T...>(std::forward<F>(fn)); }
    template<class... T,class F> void each(F&& fn) const {
        visit<T...>([&](Entity e,const T&... values){ fn(e,values...); });
    }
    void defer(std::function<void(World&)> action);
    void flush();
};

class Systems {
public:
    using Update=std::function<void(World&,float)>;
    void add(std::string name,Update update,int phase=0);
    void enable(std::string_view name,bool enabled);
    void run(World& world,float seconds);
private:
    struct Entry { std::string name; Update update; int phase; bool enabled=true; };
    std::vector<Entry> entries_;
    bool running_=false;
};
} // namespace px
