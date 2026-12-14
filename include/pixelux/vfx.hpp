#pragma once
#include <pixelux/pixelux.hpp>
#include <deque>
#include <optional>

namespace px {
struct Wind {
    Vec2 velocity{14,0};
    float gust=9, frequency=.85f, scale=.014f;
    Vec2 at(Vec2 location,float time) const;
    Vec2 bend(Vec2 root,Vec2 tip,float time,float flexibility=1) const;
};
struct Daylight {
    float day=0, dusk=0, night=1;
    Vec2 sun{};
    Vec3 ambient{};
};
struct DayCycle {
    float duration=120, phase=0;   // phase 0 is midnight, 0.5 noon
    Daylight sample(float seconds) const;
};
struct Precipitation {
    float rain=0,snow=0,dust=0;
};
class Weather {
public:
    Wind wind{};
    Color rainColor=rgb(0xc2ddff),snowColor=rgb(0xf6fcff),dustColor=rgb(0xffdb87);
    uint32_t seed=493;
    void transition(Precipitation target,float seconds);
    void update(float dt);
    void draw(Frame& frame,float time) const;
    Precipitation current() const { return current_; }
private:
    Precipitation current_{},start_{},target_{};
    float duration_=0,elapsed_=0;
};

struct Particle {
    Vec2 position{},velocity{};
    float age=0, lifetime=1;
    Color start=rgb(0xffce70),end=rgb(0xff4a42,0);
    float size=1, emission=0;
    float bounce=.56f, drag=0;
    uint32_t generation=0;
};
struct Collision { Vec2 point{}, normal{}; };
using ForceField=std::function<Vec2(Vec2 position,float time)>;
using Collider=std::function<std::optional<Collision>(Vec2 from,Vec2 to)>;
class ParticleSystem {
public:
    explicit ParticleSystem(size_t maxParticles=8192):capacity_(maxParticles){}
    Vec2 gravity{};
    ForceField field;
    Collider collider;
    // Child particles are queued after the integration pass. No iterator invalidation.
    std::function<void(const Particle& parent,ParticleSystem& pool)> onDeath;
    bool lit=true;
    bool emit(Particle particle);
    void fragment(const Sprite& image,Vec2 origin,int step,float speed,uint32_t seed=81);
    void update(float dt);
    void draw(Frame& frame) const;
    void clear();
    size_t size() const { return particles_.size(); }
    std::span<const Particle> particles() const { return particles_; }
    static Collider floor(float y);
private:
    std::vector<Particle> particles_;
    size_t capacity_;
    float clock_=0;
};

struct TrailPoint {
    Vec2 position{};
    float width=2;
    Color color=rgb(0xffffff);
};
void ribbon(Canvas& dest,std::span<const TrailPoint> points);
class Trail {
public:
    explicit Trail(float seconds=.45f):duration(seconds){}
    float duration;
    void push(Vec2 p,float time);
    void draw(Canvas& dest,float time,float width,Color head,Color tail) const;
    void clear() { points_.clear(); }
private:
    struct Sample {Vec2 position;float time;};
    std::deque<Sample> points_;
};
class Afterimages {
public:
    float duration=.4f;
    size_t capacity=12;
    void push(const Sprite& source,Point position,float time);
    void draw(Canvas& dest,float time,float opacity=.66f) const;
    void clear() { history_.clear(); }
private:
    struct Sample { Sprite image; Point position; float time; };
    std::deque<Sample> history_;
};
void lightning(Frame& frame,Vec2 from,Vec2 to,float amplitude,Color tint,uint32_t seed=43);
void shockwave(Frame& frame,Vec2 center,float radius,float width,Color tint,float strength=1);
} // namespace px
