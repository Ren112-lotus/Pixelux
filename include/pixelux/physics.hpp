#pragma once
#include <pixelux/ecs.hpp>
#include <optional>

namespace px {
enum class BodyKind { Static, Kinematic, Dynamic };
struct BodyId {
    uint64_t id=0; // allocated locally, deterministic for the same operation order
    uint64_t owner=0; // opaque lifetime guard, excluded from serialized state
    explicit operator bool() const { return id!=0; }
    bool operator==(const BodyId&) const =default;
};
struct JointId { uint64_t id=0,owner=0; };
struct RigidBody { BodyId id; };
struct BodySpec {
    BodyKind kind=BodyKind::Dynamic;
    Vec2 position{},velocity{};
    float angle=0,angularVelocity=0;
    float gravityScale=1,linearDamping=0,angularDamping=0;
    bool lockRotation=false,continuous=false;
};
struct Shape {
    enum class Type { Box, Circle, Polygon } type=Type::Box;
    Vec2 size{16,16},offset{};
    std::vector<Vec2> vertices;
    float density=1,friction=.4f,restitution=0;
    uint16_t category=1,mask=0xffff;
    bool sensor=false;
    static Shape box(Vec2 size,Vec2 offset={});
    static Shape circle(float radius,Vec2 offset={});
    static Shape polygon(std::vector<Vec2> convex);
};
struct Contact {
    BodyId a,b;
    Entity first,second;
    bool began=false,sensor=false;
    Vec2 point{},normal{};  // available on beginning non-sensor contacts
};
struct RayHit { BodyId body; Entity entity; Vec2 point,normal; float fraction=0; };

// Positions, geometry and speeds use pixels. Angles are radians. Shapes are
// centered at the body origin plus their local offset. One instance per world.
class Physics2D {
public:
    explicit Physics2D(Vec2 gravity={0,320},float pixelsPerMeter=32);
    ~Physics2D();
    Physics2D(const Physics2D&)=delete;
    Physics2D& operator=(const Physics2D&)=delete;
    BodyId create(const BodySpec& body,const Shape& shape);
    // Uses the root entity's Transform, inserts a RigidBody component.
    BodyId attach(World& world,Entity e,BodySpec body,const Shape& shape);
    void addShape(BodyId id,const Shape& shape);
    bool destroy(BodyId id); // standalone bodies only. Use detach() for an ECS binding
    void detach(World&,Entity);
    bool valid(BodyId id) const;
    size_t count() const;
    Vec2 position(BodyId id) const;
    Vec2 velocity(BodyId id) const;
    float angle(BodyId id) const;
    void teleport(BodyId id,Vec2 position,float angle=0);
    void velocity(BodyId id,Vec2 value);
    void angularVelocity(BodyId id,float radiansPerSecond);
    void impulse(BodyId id,Vec2 kgPixelsPerSecond);
    void force(BodyId id,Vec2 kgPixelsPerSecondSquared);
    void gravity(Vec2 pixelsPerSecondSquared);
    // Moves Box2D and the ECS together, including standalone bodies and joints.
    // Dispatch outstanding contact events before switching coordinates.
    void shiftOrigin(World&,Vec2 delta);
    JointId link(BodyId a,BodyId b,Vec2 worldA,Vec2 worldB,float frequency=0,float damping=.6f);
    JointId hinge(BodyId a,BodyId b,Vec2 anchor);
    bool unlink(JointId joint);
    void step(float dt,int substeps=1);
    // Static/kinematic poses flow from ECS to Box2D. The simulated pose
    // flows back to the ECS after each step. Posts Contact to World::events.
    void step(World&,float dt,int substeps=1);
    std::span<const Contact> contacts() const;
    std::optional<RayHit> ray(Vec2 from,Vec2 to,uint16_t mask=0xffff,bool sensors=false) const;
    std::vector<BodyId> query(Vec2 min,Vec2 max,uint16_t mask=0xffff) const;
    void debug(Canvas&,Camera camera={}) const;
private:
    bool discard(BodyId id);
    struct Impl;
    std::unique_ptr<Impl> p_;
};
} // namespace px
