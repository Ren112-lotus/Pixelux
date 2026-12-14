#include <pixelux/stream.hpp>
#include <climits>
#include <mutex>

namespace px {
namespace {
void checkCamera(const TileView& c) {
    if(c.cell.w<=0 || c.cell.h<=0 || !(c.zoom>0) || !std::isfinite(c.zoom) ||
       !std::isfinite(c.offset.x) || !std::isfinite(c.offset.y))
        throw std::invalid_argument("Invalid tile camera");
}
int tileIndex(int origin,double relative) {
    double tile=origin+std::floor(relative);
    if(!(tile>=INT_MIN && tile<=INT_MAX)) throw std::out_of_range("Tile view exceeds world bounds");
    return int(tile);
}
void validate(Tile t) {
    if(t.index< -1 || t.atlas<0 || t.flags>7 || !(t.opacity>=0 && t.opacity<=1))
        throw std::invalid_argument("Invalid persisted tile");
}
std::filesystem::path file(const std::filesystem::path& folder,ChunkKey key) {
    return folder/(std::to_string(key.x)+"_"+std::to_string(key.y)+".pxchunk");
}
void store(const std::filesystem::path& path,ChunkKey key,const TileChunk& chunk) {
    Json runs=Json::array();
    for(size_t i=0;i<chunk.cells.size();) {
        auto t=chunk.cells[i];
        validate(t);
        size_t start=i++;
        while(i<chunk.cells.size() && chunk.cells[i]==t) ++i;
        runs.push_back(Json::array({i-start,t.index,t.atlas,t.flags,t.terrain,t.opacity}));
    }
    SaveFile{}.save(path,{{"x",key.x},{"y",key.y},{"runs",std::move(runs)}});
}
TileChunk restore(const std::filesystem::path& path,ChunkKey key) {
    auto j=SaveFile{}.load(path);
    auto& rows=j.at("runs");
    if(j.at("x")!=key.x || j.at("y")!=key.y || !rows.is_array())
        throw std::runtime_error("Invalid chunk identity");
    TileChunk chunk;
    size_t next=0;
    for(auto& row:rows) {
        if(!row.is_array() || row.size()!=6 || !row[5].is_number())
            throw std::runtime_error("Invalid tile run");
        auto number=[&](size_t i) {
            if(!row[i].is_number_integer() || row[i]<INT_MIN || row[i]>INT_MAX)
                throw std::runtime_error("Invalid tile integer");
            return row[i].get<int>();
        };
        int n=number(0);
        if(n<=0 || size_t(n)>chunk.cells.size()-next) throw std::runtime_error("Invalid tile run size");
        Tile t{number(1),number(2),unsigned(number(3)),number(4),row[5].get<float>()};
        validate(t);
        std::fill_n(chunk.cells.begin()+next,n,t);
        next+=n;
    }
    if(next!=chunk.cells.size()) throw std::runtime_error("Incomplete tile chunk");
    return chunk;
}
}
void TileView::move(Vec2 delta) {
    checkCamera(*this);
    auto advance=[](int tile,int extent,double value) {
        double shift=std::floor(value/extent);
        int next=tileIndex(tile,shift);
        auto rest=float(value-shift*extent);
        if(rest>=extent) return std::pair{tileIndex(next,1),0.f};
        return std::pair{next,rest};
    };
    auto [x,dx]=advance(origin.x,cell.w,double(offset.x)+delta.x);
    auto [y,dy]=advance(origin.y,cell.h,double(offset.y)+delta.y);
    origin={x,y};offset={dx,dy};
}
Vec2 TileView::project(Point tile) const {
    checkCamera(*this);
    return {float(((double(tile.x)-origin.x)*cell.w-offset.x)*zoom),
            float(((double(tile.y)-origin.y)*cell.h-offset.y)*zoom)};
}
Point TileView::pick(Vec2 pixel) const {
    checkCamera(*this);
    return {tileIndex(origin.x,(double(pixel.x)/zoom+offset.x)/cell.w),
            tileIndex(origin.y,(double(pixel.y)/zoom+offset.y)/cell.h)};
}
void TileView::visit(const TileGrid& grid,Size size,std::span<const TileAtlas> atlases,
                     const TileWorld::Visitor& emit) const {
    if(!validResolution(size) || !emit) throw std::invalid_argument("Invalid tile view");
    auto start=pick({0,0}),end=pick({float(size.w),float(size.h)});
    int64_t w=int64_t(end.x)-start.x+1,h=int64_t(end.y)-start.y+1;
    if(w>INT_MAX || h>INT_MAX) throw std::length_error("Tile view too wide");
    Vec2 extent{cell.w*zoom,cell.h*zoom};
    grid.visit({start.x,start.y,int(w),int(h)},[&](int x,int y,Tile t) {
        if(t.index<0 || t.opacity<=0) return;
        Vec2 p=project({x,y});
        if(p.x>=size.w || p.y>=size.h || p.x+extent.x<=0 || p.y+extent.y<=0) return;
        if(size_t(t.atlas)>=atlases.size()) throw std::out_of_range("Missing tile atlas");
        auto& atlas=atlases[size_t(t.atlas)];
        Rect src=atlas.source(t.index);
        auto tint=rgb(0xffffff,unsigned(std::round(std::clamp(t.opacity,0.f,1.f)*255)));
        emit(atlas,src,t.pose(src,p,extent),tint);
    });
}

struct PersistentTiles::Impl {
    using Image=std::shared_ptr<const TileChunk>;
    struct State {
        std::filesystem::path folder;
        std::mutex mutex;
        std::map<ChunkKey,Image> saving;
        explicit State(std::filesystem::path path):folder(std::move(path)) {}
        Image writing(ChunkKey k) {
            std::lock_guard lock(mutex);
            auto it=saving.find(k);
            return it==saving.end()?Image{}:it->second;
        }
    };
    Jobs& jobs;
    size_t limit;
    std::shared_ptr<State> shared;
    std::map<ChunkKey,std::future<void>> requests;
    std::set<ChunkKey> dirty;
    ChunkStream stream;
    Impl(Jobs& pool,std::filesystem::path folder,ChunkStream::Loader fallback,size_t loads,size_t writes):
        jobs(pool),limit(writes),shared(std::make_shared<State>(std::move(folder))),
        stream(pool,[state=shared,generate=std::move(fallback)](ChunkKey key) {
            // Reentering a region during its write sees the in-memory snapshot.
            if(auto chunk=state->writing(key)) return *chunk;
            auto path=file(state->folder,key);
            if(std::filesystem::exists(path)) return restore(path,key);
            return generate?generate(key):TileChunk{};
        },loads) {
        if(!limit || shared->folder.empty()) throw std::invalid_argument("Invalid chunk storage");
        shared->folder=std::filesystem::absolute(shared->folder);
        stream.onEvict=[this](auto k,auto& c){ if(dirty.contains(k)) queue(k,c); };
    }
    std::future<void> write(ChunkKey k,Image data) {
        return jobs.submit([path=file(shared->folder,k),k,image=std::move(data)]{store(path,k,*image);});
    }
    void complete(ChunkKey k) {
        auto& request=requests.at(k);
        // A failed write keeps its immutable snapshot. A subsequent call
        // retries it so the caller can repair the path and checkpoint again.
        if(!request.valid()) request=write(k,shared->writing(k));
        request.get();
        requests.erase(k);
        std::lock_guard lock(shared->mutex);
        shared->saving.erase(k);
    }
    void poll() {
        for(auto it=requests.begin();it!=requests.end();) {
            auto current=it++;
            auto& pending=current->second;
            if(!pending.valid() || pending.wait_for(std::chrono::seconds(0))==std::future_status::ready)
                complete(current->first);
        }
    }
    void queue(ChunkKey k,const TileChunk& data) {
        if(requests.contains(k)) complete(k);
        if(requests.size()>=limit) {
            poll();
            if(requests.size()>=limit) complete(requests.begin()->first);
        }
        auto image=std::make_shared<const TileChunk>(data);
        {
            std::lock_guard lock(shared->mutex);
            shared->saving.emplace(k,image);
        }
        try {
            auto& future=requests[k];
            future=write(k,image);
        } catch(...) {
            requests.erase(k);
            std::lock_guard lock(shared->mutex);
            shared->saving.erase(k);
            throw;
        }
        dirty.erase(k);
    }
};
PersistentTiles::PersistentTiles(Jobs& jobs,std::filesystem::path root,ChunkStream::Loader fallback,
                                 size_t loads,size_t writes):
    impl_(std::make_unique<Impl>(jobs,std::move(root),std::move(fallback),loads,writes)) {}
PersistentTiles::~PersistentTiles()=default;
const TileGrid& PersistentTiles::grid() const {return impl_->stream.grid;}
void PersistentTiles::focus(ChunkKey center,int radius) {
    impl_->poll();
    impl_->stream.focus(center,radius);
}
size_t PersistentTiles::pump() {impl_->poll();return impl_->stream.pump();}
bool PersistentTiles::loading() const {return impl_->stream.busy();}
void PersistentTiles::wait() {impl_->stream.wait();impl_->poll();}
void PersistentTiles::edit(ChunkKey k,const std::function<void(TileChunk&)>& fn) {
    auto* chunk=impl_->stream.grid.find(k);
    if(!chunk) throw std::out_of_range("Chunk is not resident");
    TileChunk copy=*chunk;
    fn(copy);
    for(auto t:copy.cells) validate(t);
    if(copy.cells==chunk->cells) return;
    impl_->dirty.insert(k);
    *chunk=std::move(copy);
}
void PersistentTiles::set(int x,int y,Tile tile) {
    validate(tile);
    ChunkKey k=TileGrid::chunk(x,y);
    auto& tiles=impl_->stream.grid;
    if(!tiles.find(k)) throw std::out_of_range("Chunk is not resident");
    if(tiles.at(x,y)==tile) return;
    impl_->dirty.insert(k);
    tiles.set(x,y,tile);
}
size_t PersistentTiles::unsaved() const {return impl_->dirty.size()+impl_->requests.size();}
void PersistentTiles::checkpoint() {
    while(!impl_->dirty.empty()) {
        auto k=*impl_->dirty.begin();
        impl_->queue(k,*grid().find(k));
    }
    while(!impl_->requests.empty()) impl_->complete(impl_->requests.begin()->first);
}
} // namespace px
