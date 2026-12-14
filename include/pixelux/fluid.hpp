#pragma once
#include <pixelux/canvas.hpp>

namespace px {
struct FluidSettings {
    int iterations=24;
    float drag=.12f,dissipation=.06f,cooling=.9f;
    float buoyancy=0,weight=0;
    Vec2 acceleration{};
};
// Incompressible staggered (MAC) grid. Units are cells and seconds. Cell
// centers are at x+.5,y+.5. Imposed walls block normal flow.
class FluidGrid {
public:
    explicit FluidGrid(Size size);
    Size size() const {return size_;}
    FluidSettings settings;
    void clear();
    void solid(int x,int y,bool blocked);
    bool blocked(int x,int y) const;
    void inject(Vec2 center,float radius,Vec2 velocity,float dye=0,float heat=0);
    Vec2 velocity(Vec2 at) const;
    float density(Vec2 at) const;
    float temperature(Vec2 at) const;
    float divergence() const;
    void project(int iterations);
    void advance(float seconds);
    Sprite flowMap(float maxSpeed) const;
    void draw(Canvas&,Rect area,Color ink,float opacity=1) const;
private:
    Size size_;
    // Padded rows let cell centers, U faces and V faces share an index.
    int stride_;
    std::vector<unsigned char> wall_;
    std::vector<float> u_,v_,ink_,heat_,nextU_,nextV_,nextInk_,nextHeat_;
    int index(int x,int y) const {return (y+1)*stride_+x+1;}
    float sample(const std::vector<float>&,Vec2 p,Vec2 offset) const;
    void substep(float dt);
};
} // namespace px
