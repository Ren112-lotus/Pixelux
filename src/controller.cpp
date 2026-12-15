#include <pixelux/controller.hpp>
#include <unordered_set>

namespace px {
namespace {
constexpr float epsilon=.0001f;
bool finite(Vec2 v) {return std::isfinite(v.x)&&std::isfinite(v.y);}
bool slope(PlatformKind k) {return k==PlatformKind::Ascending || k==PlatformKind::Descending;}
float approach(float a,float b,float step) {return a+std::clamp(b-a,-step,step);}
}
float Platform::top(float x,float t) const {
    auto p=position+delta*t;
    if(!slope(kind)) return p.y;
    float u=std::clamp((x-p.x)/size.x,0.f,1.f);
    return p.y+size.y*(kind==PlatformKind::Ascending?1-u:u);
}
Vec2 Platform::normal() const {
    if(!slope(kind)) return {0,-1};
    return normalized({kind==PlatformKind::Ascending?-size.y:size.y,-size.x});
}
PlatformInput PlatformInput::actions(const ActionMap& map) {
    return {map["move"].value,map["jump"].pressed,map["jump"].down,map["drop"].pressed};
}
void PlatformController::teleport(Vec2 p) {
    if(!finite(p)) throw std::invalid_argument("Invalid player position");
    body.position=p;body.velocity={};state_={};grace_=queue_=drop_=0;air_=0;ignore_=0;rising_=false;
}
const PlatformState& PlatformController::step(float dt,PlatformInput input,std::span<const Platform> platforms) {
    auto& v=body.velocity;auto& pos=body.position;const auto& t=tuning;
    if(!(dt>0 && dt<=.25f) || !std::isfinite(input.move) || !finite(pos) || !finite(v) ||
       !finite(body.size) || body.size.x<=0 || body.size.y<=0 || t.jumpCut>1)
        throw std::invalid_argument("Invalid platform controller step");
    for(float k:{t.speed,t.acceleration,t.braking,t.airAcceleration,t.gravity,t.terminal,t.jumpSpeed,t.jumpCut,
                 t.coyote,t.jumpBuffer,t.dropTime,t.groundSnap})
        if(!(k>=0 && std::isfinite(k))) throw std::invalid_argument("Invalid movement settings");
    const Platform* support=nullptr;
    std::unordered_set<uint32_t> ids;
    float movement=0;
    for(auto& p:platforms) {
        if(!p.id || !ids.insert(p.id).second || !finite(p.position) || !finite(p.size) || !finite(p.delta) ||
           !(p.size.x>0 && p.size.y>0)) throw std::invalid_argument("Invalid or duplicate platform");
        if(state_.ground==p.id) support=&p;
        movement=std::max(movement,length(p.delta));
    }
    // Bound horizontal advances on ramps. Flat floors, walls and ceilings
    // use relative edge crossings and work even when thinner than one pixel.
    float speed=std::max({std::abs(v.x),std::abs(v.y),t.speed,t.jumpSpeed,t.terminal});
    float budget=std::ceil((speed*dt+2*movement)/std::min(2.f,body.size.x*.5f));
    if(!(budget<=4096)) throw std::length_error("Platform displacement too large");
    int steps=std::max(1,int(budget));
    bool wasGrounded=state_.ground!=0;
    state_={};
    drop_=std::max(0.f,drop_-dt);
    if(drop_==0) ignore_=0;
    if(support) {grace_=t.coyote;air_=0;}
    else grace_=std::max(0.f,grace_-dt);
    queue_=input.jump?t.jumpBuffer:std::max(0.f,queue_-dt);
    bool requested=input.jump||queue_>0;
    if(input.drop && support && support->kind==PlatformKind::OneWay) {
        ignore_=support->id;drop_=t.dropTime;
        support=nullptr;grace_=queue_=0;requested=false;
        v.y=std::max(v.y,24.f);state_.dropped=true;
    }
    float axis=std::clamp(input.move,-1.f,1.f);
    float rate=support?(axis==0?t.braking:t.acceleration):t.airAcceleration;
    v.x=approach(v.x,axis*t.speed,dt*rate);
    auto jump=[&] {
        v.y=-t.jumpSpeed;
        rising_=true;grace_=queue_=0;state_.jumped=true;
        support=nullptr;
    };
    if(requested && (support || grace_>0 || air_<t.airJumps)) {
        if(!support && grace_==0) ++air_;
        jump();
    }
    if(rising_ && !input.held && v.y<0) {
        v.y*=t.jumpCut;
        rising_=false;
    }
    v.y=std::min(t.terminal,v.y+t.gravity*dt);
    if(v.y>=0) rising_=false;
    const float w=body.size.x,h=body.size.y;
    for(int sub=0;sub<steps;++sub) {
        float a=float(sub)/steps,b=float(sub+1)/steps;
        Vec2 carry=support?support->delta/float(steps):Vec2{};
        Vec2 old=pos,next=pos+v*(dt/steps)+carry;
        float feet=pos.y+h;
        for(auto& p:platforms) {
            if(p.kind==PlatformKind::OneWay || &p==support) continue;
            auto start=p.position+p.delta*a,end=p.position+p.delta*b;
            if(old.y>=start.y+p.size.y-epsilon) continue;
            bool right=old.x+w<=start.x+epsilon && next.x+w>end.x;
            bool left=old.x>=start.x+p.size.x-epsilon && next.x<end.x+p.size.x;
            if(!right && !left) continue;
            float wall=p.top(start.x+(right?0:p.size.x),a);
            // Feet follow the center of a ramp. Its upper seam can meet a
            // neighboring horizontal floor before the trailing foot catches up.
            float seam=0;
            if(support&&slope(support->kind)) {
                float stepX=std::abs(next.x-old.x-carry.x);
                seam=(w*.5f+stepX)*support->size.y/support->size.x;
            }
            if(feet<=wall+seam+epsilon) continue;
            next.x=right?end.x-w:end.x+p.size.x;
            (right?state_.contact.right:state_.contact.left)=true;
            v.x=0;
        }
        const Platform* floor=nullptr;
        const Platform* ramp=nullptr;
        float low=next.y+h,high=next.y;
        bool ceiling=false;
        for(auto& p:platforms) {
            if(p.id==ignore_) continue;
            auto start=p.position+p.delta*a,end=p.position+p.delta*b;
            if(next.x+w<=end.x+epsilon || next.x>=end.x+p.size.x-epsilon) continue;
            if(p.kind!=PlatformKind::OneWay && old.y>=start.y+p.size.y-epsilon && next.y<end.y+p.size.y) {
                high=std::max(high,end.y+p.size.y);ceiling=true;
            }
            float before=p.top(old.x+w*.5f,a),after=p.top(next.x+w*.5f,b);
            float snap=support?t.groundSnap:0;
            if(feet>before+epsilon || next.y+h+snap<after-epsilon) continue;
            if(!support && next.y-old.y<after-before-epsilon) continue;
            if(slope(p.kind) && next.x+w*.5f>=end.x && next.x+w*.5f<=end.x+p.size.x &&
               (!ramp || after<ramp->top(next.x+w*.5f,b))) ramp=&p;
            if(!floor || after<low || (after==low && &p==support)) {low=after;floor=&p;}
        }
        // When the middle of the foot crosses a connected lip, follow
        // the downhill slope instead of hanging on the trailing corner.
        if(floor && ramp && !slope(floor->kind)) {
            auto f=floor->position+floor->delta*b,r=ramp->position+ramp->delta*b;
            bool toRight=std::abs(f.x+floor->size.x-r.x)<epsilon && ramp->kind==PlatformKind::Descending;
            bool toLeft=std::abs(r.x+ramp->size.x-f.x)<epsilon && ramp->kind==PlatformKind::Ascending;
            if((toLeft||toRight) && std::abs(f.y-r.y)<epsilon) {
                floor=ramp;low=ramp->top(next.x+w*.5f,b);
            }
        }
        if(ceiling) {next.y=high;v.y=0;rising_=false;state_.contact.above=true;}
        if(floor) {
            if(ceiling && high+h>low+epsilon) state_.crushed=true;
            next.y=low-h;v.y=0;rising_=false;
        }
        pos=next;support=floor;
        if(state_.contact.left && state_.contact.right) state_.crushed=true;
    }
    if(support) {
        grace_=t.coyote;air_=0;
        state_.landed=!wasGrounded;
        if(requested && !state_.jumped) jump();
        else {
            state_.contact.below=true;
            state_.ground=support->id;
            state_.normal=support->normal();
        }
    }
    return state_;
}
void PlatformController::debug(Canvas& c,std::span<const Platform> platforms,Camera camera) const {
    auto line=[&](Vec2 a,Vec2 b,Color ink) {
        auto u=camera.screen(a),v=camera.screen(b);
        c.line(u.x,u.y,v.x,v.y,ink);
    };
    for(auto& p:platforms) {
        auto a=p.position+p.delta,b=a+p.size;
        auto ink=p.id==state_.ground?rgb(0xffda55):rgb(0x43eecc);
        Vec2 l{a.x,p.top(a.x,1)},r{b.x,p.top(b.x,1)};
        line(l,r,ink);
        if(p.kind!=PlatformKind::OneWay) {
            line(l,{a.x,b.y},ink);line({a.x,b.y},b,ink);line(r,b,ink);
        }
    }
    auto a=body.position,b=a+body.size;
    auto ink=rgb(0xff67a4);
    line(a,{b.x,a.y},ink);line({b.x,a.y},b,ink);line(b,{a.x,b.y},ink);line({a.x,b.y},a,ink);
    Vec2 foot{a.x+body.size.x*.5f,b.y};
    if(state_.ground) line(foot,foot+state_.normal*10,ink);
}
} // namespace px
