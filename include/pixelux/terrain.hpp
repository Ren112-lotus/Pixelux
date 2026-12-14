#pragma once
#include <pixelux/vfx.hpp>
#ifdef PIXELUX_WITH_PHYSICS
#include <pixelux/physics.hpp>
#endif

namespace px {
// Arbitrary pixel occupancy. Local coordinates are pixels, alpha=0 is air.
// Collision rectangles are rebuilt only in edited 32x32 chunks.
class Terrain {
public:
    explicit Terrain(Size size,Color fill=0);
    explicit Terrain(Sprite pixels);
    Size size() const { return {pixels_.w,pixels_.h}; }
    const Sprite& sprite() const {return pixels_;}
    bool solid(int x,int y) const;
    bool paint(int x,int y,Color material);
    size_t paintCircle(Vec2 center,float radius,Color material);
    size_t eraseCircle(Vec2 center,float radius) {return paintCircle(center,radius,0);}
    size_t stamp(const Sprite& brush,Point top,bool erase=false);
    size_t rebuildCollision();
    size_t blocks() const { return chunks_.size(); }
    uint64_t revision(size_t block) const {return chunks_.at(block).version;}
    std::span<const Rect> rectangles(size_t block) const {return chunks_.at(block).rects;}
    std::optional<Collision> ray(Vec2 from,Vec2 to) const;
    void draw(Canvas& canvas,Point position={}) const;
    void stampSurface(SurfaceMap&,Point position,Surface properties) const;
private:
    struct Chunk {bool dirty=true;uint64_t version=0;std::vector<Rect> rects;};
    Sprite pixels_;
    int columns_=0;
    std::vector<Chunk> chunks_;
};
#ifdef PIXELUX_WITH_PHYSICS
// Destroy before the referenced physics world. Empty blocks carry no bodies.
class TerrainCollider {
public:
    explicit TerrainCollider(Physics2D& physics):physics_(physics){}
    ~TerrainCollider();
    TerrainCollider(const TerrainCollider&)=delete;
    TerrainCollider& operator=(const TerrainCollider&)=delete;
    size_t sync(Terrain&,Vec2 origin={});
    void clear();
private:
    Physics2D& physics_;
    struct Block {BodyId id;uint64_t revision=0;};
    std::vector<Block> attached_;
    Vec2 origin_{};
};
#endif
} // namespace px
