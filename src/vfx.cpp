#include <pixelux/vfx.hpp>
#include <numbers>

namespace px {
namespace {
float unit(uint32_t value) {
    value=(value^(value>>16))*0x7feb352d;
    value=(value^(value>>15))*0x846ca68b;
    return float((value^(value>>16))>>8)/16777216.f;
}
float saturate(float v) {return std::clamp(v,0.f,1.f);}
Color faded(Color c,float f) { return alpha(c,unsigned((c>>24)*saturate(f))); }
constexpr float tau=2*std::numbers::pi_v<float>;
void segment(Canvas& c,Vec2 a,Vec2 b,Color color) {
    auto u=snap(a),v=snap(b);
    c.line(u.x,u.y,v.x,v.y,color);
}
} // namespace

bool ParticleSystem::emit(Particle p) {
    if(particles_.size()>=capacity_ || p.lifetime<=0) return false;
    particles_.push_back(p);
    return true;
}
void ParticleSystem::clear() {
    particles_.clear();
    clock_=0;
}
Collider ParticleSystem::floor(float y) {
    return [=](Vec2 from,Vec2 to)->std::optional<Collision>{
        if(from.y>y || to.y<y || to.y<=from.y) return std::nullopt;
        float t=(y-from.y)/(to.y-from.y);
        return Collision{from+(to-from)*t,{0,-1}};
    };
}
void ParticleSystem::update(float dt) {
    if(dt<=0) return;
    clock_+=dt;
    std::vector<Particle> expired;
    for(auto& p:particles_) {
        p.age+=dt;
        if(p.age>=p.lifetime) {
            if(onDeath) expired.push_back(p);
            continue;
        }
        Vec2 force=gravity;
        if(field) force=force+field(p.position,clock_);
        p.velocity=(p.velocity+force*dt)*std::exp(-std::max(0.f,p.drag)*dt);
        Vec2 next=p.position+p.velocity*dt;
        if(collider) if(auto hit=collider(p.position,next)) {
            auto n=normalized(hit->normal);
            next=hit->point+n*.001f;
            float vn=dot(p.velocity,n);
            if(vn<0) p.velocity=p.velocity-n*((1+p.bounce)*vn);
        }
        p.position=next;
    }
    std::erase_if(particles_,[](const Particle& p){return p.age>=p.lifetime;});
    for(const auto& p:expired) if(onDeath) onDeath(p,*this);
}
void ParticleSystem::fragment(const Sprite& img,Vec2 origin,int step,float speed,uint32_t seed) {
    if(img.w<=0 || img.h<=0 || img.pixels.size()!=size_t(img.w)*img.h || step<1) return;
    Vec2 center{img.w*.5f,img.h*.5f};
    for(int y=0;y<img.h;y+=step) for(int x=0;x<img.w;x+=step) {
        Color color=img.pixels[y*img.w+x];
        if(!(color>>24))continue;
        Vec2 offset{x+step*.5f,y+step*.5f};
        Vec2 dir=normalized(offset-center+Vec2{unit(seed)*7-3.5f,unit(seed+1)*7-3.5f});
        Particle p;
        p.position=origin+offset;
        p.velocity=dir*speed*(.25f+unit(seed+2)*.85f);
        p.size=float(step); p.start=color; p.end=alpha(color,0);
        p.lifetime=.75f+unit(seed+3)*1.35f;
        seed+=4;
        if(!emit(p)) return;
    }
}
void ParticleSystem::draw(Frame& f) const {
    for(const auto& p:particles_) {
        float age=saturate(p.age/p.lifetime);
        Color c=mix(p.start,p.end,age);
        int size=std::max(1,int(std::round(p.size)));
        Point center=snap(p.position);
        Rect bounds{center.x-size/2,center.y-size/2,size,size};
        f.canvas.rect(bounds.x,bounds.y,size,size,c);
        if(!lit || p.emission>0) {
            auto& map=f.surface();
            Surface s=map.get(center.x,center.y);
            if(!lit) s.lightMask=0;
            if(p.emission>0) {
                s.emission=c;
                s.radiance=p.emission*(c>>24)/255.f;
            }
            map.fill(bounds,s);
        }
    }
}

void ribbon(Canvas& c,std::span<const TrailPoint> path) {
    if(path.size()<2) return;
    auto section=[&](size_t i) {
        Vec2 a=path[i?i-1:i].position,b=path[std::min(i+1,path.size()-1)].position;
        Vec2 normal=normalized({a.y-b.y,b.x-a.x});
        Vec2 side=normal*(std::max(0.f,path[i].width)*.5f);
        return std::array<Point,2>{snap(path[i].position+side),snap(path[i].position-side)};
    };
    auto last=section(0);
    for(size_t i=1;i<path.size();++i) {
        auto current=section(i);
        auto color=mix(path[i-1].color,path[i].color,.5f);
        if(path[i].width<=1 && path[i-1].width<=1)
            segment(c,path[i-1].position,path[i].position,color);
        else c.polygon({last[0],current[0],current[1],last[1]},color);
        last=current;
    }
}
void Trail::push(Vec2 p,float time) {
    if(!points_.empty() && time<points_.back().time) clear();
    while(!points_.empty() && time-points_.front().time>duration) points_.pop_front();
    if(!points_.empty() && time==points_.back().time) points_.back().position=p;
    else points_.push_back({p,time});
}
void Trail::draw(Canvas& c,float time,float width,Color head,Color tail) const {
    if(duration<=0) return;
    std::vector<TrailPoint> path;
    path.reserve(points_.size());
    for(const auto& sample:points_) {
        float t=saturate((time-sample.time)/duration);
        if(t<1) path.push_back({sample.position,width*(1-t),mix(head,tail,t)});
    }
    ribbon(c,path);
}
void Afterimages::push(const Sprite& image,Point pos,float time) {
    if(!history_.empty() && time<history_.back().time) clear();
    while(!history_.empty() && (history_.size()>=capacity || time-history_.front().time>duration))
        history_.pop_front();
    if(capacity) history_.push_back({image,pos,time});
}
void Afterimages::draw(Canvas& c,float time,float opacity) const {
    if(duration<=0) return;
    for(const auto& sample:history_) {
        float age=saturate((time-sample.time)/duration);
        Composite style;
        style.opacity=(1-age)*opacity;
        if(age<1) composite(c,sample.image,sample.position,style);
    }
}
void lightning(Frame& f,Vec2 from,Vec2 to,float jitter,Color tint,uint32_t seed) {
    // Recursively displace bolt midpoints, then branch at a few major bends.
    auto split=[&](auto&& self,Vec2 a,Vec2 b,float amount,int depth,bool primary)->void {
        Vec2 v=b-a;
        if(depth==0 || length(v)<3) {
            segment(f.canvas,a+Vec2{1,0},b+Vec2{1,0},faded(tint,.49f));
            segment(f.canvas,a,b,primary?rgb(0xe7ffff):tint);
            return;
        }
        Vec2 mid=(a+b)*.5f+normalized({-v.y,v.x})*(amount*(unit(++seed)*2-1));
        if(primary && depth>=3) f.light({mid.x,mid.y,17+amount,tint,.73f});
        if(primary && depth>=3 && unit(++seed)<.54f) {
            float dx=(unit(++seed)-.5f)*2.6f*length(v);
            self(self,mid,mid+Vec2{dx,v.y*.84f},amount*.68f,depth-1,false);
        }
        self(self,a,mid,amount*.56f,depth-1,primary);
        self(self,mid,b,amount*.56f,depth-1,primary);
    };
    split(split,from,to,jitter,7,true);
}
void shockwave(Frame& f,Vec2 center,float radius,float width,Color tint,float strength) {
    if(radius<=0 || width<=0) return;
    float h=float(f.canvas.height());
    f.fx.warp.center={center.x/f.canvas.width(),center.y/h};
    f.fx.warp.waveRadius=radius/h;
    f.fx.warp.waveWidth=width/h;
    f.fx.warp.shockwave=strength;
    int n=std::clamp(int(radius*3.4f),24,2048);
    for(int ring=0;ring<3;++ring) {
        float r=radius-ring*width*.18f;
        Vec2 last=center+Vec2{r,0};
        for(int j=1;j<=n;++j) {
            float angle=tau*j/n;
            Vec2 next=center+Vec2{std::cos(angle),std::sin(angle)}*r;
            segment(f.canvas,last,next,faded(tint,strength/(1+ring*2)));
            last=next;
        }
    }
}
} // namespace px
