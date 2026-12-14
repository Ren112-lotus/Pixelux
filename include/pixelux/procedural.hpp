#pragma once
#include <pixelux/tiles.hpp>

namespace px {
struct Fractal {
    double frequency=.025,lacunarity=2,gain=.5;
    int octaves=5;
    bool ridged=false;
};
// Every sample is a pure function of world coordinates and the seed. Safe
// to copy into ChunkStream loaders, independent of worker completion order.
class Generator {
public:
    explicit Generator(uint32_t seed=1):seed_(seed){}
    uint32_t hash(int x,int y,uint32_t channel=0) const;
    float gradient(double x,double y) const;
    float cellular(double x,double y) const;
    float fractal(double x,double y,Fractal options={}) const;
    // Jittered candidates compete with all neighboring cells, including
    // candidates outside the query. Adjacent queries agree at the seam.
    std::vector<Vec2> scatter(Rect area,float minimumDistance) const;
    TileChunk tiles(ChunkKey key,Fractal,const std::function<Tile(int,int,float)>& choose) const;
private:
    uint32_t seed_;
};
} // namespace px
