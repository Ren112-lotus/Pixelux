#include <pixelux/terrain.hpp>
#include <atomic>
#include <stdexcept>

namespace px {
namespace {
constexpr int side=32;
Size checked(Size size) {
    if(!validResolution(size)) throw std::invalid_argument("Invalid terrain dimensions");
    return size;
}
void validate(Vec2 v) {
    if(!std::isfinite(v.x) || !std::isfinite(v.y)) throw std::invalid_argument("Invalid terrain point");
}
}
Terrain::Terrain(Size size,Color c):Terrain(Sprite{size.w,size.h,
    std::vector<Color>(size_t(checked(size).w)*size.h,c)}) {}
Terrain::Terrain(Sprite image):pixels_(std::move(image)) {
    auto [w,h]=checked(size());
    if(pixels_.pixels.size()!=size_t(w)*h) throw std::invalid_argument("Invalid terrain pixels");
    columns_=(w+side-1)/side;
    chunks_.resize(columns_*((h+side-1)/side));
}
bool Terrain::solid(int x,int y) const {
    return unsigned(x)<unsigned(pixels_.w) && unsigned(y)<unsigned(pixels_.h) &&
           (pixels_.pixels[y*pixels_.w+x]>>24)!=0;
}
bool Terrain::paint(int x,int y,Color material) {
    if(unsigned(x)>=unsigned(pixels_.w) || unsigned(y)>=unsigned(pixels_.h)) return false;
    auto& p=pixels_.pixels[y*pixels_.w+x];
    if(p==material) return false;
    if(bool(p>>24)!=bool(material>>24)) chunks_[y/side*columns_+x/side].dirty=true;
    p=material;
    return true;
}
size_t Terrain::paintCircle(Vec2 center,float radius,Color material) {
    validate(center);
    if(!(radius>=0 && std::isfinite(radius))) throw std::invalid_argument("Invalid brush radius");
    int x0=int(std::clamp(center.x-radius,0.f,float(pixels_.w)));
    int y0=int(std::clamp(center.y-radius,0.f,float(pixels_.h)));
    int x1=int(std::clamp(std::ceil(center.x+radius),0.f,float(pixels_.w)));
    int y1=int(std::clamp(std::ceil(center.y+radius),0.f,float(pixels_.h)));
    size_t changed=0;
    for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
        Vec2 d=Vec2{x+.5f,y+.5f}-center;
        if(dot(d,d)<=radius*radius) changed+=paint(x,y,material);
    }
    return changed;
}
size_t Terrain::stamp(const Sprite& brush,Point origin,bool erase) {
    if(brush.w<=0 || brush.h<=0 || brush.pixels.size()!=size_t(brush.w)*brush.h)
        throw std::invalid_argument("Invalid terrain brush");
    size_t changed=0;
    for(int y=0;y<brush.h;++y) for(int x=0;x<brush.w;++x) {
        Color p=brush.pixels[size_t(y)*brush.w+x];
        int64_t tx=int64_t(origin.x)+x,ty=int64_t(origin.y)+y;
        if((p>>24) && tx>=0 && tx<pixels_.w && ty>=0 && ty<pixels_.h)
            changed+=paint(int(tx),int(ty),erase?0:p);
    }
    return changed;
}
size_t Terrain::rebuildCollision() {
    static std::atomic_uint64_t revision{1};
    size_t edited=0;
    for(size_t i=0;i<chunks_.size();++i) {
        auto& chunk=chunks_[i];
        if(!chunk.dirty) continue;
        int left=int(i%columns_)*side,top=int(i/columns_)*side;
        int end=std::min(left+side,pixels_.w);
        chunk.rects.clear();
        std::array<int,side> above{};
        for(int y=top;y<std::min(pixels_.h,top+side);++y) {
            std::array<int,side> row{};
            for(int x=left;x<end;) {
                if(!solid(x,y)) {++x;continue;}
                int start=x;
                while(x<end && solid(x,y)) ++x;
                int prev=above[start-left];
                if(prev && chunk.rects[prev-1].w==x-start) ++chunk.rects[prev-1].h;
                else {
                    chunk.rects.push_back({start,y,x-start,1});
                    prev=int(chunk.rects.size());
                }
                row[start-left]=prev;
            }
            above=row;
        }
        chunk.version=revision.fetch_add(1,std::memory_order_relaxed);
        chunk.dirty=false;
        ++edited;
    }
    return edited;
}
std::optional<Collision> Terrain::ray(Vec2 from,Vec2 to) const {
    validate(from);validate(to);
    Vec2 d=to-from;
    validate(d);
    double lo=0,hi=1;
    Vec2 normal{};
    auto clip=[&](float p,float v,int extent,Vec2 axis) {
        if(v==0) return p>=0 && p<extent;
        double entry=(0.-p)/v,exit=(double(extent)-p)/v;
        if(entry>exit) std::swap(entry,exit);
        if(entry>=lo) {lo=entry;normal=axis*(v>0?-1.f:1.f);}
        hi=std::min(hi,exit);
        return lo<=hi;
    };
    if(!clip(from.x,d.x,pixels_.w,{1,0}) || !clip(from.y,d.y,pixels_.h,{0,1})) return {};
    int x=int(std::clamp(std::floor(from.x+d.x*lo),0.,double(pixels_.w-1)));
    int y=int(std::clamp(std::floor(from.y+d.y*lo),0.,double(pixels_.h-1)));
    int dx=d.x>0?1:-1,dy=d.y>0?1:-1;
    for(int i=0;i<=pixels_.w+pixels_.h && lo<=hi;++i) {
        if(unsigned(x)>=unsigned(pixels_.w) || unsigned(y)>=unsigned(pixels_.h)) break;
        if(solid(x,y)) return Collision{from+d*float(lo),normal};
        double nextX=d.x==0?2.:(double(x+(dx>0))-from.x)/d.x;
        double nextY=d.y==0?2.:(double(y+(dy>0))-from.y)/d.y;
        lo=std::min(nextX,nextY);
        if(nextX<=nextY) {x+=dx;normal={float(-dx),0};}
        if(nextY<=nextX) {y+=dy;normal={0,float(-dy)};}
    }
    return {};
}
void Terrain::draw(Canvas& c,Point p) const { c.sprite(pixels_,p.x,p.y); }
void Terrain::stampSurface(SurfaceMap& m,Point p,Surface s) const {
    for(int y=0;y<pixels_.h;++y) for(int x=0;x<pixels_.w;++x) if(solid(x,y)) m.set(p.x+x,p.y+y,s);
}
#ifdef PIXELUX_WITH_PHYSICS
TerrainCollider::~TerrainCollider() { clear(); }
void TerrainCollider::clear() {
    for(auto& block:attached_) if(block.id) physics_.destroy(block.id);
    attached_.clear();
}
size_t TerrainCollider::sync(Terrain& terrain,Vec2 origin) {
    validate(origin);
    terrain.rebuildCollision();
    if(attached_.size()!=terrain.blocks() || origin.x!=origin_.x || origin.y!=origin_.y) {
        clear();
        origin_=origin;
        attached_.resize(terrain.blocks());
    }
    size_t updates=0;
    for(size_t i=0;i<attached_.size();++i) {
        auto& b=attached_[i];
        if(b.revision==terrain.revision(i) && (!b.id || physics_.valid(b.id))) continue;
        BodyId id;
        try {
            for(auto r:terrain.rectangles(i)) {
                auto shape=Shape::box({float(r.w),float(r.h)},{r.x+r.w*.5f,r.y+r.h*.5f});
                if(id) physics_.addShape(id,shape);
                else id=physics_.create({BodyKind::Static,origin},shape);
            }
        } catch(...) {if(id) physics_.destroy(id); throw;}
        if(b.id) physics_.destroy(b.id);
        b={id,terrain.revision(i)};
        ++updates;
    }
    return updates;
}
#endif
} // namespace px
