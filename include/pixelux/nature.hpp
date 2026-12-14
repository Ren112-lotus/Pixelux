#pragma once
#include <pixelux/vfx.hpp>

namespace px {
class WindField {
public:
    WindField(Size cells,float cellSize);
    Wind source;
    void obstacle(int x,int y,bool blocked);
    void gust(Vec2 center,float radius,Vec2 velocity);
    void advance(float dt);
    Vec2 at(Vec2 position) const;
private:
    Size size_;
    float cell_,time_=0;
    std::vector<Vec2> air_,next_;
    std::vector<uint8_t> walls_;
};
struct Blade {
    Vec2 root;
    float height=8,flexibility=1;
    Color base=rgb(0x205956),tip=rgb(0xa0d987);
    float displacement=0,speed=0;
};
class Vegetation {
public:
    std::vector<Blade> blades;
    void touch(Vec2 center,float radius,Vec2 velocity);
    void advance(const WindField&,float dt);
    Vec2 tip(size_t blade) const;
    void draw(Canvas&,Camera={},Color tint=rgb(0xffffff)) const;
};
struct Ground {
    float height=0,exposure=1;
    float water=0,snow=0,imprint=0;
};
class GroundCover {
public:
    explicit GroundCover(Size);
    float evaporation=.01f,melt=.04f,recovery=.25f,flow=2;
    Ground& at(int x,int y);
    const Ground& at(int x,int y) const;
    void advance(float dt,Precipitation precipitation,float temperature);
    void press(Vec2 center,Vec2 radius,float depth);
    void stamp(const Sprite& sole,Point top,float depth);
    Sprite puddles(float threshold) const;
    void draw(Canvas&,Point position={},Color wet=rgb(0x123955,100),Color snow=rgb(0xe9f8ff)) const;
private:
    Size size_;
    std::vector<Ground> ground_;
    std::vector<float> delta_;
};
// Cyclic color ramp. The game chooses what phase, duration and colors mean.
Color cycleColor(std::span<const Color> colors,float phase);

struct Agent {Vec2 position{},velocity{};uint32_t group=1;};
struct FlockSettings {
    float radius=32,separation=11,avoid=5,align=1.6f,gather=1.1f,speed=45,maxForce=80;
};
class Flock {
public:
    std::vector<Agent> agents;
    FlockSettings settings;
    // Optional game-defined steering acceleration for each agent.
    void advance(float dt,const std::function<Vec2(const Agent&)>& steering={});
private:
    std::vector<Vec2> velocities_;
};

class WaterInteraction {
public:
    WaterInteraction(Rect area,Size grid);
    // Segment crossing of the surface disturbs the wave field; movement
    // entirely under water leaves a wake. Supply dt in seconds.
    bool move(Vec2 previous,Vec2 current,float dt,float radius=4);
    void advance(float dt);
    void apply(Frame&) const;
    const WaveField& field() const {return wave_;}
private:
    Rect area_;
    WaveField wave_;
    std::vector<Ripple> rings_;
};
} // namespace px
