#include <pixelux/tiles.hpp>
#include <climits>
#include <limits>

namespace px {
namespace {
constexpr int side=TileChunk::side;
int divFloor(int x) {return x/side-(x%side<0);}
int mod(int x) {return (x%side+side)%side;}
void checkRect(Rect area) {
    if(area.w<0 || area.h<0 || int64_t(area.x)+area.w>INT_MAX || int64_t(area.y)+area.h>INT_MAX)
        throw std::out_of_range("Invalid tile area");
}
int tileBound(double x) {
    if(!std::isfinite(x) || x<INT_MIN+1. || x>INT_MAX-1.) throw std::out_of_range("Tile coordinate");
    return int(std::floor(x));
}
}
Tile& TileChunk::at(int x,int y) {
    if(unsigned(x)>=side || unsigned(y)>=side) throw std::out_of_range("Local tile coordinate");
    return cells[y*side+x];
}
const Tile& TileChunk::at(int x,int y) const {return const_cast<TileChunk*>(this)->at(x,y);}
ChunkKey TileGrid::chunk(int x,int y) {return {divFloor(x),divFloor(y)};}
Tile TileGrid::at(int x,int y) const {
    auto it=chunks_.find(chunk(x,y));
    return it==chunks_.end()?Tile{}:it->second.at(mod(x),mod(y));
}
void TileGrid::set(int x,int y,Tile tile) {
    if(tile==Tile{} && !find(chunk(x,y))) return;
    chunks_[chunk(x,y)].at(mod(x),mod(y))=tile;
}
TileChunk* TileGrid::find(ChunkKey key) {
    auto it=chunks_.find(key);
    return it==chunks_.end()?nullptr:&it->second;
}
const TileChunk* TileGrid::find(ChunkKey key) const {
    return const_cast<TileGrid*>(this)->find(key);
}
Affine Tile::pose(Rect src,Vec2 pos,Vec2 size) const {
    if(src.w<=0 || src.h<=0) throw std::invalid_argument("Invalid tile source");
    if(flags&FlipX) {pos.x+=size.x;size.x=-size.x;}
    if(flags&FlipY) {pos.y+=size.y;size.y=-size.y;}
    // Tiled's diagonal bit swaps local axes before the other flips.
    if(flags&Diagonal) return {{0,size.y/src.w},{size.x/src.h,0},pos};
    return {{size.x/src.w,0},{0,size.y/src.h},pos};
}
void TileGrid::insert(ChunkKey k,TileChunk c) {chunks_.insert_or_assign(k,std::move(c));}
void TileGrid::evict(ChunkKey k) {chunks_.erase(k);}
unsigned TileGrid::neighbors(int x,int y) const {
    auto center=at(x,y);
    if(!center.terrain) return 0;
    constexpr Point offsets[]={{0,-1},{1,0},{0,1},{-1,0},{1,-1},{1,1},{-1,1},{-1,-1}};
    unsigned result=0;
    for(unsigned i=0;i<8;++i) {
        auto [dx,dy]=offsets[i];
        if((dx<0 && x==INT_MIN)||(dx>0 && x==INT_MAX)||(dy<0 && y==INT_MIN)||(dy>0 && y==INT_MAX)) continue;
        if(i>=4 && (!(result&(1u<<(i-4))) || !(result&(1u<<((i-3)%4))))) continue;
        if(at(x+dx,y+dy).terrain==center.terrain) result|=1u<<i;
    }
    return result;
}
void TileGrid::autotile(Rect area,std::span<const int> variants,int atlas) {
    checkRect(area);
    if(variants.size()!=16 && variants.size()!=256) throw std::invalid_argument("Expected 16 or 256 tile indices");
    for(int y=area.y;y<area.y+area.h;++y) for(int x=area.x;x<area.x+area.w;++x) {
        auto cell=at(x,y);
        if(!cell.terrain) continue;
        cell.index=variants[neighbors(x,y)&(variants.size()-1)];
        cell.atlas=atlas;
        set(x,y,cell);
    }
}
void TileGrid::visit(Rect r,const std::function<void(int,int,Tile)>& fn) const {
    checkRect(r);
    if(!r.w || !r.h) return;
    auto start=chunk(r.x,r.y),end=chunk(r.x+r.w-1,r.y+r.h-1);
    auto visitChunk=[&](auto it) {
        auto k=it->first;
        int left=k.x*side,top=k.y*side;
        int x1=int(std::min(int64_t(r.x)+r.w,int64_t(left)+side));
        int y1=int(std::min(int64_t(r.y)+r.h,int64_t(top)+side));
        for(int y=std::max(top,r.y);y<y1;++y) for(int x=std::max(left,r.x);x<x1;++x) {
            auto tile=it->second.at(x-left,y-top);
            if(tile.index>=0 || tile.terrain!=0) fn(x,y,tile);
        }
    };
    if(uint64_t(end.x-start.x+1)*uint64_t(end.y-start.y+1)>chunks_.size()) {
        for(auto it=chunks_.lower_bound(start);it!=chunks_.end() && it->first.x<=end.x;++it)
            if(it->first.y>=start.y && it->first.y<=end.y) visitChunk(it);
    } else {
        for(int y=start.y;y<=end.y;++y) for(int x=start.x;x<=end.x;++x) {
            auto it=chunks_.find({x,y});
            if(it!=chunks_.end()) visitChunk(it);
        }
    }
}
ChunkStream::ChunkStream(Jobs& jobs,Loader loader,size_t maxPending):
    jobs_(jobs),load_(std::move(loader)),limit_(maxPending) {
    if(!limit_ || !load_) throw std::invalid_argument("Invalid chunk loader");
}
void ChunkStream::focus(ChunkKey center,int radius) {
    if(radius<0 || radius>64 || std::abs(int64_t(center.x))+radius>INT_MAX/side ||
       std::abs(int64_t(center.y))+radius>INT_MAX/side) throw std::invalid_argument("Invalid streaming area");
    wanted_.clear();
    waiting_.clear();
    for(int j=-radius;j<=radius;++j) for(int i=-radius;i<=radius;++i) {
        ChunkKey key{center.x+i,center.y+j};
        wanted_.insert(key);
        if(!ready_.contains(key) && !pending_.contains(key)) waiting_.push_back(key);
    }
    auto distance=[&](ChunkKey k){return std::abs(k.x-center.x)+std::abs(k.y-center.y);};
    std::stable_sort(waiting_.begin(),waiting_.end(),[&](auto a,auto b){return distance(a)>distance(b);});
    for(auto it=ready_.begin();it!=ready_.end();) {
        if(wanted_.contains(*it)) {++it;continue;}
        if(auto* chunk=grid.find(*it);onEvict && chunk) onEvict(*it,*chunk);
        grid.evict(*it);
        it=ready_.erase(it);
    }
    schedule();
}
void ChunkStream::schedule() {
    while(!waiting_.empty() && pending_.size()<limit_) {
        auto key=waiting_.back();
        pending_.emplace(key,jobs_.submit([fn=load_,key]{return fn(key);}));
        waiting_.pop_back();
    }
}
size_t ChunkStream::pump() {
    size_t updates=0;
    for(auto it=pending_.begin();it!=pending_.end();) {
        if(it->second.wait_for(std::chrono::seconds(0))!=std::future_status::ready) {++it;continue;}
        auto key=it->first;
        auto result=std::move(it->second);
        it=pending_.erase(it);
        if(!wanted_.contains(key)) continue;
        grid.insert(key,result.get());
        ready_.insert(key);
        ++updates;
    }
    schedule();
    return updates;
}
void ChunkStream::wait() {
    while(busy()) {
        if(!pending_.empty()) pending_.begin()->second.wait();
        pump();
    }
}
Rect TileAtlas::source(int index) const {
    if(columns<=0 || cell.w<=0 || cell.h<=0 || index<0 || margin<0 || spacing<0)
        throw std::invalid_argument("Invalid tile atlas");
    int64_t x=margin+(index%columns)*(int64_t(cell.w)+spacing);
    int64_t y=margin+(index/columns)*(int64_t(cell.h)+spacing);
    if(x+cell.w>INT_MAX || y+cell.h>INT_MAX || (sprite && (x+cell.w>sprite->w || y+cell.h>sprite->h)))
        throw std::out_of_range("Atlas index out of range");
    return {int(x),int(y),cell.w,cell.h};
}
void TileWorld::loadImages() {
    std::map<std::filesystem::path,std::shared_ptr<const Sprite>> files;
    for(auto& a:atlases) {
        auto& image=files[a.image];
        if(!image) image=std::make_shared<Sprite>(Sprite::load(a.image));
        a.sprite=image;
    }
}
void TileWorld::visit(Size viewport,Camera camera,const Visitor& emit) const {
    if(!validResolution(viewport) || !(camera.zoom>0) || !std::isfinite(camera.zoom))
        throw std::invalid_argument("Invalid tile view");
    for(auto& layer:layers) {
        if(!layer.visible || layer.opacity<=0) continue;
        auto [tw,th]=layer.cell;
        if(tw<=0 || th<=0) throw std::invalid_argument("Invalid tile dimensions");
        double x=double(camera.origin.x)*layer.parallax.x-layer.offset.x;
        double y=double(camera.origin.y)*layer.parallax.y-layer.offset.y;
        int x0=tileBound(x/tw),y0=tileBound(y/th);
        int x1=tileBound((x+viewport.w/double(camera.zoom))/tw);
        int y1=tileBound((y+viewport.h/double(camera.zoom))/th);
        if(int64_t(x1)-x0>=INT_MAX || int64_t(y1)-y0>=INT_MAX) throw std::length_error("Tile view too wide");
        auto draw=[&](double px,double py,Tile t) {
            if(t.index<0) return;
            Color tint=rgb(0xffffff,unsigned(std::round(std::clamp(layer.opacity*t.opacity,0.f,1.f)*255)));
            const auto& atlas=atlases.at(size_t(t.atlas));
            auto src=atlas.source(t.index);
            float w=tw*camera.zoom,h=th*camera.zoom;
            float sx=float((px-x)*camera.zoom),sy=float((py-y)*camera.zoom);
            if(sx+w<=0 || sy+h<=0 || sx>=viewport.w || sy>=viewport.h) return;
            emit(atlas,src,t.pose(src,{sx,sy},{w,h}),tint);
        };
        layer.tiles.visit({x0,y0,x1-x0+1,y1-y0+1},[&](int col,int row,Tile t) {
            draw(double(col)*tw,double(row)*th,t);
        });
        for(auto& [p,t]:layer.extra) draw(p.x,p.y,t);
    }
}
void TileWorld::draw(Canvas& dest,Camera camera) const {
    visit(dest.size(),camera,[&](const TileAtlas& atlas,Rect rect,Affine pose,Color tint) {
        if(!atlas.sprite) throw std::logic_error("Load atlas images before drawing");
        drawAffine(dest,*atlas.sprite,rect,pose,tint);
    });
}
} // namespace px
