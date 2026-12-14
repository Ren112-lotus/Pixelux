#pragma once
#include <pixelux/tiles.hpp>

namespace px {
// Keep the tile origin integral. Only small, camera-relative distances
// are converted to floats when drawing a very large grid.
struct TileView {
    Point origin{};           // tile at the top-left, in world tile coordinates
    Vec2 offset{};            // sub-tile offset of the camera in pixels
    Size cell{16,16};
    float zoom=1;
    void move(Vec2 worldPixels);
    Vec2 project(Point tile) const;
    Point pick(Vec2 screenPixel) const;
    void visit(const TileGrid&,Size viewport,std::span<const TileAtlas>,const TileWorld::Visitor&) const;
};

// A bounded chunk cache. Missing chunks come from the supplied generator.
// Edited chunks are saved on eviction. Call checkpoint() before leaving
// the world to also save the currently resident edits and report I/O errors.
class PersistentTiles {
public:
    PersistentTiles(Jobs&,std::filesystem::path folder,ChunkStream::Loader fallback,
                    size_t maxLoads=8,size_t maxWrites=8);
    ~PersistentTiles();
    PersistentTiles(const PersistentTiles&)=delete;
    PersistentTiles& operator=(const PersistentTiles&)=delete;
    const TileGrid& grid() const;
    void focus(ChunkKey center,int radius);
    size_t pump();  // publish ready loads and check background saves
    bool loading() const;
    void wait();    // wait for the requested tiles
    void edit(ChunkKey,const std::function<void(TileChunk&)>&);
    void set(int tileX,int tileY,Tile);
    size_t unsaved() const;
    void checkpoint();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace px
