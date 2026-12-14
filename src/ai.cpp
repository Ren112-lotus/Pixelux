#include <pixelux/ai.hpp>
#include <climits>
#include <queue>

namespace px {
namespace {
uint64_t key(Point p){return (uint64_t(uint32_t(p.x))<<32)|uint32_t(p.y);}
auto entityKey(Entity e){return std::tuple{e.owner,e.index,e.generation};}
}
Path astar(Point from,Point to,Rect bounds,const std::function<float(Point)>& cost,bool diagonal,size_t limit) {
    Path result;
    auto weight=[&](Point p) {
        if(p.x<bounds.x || p.y<bounds.y || int64_t(p.x)>=int64_t(bounds.x)+bounds.w ||
           int64_t(p.y)>=int64_t(bounds.y)+bounds.h) return 0.f;
        float v=cost(p);
        if(v>0 && v<1) throw std::invalid_argument("A* costs must be >=1");
        return v>=1 && std::isfinite(v)?v:0.f;
    };
    if(!weight(from) || !weight(to) || !limit) return result;
    constexpr float sqrt2=1.41421356237f;
    auto estimate=[&](Point p) {
        auto dx=std::abs(int64_t(to.x)-p.x),dy=std::abs(int64_t(to.y)-p.y);
        return diagonal?float(std::max(dx,dy))+(sqrt2-1)*float(std::min(dx,dy)):float(dx+dy);
    };
    struct Visit {
        Point p;
        float g,f;
        bool operator<(const Visit& v) const {
            if(f!=v.f) return f>v.f;
            if(g!=v.g) return g<v.g;
            return key(p)>key(v.p);
        }
    };
    struct Best {float g; Point prev;};
    std::unordered_map<uint64_t,Best> scores;
    std::priority_queue<Visit> open;
    open.push({from,0,estimate(from)});
    scores.emplace(key(from),Best{0,from});
    constexpr Point steps[]={{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};
    while(!open.empty() && result.visited<limit) {
        auto node=open.top(); open.pop();
        if(node.g!=scores.at(key(node.p)).g) continue;
        ++result.visited;
        if(key(node.p)==key(to)) {
            result.reached=true;
            result.cost=node.g;
            Point p=to;
            while(key(p)!=key(from)) {
                result.points.push_back(p);
                p=scores.at(key(p)).prev;
            }
            result.points.push_back(from);
            std::reverse(result.points.begin(),result.points.end());
            return result;
        }
        for(int i=0;i<(diagonal?8:4);++i) {
            auto [dx,dy]=steps[i];
            auto [x,y]=node.p;
            if((dx>0 && x==INT_MAX)||(dx<0 && x==INT_MIN)||(dy>0 && y==INT_MAX)||(dy<0 && y==INT_MIN)) continue;
            Point p{x+dx,y+dy};
            auto step=weight(p);
            if(!step || (i>=4 && (!weight({p.x,y}) || !weight({x,p.y})))) continue;
            float g=node.g+step*(i>=4?sqrt2:1.f);
            auto it=scores.find(key(p));
            if(!std::isfinite(g) || (it!=scores.end() && it->second.g<=g)) continue;
            scores[key(p)]={g,node.p};
            open.push({p,g,g+estimate(p)});
        }
    }
    return result;
}
void drawPath(Canvas& c,const Path& path,float cell,Camera camera,Color tint) {
    Point last{};
    bool first=true;
    for(auto p:path.points) {
        auto q=camera.screen({(p.x+.5f)*cell,(p.y+.5f)*cell});
        if(!first) c.line(last.x,last.y,q.x,q.y,tint);
        c.rect(q.x-1,q.y-1,3,3,tint);
        first=false;
        last=q;
    }
}
SpatialIndex::SpatialIndex(float size):size_(size) {
    if(!(size>0 && std::isfinite(size))) throw std::invalid_argument("Invalid spatial cell size");
}
void SpatialIndex::clear(){buckets_.clear();lookup_.clear();}
Point SpatialIndex::cell(Vec2 p) const {
    auto coord=[&](float x) {
        double q=std::floor(double(x)/size_);
        if(!(q>=INT_MIN && q<INT_MAX)) throw std::out_of_range("Invalid spatial coordinate");
        return int(q);
    };
    return {coord(p.x),coord(p.y)};
}
void SpatialIndex::erase(Entity e) {
    auto it=lookup_.find(entityKey(e));
    if(it==lookup_.end()) return;
    auto& list=buckets_.at(it->second);
    std::erase_if(list,[e](auto& p){return p.entity==e;});
    if(list.empty()) buckets_.erase(it->second);
    lookup_.erase(it);
}
void SpatialIndex::set(Entity e,Vec2 pos,uint32_t group) {
    if(!e) throw std::invalid_argument("Null entity");
    auto k=key(cell(pos));
    erase(e);
    lookup_[entityKey(e)]=k;
    buckets_[k].push_back({e,pos,group});
}
void SpatialIndex::rebuild(const World& w) {
    clear();
    w.each<Transform>([&](Entity e,const Transform&){set(e,w.matrix(e).origin);});
}
std::vector<Entity> SpatialIndex::nearby(Vec2 center,float radius,uint32_t mask) const {
    if(!(radius>=0)) throw std::invalid_argument("Invalid radius");
    Vec2 extent{radius,radius};
    auto low=cell(center-extent),high=cell(center+extent);
    std::vector<std::pair<float,Entity>> hits;
    auto scan=[&](auto& bucket) {
        for(auto& b:bucket) if(mask&b.group) {
            auto d=b.point-center;
            if(dot(d,d)<=radius*radius) hits.emplace_back(dot(d,d),b.entity);
        }
    };
    if((double(high.x)-low.x+1)*(double(high.y)-low.y+1)>buckets_.size()) {
        for(auto& [_,bucket]:buckets_) scan(bucket);
    } else for(int y=low.y;y<=high.y;++y) for(int x=low.x;x<=high.x;++x) {
        auto it=buckets_.find(key({x,y}));
        if(it!=buckets_.end()) scan(it->second);
    }
    std::sort(hits.begin(),hits.end(),[](auto& a,auto& b){
        if(a.first==b.first) return entityKey(a.second)<entityKey(b.second);
        return a.first<b.first;
    });
    std::vector<Entity> result;
    for(auto& [_,e]:hits) result.push_back(e);
    return result;
}
Behavior Behavior::task(Action action) {
    if(!action) throw std::invalid_argument("Missing action");
    Behavior b(Kind::Task);
    b.action_=std::move(action);
    return b;
}
Behavior Behavior::check(std::function<bool()> predicate) {
    if(!predicate) throw std::invalid_argument("Missing predicate");
    return task([p=std::move(predicate)](float){return p()?Status::Success:Status::Failure;});
}
Behavior Behavior::wait(float seconds) {
    if(!(seconds>=0 && std::isfinite(seconds))) throw std::invalid_argument("Invalid duration");
    Behavior b(Kind::Wait);
    b.duration_=seconds;
    return b;
}
Behavior Behavior::sequence(std::vector<Behavior> children) {
    Behavior b(Kind::Sequence);b.children_=std::move(children);return b;
}
Behavior Behavior::selector(std::vector<Behavior> children) {
    Behavior b(Kind::Selector);b.children_=std::move(children);return b;
}
Behavior Behavior::invert(Behavior child) {
    Behavior b(Kind::Invert);b.children_.push_back(std::move(child));return b;
}
void Behavior::reset() {
    index_=0;elapsed_=0;
    for(auto& node:children_) node.reset();
}
Status Behavior::tick(float dt) {
    if(!(dt>=0 && std::isfinite(dt))) throw std::invalid_argument("Invalid behavior step");
    if(kind_==Kind::Task) return action_(dt);
    if(kind_==Kind::Wait) {
        elapsed_+=dt;
        if(elapsed_<duration_) return Status::Running;
        elapsed_=0;
        return Status::Success;
    }
    if(kind_==Kind::Invert) {
        auto status=children_[0].tick(dt);
        if(status==Status::Running) return status;
        return status==Status::Success?Status::Failure:Status::Success;
    }
    Status proceed=kind_==Kind::Selector?Status::Failure:Status::Success;
    while(index_<children_.size()) {
        auto status=children_[index_].tick(dt);
        if(status==Status::Running) return status;
        if(status!=proceed) {index_=0;return status;}
        ++index_;
    }
    index_=0;
    return proceed;
}
} // namespace px
