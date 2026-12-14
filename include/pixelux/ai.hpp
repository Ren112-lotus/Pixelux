#pragma once
#include <pixelux/ecs.hpp>
#include <map>

namespace px {
struct Path {
    std::vector<Point> points;
    float cost=0;
    size_t visited=0;
    bool reached=false;
};
// Cost to enter a tile, >=1. Zero or infinity blocks it. A diagonal step
// requires both adjacent cardinal steps to be open. Searches are bounded.
Path astar(Point from,Point to,Rect bounds,const std::function<float(Point)>& cost,
           bool diagonal=false,size_t limit=100000);
void drawPath(Canvas&,const Path&,float cell,Camera={},Color=rgb(0x64ffac));

// Spatial hash for point queries. Rebuild after moving entities, or update
// individual entries with set. Results are ordered from nearest to farthest.
class SpatialIndex {
public:
    explicit SpatialIndex(float cellSize=64);
    void clear();
    void set(Entity,Vec2 position,uint32_t group=~0u);
    void erase(Entity);
    void rebuild(const World&);
    std::vector<Entity> nearby(Vec2 center,float radius,uint32_t mask=~0u) const;
private:
    struct Item { Entity entity; Vec2 point; uint32_t group; };
    float size_;
    std::unordered_map<uint64_t,std::vector<Item>> buckets_;
    std::map<std::tuple<uint64_t,uint32_t,uint32_t>,uint64_t> lookup_;
    Point cell(Vec2 p) const;
};
enum class Status { Running, Success, Failure };
// Each instance owns the state of one agent's tree. Composite nodes remember
// the running child. Reset restarts the tree, leaving captured game data alone.
class Behavior {
public:
    using Action=std::function<Status(float)>;
    static Behavior task(Action);
    static Behavior check(std::function<bool()>);
    static Behavior wait(float seconds);
    static Behavior sequence(std::vector<Behavior> children);
    static Behavior selector(std::vector<Behavior> children);
    static Behavior invert(Behavior child);
    Status tick(float dt);
    void reset();
private:
    enum class Kind { Task, Wait, Sequence, Selector, Invert };
    explicit Behavior(Kind kind):kind_(kind){}
    Kind kind_;
    Action action_;
    float duration_=0,elapsed_=0;
    size_t index_=0;
    std::vector<Behavior> children_;
};
} // namespace px
