#include <pixelux/physics.hpp>
#include <box2d/box2d.h>
#include <atomic>
#include <map>

namespace px {
namespace {
uint64_t nextPhysicsOwner() {
    static std::atomic_uint64_t next{1};
    return next.fetch_add(1,std::memory_order_relaxed);
}
void finite(float x) {
    if(!std::isfinite(x)) throw std::invalid_argument("Non-finite physics value");
}
void positive(float x) {
    if(!(x>0) || !std::isfinite(x)) throw std::invalid_argument("Expected a positive physics value");
}
b2Vec2 box(Vec2 v,float scale=1) {
    finite(v.x); finite(v.y);
    return {v.x/scale,v.y/scale};
}
Vec2 pixel(b2Vec2 p,float scale=1) {return {p.x*scale,p.y*scale};}
struct Binding2D { BodyId id; b2Body* body; Entity entity; };
Binding2D& binding(b2Body* body) {
    return *reinterpret_cast<Binding2D*>(body->GetUserData().pointer);
}
float turn(Vec2 a,Vec2 b) {return a.x*b.y-a.y*b.x;}
}
Shape Shape::box(Vec2 size,Vec2 offset) { return {Type::Box,size,offset}; }
Shape Shape::circle(float r,Vec2 offset) { return {Type::Circle,{2*r,2*r},offset}; }
Shape Shape::polygon(std::vector<Vec2> convex) { return {Type::Polygon,{},{},std::move(convex)}; }
struct Physics2D::Impl final : b2ContactListener {
    const uint64_t owner=nextPhysicsOwner();
    uint64_t nextBody=1,nextJoint=1;
    float scale;
    std::map<uint64_t,Binding2D> bodies;
    std::map<uint64_t,b2Joint*> joints;
    std::vector<Contact> contacts,pending;
    b2World world;
    Impl(Vec2 g,float s):scale(s),world(box(g,s)) {world.SetContactListener(this);}
    ~Impl() override { world.SetContactListener(nullptr); }
    b2Body* get(BodyId id) const {
        if(id.owner!=owner) throw std::out_of_range("Body belongs to another physics world");
        return bodies.at(id.id).body;
    }
    void event(b2Contact* c,bool began) {
        auto* f=c->GetFixtureA();
        auto* g=c->GetFixtureB();
        auto& a=binding(f->GetBody());
        auto& b=binding(g->GetBody());
        Contact e{a.id,b.id,a.entity,b.entity,began,f->IsSensor()||g->IsSensor()};
        if(began && !e.sensor && c->GetManifold()->pointCount) {
            b2WorldManifold m;
            c->GetWorldManifold(&m);
            e.normal=pixel(m.normal);
            e.point=pixel(m.points[0],scale);
        }
        pending.push_back(e);
    }
    void BeginContact(b2Contact* c) override {event(c,true);}
    void EndContact(b2Contact* c) override {event(c,false);}
};
Physics2D::Physics2D(Vec2 g,float s) {
    positive(s);
    p_=std::make_unique<Impl>(g,s);
}
Physics2D::~Physics2D()=default;
BodyId Physics2D::create(const BodySpec& body,const Shape& shape) {
    b2BodyDef def;
    switch(body.kind) {
    case BodyKind::Static: def.type=b2_staticBody; break;
    case BodyKind::Kinematic: def.type=b2_kinematicBody; break;
    case BodyKind::Dynamic: def.type=b2_dynamicBody; break;
    }
    def.position=box(body.position,p_->scale);
    def.linearVelocity=box(body.velocity,p_->scale);
    finite(body.angle); finite(body.angularVelocity); finite(body.gravityScale);
    finite(body.angularDamping); finite(body.linearDamping);
    if(body.linearDamping<0 || body.angularDamping<0) throw std::invalid_argument("Negative damping");
    def.angle=body.angle;
    def.angularVelocity=body.angularVelocity;
    def.gravityScale=body.gravityScale;
    def.fixedRotation=body.lockRotation;
    def.bullet=body.continuous;
    def.linearDamping=body.linearDamping;
    def.angularDamping=body.angularDamping;
    BodyId id{p_->nextBody++,p_->owner};
    auto& state=p_->bodies[id.id];
    state.id=id;
    def.userData.pointer=reinterpret_cast<uintptr_t>(&state);
    state.body=p_->world.CreateBody(&def);
    try { addShape(id,shape); }
    catch(...) { destroy(id); throw; }
    return id;
}
void Physics2D::addShape(BodyId id,const Shape& s) {
    auto* body=p_->get(id);
    finite(s.density); finite(s.friction); finite(s.restitution);
    if(s.density<0 || s.friction<0 || s.restitution<0) throw std::invalid_argument("Negative fixture value");
    b2FixtureDef fixture;
    fixture.density=s.density;
    fixture.friction=s.friction;
    fixture.restitution=s.restitution;
    fixture.isSensor=s.sensor;
    fixture.filter.categoryBits=s.category;
    fixture.filter.maskBits=s.mask;
    b2PolygonShape polygon;
    b2CircleShape circle;
    auto offset=box(s.offset,p_->scale);
    if(s.type==Shape::Type::Circle) {
        positive(s.size.x);
        circle.m_p=offset;
        circle.m_radius=.5f*s.size.x/p_->scale;
        fixture.shape=&circle;
    } else {
        if(s.type==Shape::Type::Box) {
            positive(s.size.x);positive(s.size.y);
            polygon.SetAsBox(.5f*s.size.x/p_->scale,.5f*s.size.y/p_->scale,offset,0);
        } else {
            size_t count=s.vertices.size();
            if(count<3 || count>b2_maxPolygonVertices) throw std::invalid_argument("Expected 3-8 vertices");
            b2Vec2 v[b2_maxPolygonVertices];
            float sign=0;
            for(size_t i=0;i<count;++i) {
                Vec2 a=s.vertices[i],d=s.vertices[(i+1)%count]-a;
                v[i]=offset+box(a,p_->scale);
                if(length(d)<b2_linearSlop*p_->scale) throw std::invalid_argument("Edge is too short");
                for(size_t j=0;j<count;++j) if(j!=i && j!=(i+1)%count) {
                    float cross=turn(d,s.vertices[j]-a);
                    if(std::abs(cross)<1e-6f*p_->scale*p_->scale || sign*cross<0)
                        throw std::invalid_argument("Expected a strictly convex polygon in winding order");
                    sign=cross;
                }
            }
            polygon.Set(v,int(count));
        }
        fixture.shape=&polygon;
    }
    body->CreateFixture(&fixture);
}
BodyId Physics2D::attach(World& w,Entity e,BodySpec spec,const Shape& shape) {
    if(w.parent(e) || w.has<RigidBody>(e)) throw std::invalid_argument("Expected an unattached root entity");
    auto& t=w.get<Transform>(e);
    spec.position=t.position;
    spec.angle=t.rotation;
    auto id=create(spec,shape);
    try { w.add<RigidBody>(e,id); }
    catch(...) { destroy(id); throw; }
    p_->bodies.at(id.id).entity=e;
    return id;
}
bool Physics2D::destroy(BodyId id) {
    if(id.owner!=p_->owner) return false;
    if(auto it=p_->bodies.find(id.id);it!=p_->bodies.end() && it->second.entity)
        throw std::logic_error("Detach the entity from its physics world first");
    return discard(id);
}
bool Physics2D::discard(BodyId id) {
    if(id.owner!=p_->owner) return false;
    auto it=p_->bodies.find(id.id);
    if(it==p_->bodies.end()) return false;
    auto* b=it->second.body;
    std::erase_if(p_->joints,[b](auto& pair){return pair.second->GetBodyA()==b || pair.second->GetBodyB()==b;});
    p_->world.DestroyBody(b);
    p_->bodies.erase(it);
    return true;
}
void Physics2D::detach(World& w,Entity e) {
    auto id=w.get<RigidBody>(e).id;
    if(!valid(id) || p_->bodies.at(id.id).entity!=e) throw std::invalid_argument("Mismatched body");
    w.remove<RigidBody>(e);
    discard(id);
}
bool Physics2D::valid(BodyId id) const {return id.owner==p_->owner && p_->bodies.contains(id.id);}
size_t Physics2D::count() const {return p_->bodies.size();}
Vec2 Physics2D::position(BodyId id) const {return pixel(p_->get(id)->GetPosition(),p_->scale);}
Vec2 Physics2D::velocity(BodyId id) const {return pixel(p_->get(id)->GetLinearVelocity(),p_->scale);}
float Physics2D::angle(BodyId id) const {return p_->get(id)->GetAngle();}
void Physics2D::teleport(BodyId id,Vec2 pos,float angle) {
    finite(angle);
    auto* b=p_->get(id);
    b->SetTransform(box(pos,p_->scale),angle);
    b->SetAwake(true);
}
void Physics2D::velocity(BodyId id,Vec2 v) {p_->get(id)->SetLinearVelocity(box(v,p_->scale));}
void Physics2D::angularVelocity(BodyId id,float speed) {finite(speed);p_->get(id)->SetAngularVelocity(speed);}
void Physics2D::impulse(BodyId id,Vec2 v) {p_->get(id)->ApplyLinearImpulseToCenter(box(v,p_->scale),true);}
void Physics2D::force(BodyId id,Vec2 v) {p_->get(id)->ApplyForceToCenter(box(v,p_->scale),true);}
void Physics2D::gravity(Vec2 g) {p_->world.SetGravity(box(g,p_->scale));}
void Physics2D::shiftOrigin(World& w,Vec2 delta) {
    auto shift=box(delta,p_->scale);
    for(auto& [id,b]:p_->bodies) if(b.entity && !w.owns(b.entity))
        throw std::invalid_argument("Cannot move bodies from a different world");
    w.shiftOrigin(delta);
    p_->world.ShiftOrigin(shift);
    for(auto& event:p_->contacts) if(event.began && !event.sensor) event.point=event.point-delta;
    for(auto& event:p_->pending) if(event.began && !event.sensor) event.point=event.point-delta;
}
JointId Physics2D::link(BodyId a,BodyId b,Vec2 start,Vec2 end,float hz,float ratio) {
    finite(hz); finite(ratio);
    if(a==b || hz<0 || ratio<0 || length(end-start)<b2_linearSlop*p_->scale)
        throw std::invalid_argument("Invalid link");
    b2DistanceJointDef link;
    link.Initialize(p_->get(a),p_->get(b),box(start,p_->scale),box(end,p_->scale));
    if(hz>0) {
        link.minLength=b2_linearSlop;
        link.maxLength=FLT_MAX;
        b2LinearStiffness(link.stiffness,link.damping,hz,ratio,link.bodyA,link.bodyB);
    }
    JointId id{p_->nextJoint++,p_->owner};
    p_->joints[id.id]=p_->world.CreateJoint(&link);
    return id;
}
JointId Physics2D::hinge(BodyId a,BodyId b,Vec2 anchor) {
    if(a==b) throw std::invalid_argument("A hinge requires two distinct bodies");
    b2RevoluteJointDef link;
    link.Initialize(p_->get(a),p_->get(b),box(anchor,p_->scale));
    JointId id{p_->nextJoint++,p_->owner};
    p_->joints[id.id]=p_->world.CreateJoint(&link);
    return id;
}
bool Physics2D::unlink(JointId id) {
    if(id.owner!=p_->owner) return false;
    auto it=p_->joints.find(id.id);
    if(it==p_->joints.end()) return false;
    p_->world.DestroyJoint(it->second);
    p_->joints.erase(it);
    return true;
}
void Physics2D::step(float dt,int n) {
    positive(dt);
    if(n<1 || n>128) throw std::invalid_argument("Expected 1-128 substeps");
    p_->world.SetAutoClearForces(false);
    for(int i=0;i<n;++i) p_->world.Step(dt/n,8,3);
    p_->world.ClearForces();
    // DestroyBody can emit EndContact outside Step. Publish those events
    // together with contacts from all substeps and retain them for one tick.
    p_->contacts.swap(p_->pending);
    p_->pending.clear();
}
void Physics2D::step(World& w,float dt,int n) {
    std::vector<BodyId> removed;
    for(auto& [id,b]:p_->bodies) if(b.entity) {
        if(!w.owns(b.entity)) throw std::invalid_argument("Physics step uses a different world");
        auto* binding=w.find<RigidBody>(b.entity);
        if(!binding || binding->id!=b.id) {removed.push_back(b.id);continue;}
        if(w.parent(b.entity)) throw std::logic_error("Physics bodies must remain root entities");
        if(b.body->GetType()!=b2_dynamicBody) {
            auto& t=w.get<Transform>(b.entity);
            auto pos=position(b.id);
            if(t.position.x!=pos.x || t.position.y!=pos.y || angle(b.id)!=t.rotation)
                teleport(b.id,t.position,t.rotation);
        }
    }
    for(auto id:removed) discard(id);
    step(dt,n);
    for(auto& [id,b]:p_->bodies) if(b.entity && b.body->GetType()!=b2_staticBody) {
        auto& t=w.get<Transform>(b.entity);
        t.position=position(b.id);
        t.rotation=angle(b.id);
    }
    for(auto& contact:p_->contacts) w.events.post(contact);
}
std::span<const Contact> Physics2D::contacts() const { return p_->contacts; }
std::optional<RayHit> Physics2D::ray(Vec2 from,Vec2 to,uint16_t mask,bool sensors) const {
    struct Cast final : b2RayCastCallback {
        uint16_t mask;
        bool sensors;
        float scale;
        std::optional<RayHit> hit;
        float ReportFixture(b2Fixture* fixture,const b2Vec2& point,const b2Vec2& normal,float fraction) override {
            if((fixture->IsSensor() && !sensors) || !(mask&fixture->GetFilterData().categoryBits)) return -1;
            auto& b=binding(fixture->GetBody());
            hit=RayHit{b.id,b.entity,pixel(point,scale),pixel(normal),fraction};
            return fraction;
        }
    } cast;
    if(length(to-from)<1e-6f) return {};
    cast.mask=mask;
    cast.sensors=sensors;
    cast.scale=p_->scale;
    p_->world.RayCast(&cast,box(from,p_->scale),box(to,p_->scale));
    return cast.hit;
}
std::vector<BodyId> Physics2D::query(Vec2 min,Vec2 max,uint16_t mask) const {
    if(min.x>=max.x || min.y>=max.y) throw std::invalid_argument("Invalid query bounds");
    struct Query final : b2QueryCallback {
        uint16_t mask;
        b2PolygonShape region;
        b2Transform identity;
        std::vector<BodyId> ids;
        bool ReportFixture(b2Fixture* fixture) override {
            if(!(mask&fixture->GetFilterData().categoryBits)) return true;
            auto& b=binding(fixture->GetBody());
            if(b2TestOverlap(&region,0,fixture->GetShape(),0,identity,b.body->GetTransform()))
                ids.push_back(b.id);
            return true;
        }
    } query;
    auto a=box(min,p_->scale),b=box(max,p_->scale);
    query.mask=mask;
    query.identity.SetIdentity();
    query.region.SetAsBox((b.x-a.x)*.5f,(b.y-a.y)*.5f,.5f*(a+b),0);
    p_->world.QueryAABB(&query,{a,b});
    std::sort(query.ids.begin(),query.ids.end(),[](auto a,auto b){return a.id<b.id;});
    query.ids.erase(std::unique(query.ids.begin(),query.ids.end()),query.ids.end());
    return query.ids;
}
void Physics2D::debug(Canvas& c,Camera cam) const {
    auto screen=[&](b2Vec2 v){return cam.screen(pixel(v,p_->scale));};
    auto line=[&](Point a,Point b,Color color){c.line(a.x,a.y,b.x,b.y,color);};
    for(auto& [_,b]:p_->bodies) for(auto* f=b.body->GetFixtureList();f;f=f->GetNext()) {
        auto shape=f->GetShape();
        Color color=f->IsSensor()?rgb(0xefe777):b.body->IsAwake()?rgb(0x5dffad):rgb(0x6999ff);
        auto world=[&](b2Vec2 v){return screen(b.body->GetWorldPoint(v));};
        if(shape->GetType()==b2Shape::e_circle) {
            auto* circle=static_cast<const b2CircleShape*>(shape);
            Point prev{};
            for(int i=0;i<=24;++i) {
                float a=i*(b2_pi/12);
                auto p=world(circle->m_p+circle->m_radius*b2Vec2(std::cos(a),std::sin(a)));
                if(i) line(prev,p,color);
                prev=p;
            }
        } else {
            auto* poly=static_cast<const b2PolygonShape*>(shape);
            for(int i=0;i<poly->m_count;++i)
                line(world(poly->m_vertices[i]),world(poly->m_vertices[(i+1)%poly->m_count]),color);
        }
    }
    for(auto& [_,j]:p_->joints) line(screen(j->GetAnchorA()),screen(j->GetAnchorB()),rgb(0xffab93));
}
} // namespace px
