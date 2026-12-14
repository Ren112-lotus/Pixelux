#pragma once
#include <pixelux/animation.hpp>
#include <pixelux/assets.hpp>
#include <pixelux/data.hpp>
#include <set>

namespace px {
struct ChunkKey {
    int x=0,y=0;
    auto operator<=>(const ChunkKey&) const =default;
};
struct Tile {
    enum Flag { FlipX=1, FlipY=2, Diagonal=4 };
    int index=-1,atlas=0;
    unsigned flags=0;
    int terrain=0; // independent gameplay value, e.g. an LDtk IntGrid cell
    float opacity=1;
    bool operator==(const Tile&) const =default;
    Affine pose(Rect source,Vec2 topLeft,Vec2 extent) const;
};
struct TileChunk {
    static constexpr int side=32;
    std::array<Tile,side*side> cells{};
    Tile& at(int x,int y);
    const Tile& at(int x,int y) const;
};
class TileGrid {
    std::map<ChunkKey,TileChunk> chunks_;
public:
    static ChunkKey chunk(int tileX,int tileY);
    Tile at(int x,int y) const;
    void set(int x,int y,Tile tile);
    TileChunk* find(ChunkKey);
    const TileChunk* find(ChunkKey) const;
    void insert(ChunkKey,TileChunk);
    void evict(ChunkKey);
    size_t resident() const {return chunks_.size();}
    // Auto-tiling uses N,E,S,W in bits 0..3, NE,SE,SW,NW in bits 4..7.
    // A corner bit requires both adjacent edges. A 16-entry table ignores corners.
    unsigned neighbors(int x,int y) const;
    void autotile(Rect area,std::span<const int> variants,int atlas=0);
    void visit(Rect tileBounds,const std::function<void(int,int,Tile)>& fn) const;
};

// Finite working set for a procedural or disk-backed infinite map. Loader
// runs on Jobs. Evict and all grid mutations happen on the calling thread.
class ChunkStream {
public:
    using Loader=std::function<TileChunk(ChunkKey)>;
    using Evict=std::function<void(ChunkKey,const TileChunk&)>;
    ChunkStream(Jobs&,Loader,size_t maxPending=8);
    TileGrid grid;
    Evict onEvict;
    void focus(ChunkKey center,int radius);
    size_t pump();
    bool busy() const {return !pending_.empty() || !waiting_.empty();}
    void wait();
private:
    Jobs& jobs_;
    Loader load_;
    size_t limit_;
    std::set<ChunkKey> wanted_,ready_;
    std::vector<ChunkKey> waiting_;
    std::map<ChunkKey,std::future<TileChunk>> pending_;
    void schedule();
};

struct TileAtlas {
    std::filesystem::path image;
    Size cell{16,16};
    int columns=1,spacing=0,margin=0;
    std::shared_ptr<const Sprite> sprite;
    std::map<int,Json> properties;
    Rect source(int index) const;
};
struct TileLayer {
    std::string name,level;
    Size cell{16,16};
    Vec2 offset{},parallax{1,1};
    float opacity=1;
    bool visible=true;
    Json properties=Json::object();
    TileGrid tiles;
    std::vector<std::pair<Point,Tile>> extra; // stacked or off-grid LDtk tiles, pixel offsets
};
struct MapObject {
    std::string name,type,layer,level,id;
    Vec2 position{},size{};
    float rotation=0;
    std::vector<Vec2> points;
    Json properties=Json::object();
};
struct TileWorld {
    std::vector<TileLayer> layers;
    std::vector<TileAtlas> atlases;
    std::vector<MapObject> objects;
    static TileWorld tiled(const std::filesystem::path& tmj);
    static TileWorld ldtk(const std::filesystem::path& project);
    void loadImages();
    // Useful for both CPU drawing and submitting only visible GPU instances.
    using Visitor=std::function<void(const TileAtlas&,Rect,Affine,Color)>;
    void visit(Size viewport,Camera,const Visitor&) const;
    void draw(Canvas&,Camera={}) const;
};
} // namespace px
