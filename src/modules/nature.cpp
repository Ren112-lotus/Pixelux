#include <pixelux/nature.hpp>
#include <climits>
#include <stdexcept>
#include <unordered_map>

namespace px {
namespace {
size_t cellCount(Size s) {
    if(!validResolution(s)) throw std::invalid_argument("Invalid environment grid");
    return size_t(s.w)*s.h;
}
void validStep(float dt) {
    if(!(dt>=0 && dt<=1)) throw std::invalid_argument("Use a fixed simulation step of at most 1 second");
}
float saturate(float x){return std::clamp(x,0.f,1.f);}
Vec2 limit(Vec2 v,float cap) {float n=length(v);return n>cap && n>0?v*(cap/n):v;}
Color tintColor(Color source,Color tint) {
    Color out=0;
    for(int shift=0;shift<=24;shift+=8)
        out|=((((source>>shift)&255)*((tint>>shift)&255)+127)/255)<<shift;
    return out;
}
}
WindField::WindField(Size s,float cell):size_(s),cell_(cell),air_(cellCount(s)),next_(air_.size()),walls_(air_.size()) {
    if(!(cell>0 && std::isfinite(cell))) throw std::invalid_argument("Invalid cell size");
}
void WindField::obstacle(int x,int y,bool blocked) {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) throw std::out_of_range("Wind cell");
    walls_[x+y*size_.w]=blocked;
    if(blocked) air_[x+y*size_.w]={};
}
void WindField::gust(Vec2 pos,float radius,Vec2 v) {
    if(!(radius>0)) throw std::invalid_argument("Invalid gust radius");
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        size_t i=y*size_.w+x;
        auto offset=Vec2{x+.5f,y+.5f}*cell_-pos;
        if(!walls_[i]) air_[i]=air_[i]+v*saturate(1-length(offset)/radius);
    }
}
Vec2 WindField::at(Vec2 p) const {
    float x=std::clamp(p.x/cell_-.5f,0.f,float(size_.w-1));
    float y=std::clamp(p.y/cell_-.5f,0.f,float(size_.h-1));
    if(!std::isfinite(x) || !std::isfinite(y)) throw std::invalid_argument("Invalid field position");
    int x0=int(x),y0=int(y),x1=std::min(x0+1,size_.w-1),y1=std::min(y0+1,size_.h-1);
    auto row=[&](int j){return air_[j*size_.w+x0]*(1-(x-x0))+air_[j*size_.w+x1]*(x-x0);};
    return row(y0)*(1-(y-y0))+row(y1)*(y-y0);
}
void WindField::advance(float dt) {
    validStep(dt);
    time_+=dt;
    float follow=1-std::exp(-dt*2.5f);
    auto wall=[&](int x,int y){return unsigned(x)<unsigned(size_.w) && unsigned(y)<unsigned(size_.h) && walls_[y*size_.w+x];};
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=y*size_.w+x;
        if(walls_[i]) {next_[i]={};continue;}
        Vec2 p=Vec2{x+.5f,y+.5f}*cell_;
        Vec2 v=at(p-limit(air_[i]*dt,cell_))*(1-follow)+source.at(p,time_)*follow;
        if(wall(x+(v.x>0?1:-1),y)) v.x=0;
        if(wall(x,y+(v.y>0?1:-1))) v.y=0;
        next_[i]=v;
    }
    next_.swap(air_);
}
void Vegetation::touch(Vec2 pos,float radius,Vec2 velocity) {
    if(!(radius>0)) throw std::invalid_argument("Invalid vegetation contact radius");
    for(auto& b:blades) {
        float t=saturate(1-length(b.root-pos)/radius);
        float away=b.root.x>=pos.x?1.f:-1.f;
        b.speed+=(velocity.x+.35f*away*length(velocity))*t*b.flexibility;
    }
}
void Vegetation::advance(const WindField& wind,float dt) {
    validStep(dt);
    int n=std::max(1,int(std::ceil(dt*120)));
    float step=dt/n;
    for(auto& b:blades) {
        if(!(b.height>0)) throw std::invalid_argument("Invalid blade length");
        auto target=std::clamp(wind.at(b.root).x*.012f*b.flexibility,-.8f,.8f)*b.height;
        for(int i=0;i<n;++i) {
            b.speed+=((target-b.displacement)*102-11*b.speed)*step;
            b.displacement=std::clamp(b.displacement+b.speed*step,-.95f*b.height,.95f*b.height);
        }
    }
}
Vec2 Vegetation::tip(size_t i) const {
    auto& b=blades.at(i);
    return b.root+Vec2{b.displacement,-std::sqrt(std::max(0.f,b.height*b.height-b.displacement*b.displacement))};
}
void Vegetation::draw(Canvas& c,Camera cam,Color tint) const {
    for(size_t i=0;i<blades.size();++i) {
        auto& b=blades[i];
        auto a=cam.screen(b.root),m=cam.screen(b.root+Vec2{.25f*b.displacement,-.47f*b.height}),z=cam.screen(tip(i));
        c.line(a.x,a.y,m.x,m.y,tintColor(b.base,tint));
        c.line(m.x,m.y,z.x,z.y,tintColor(b.tip,tint));
    }
}
GroundCover::GroundCover(Size s):size_(s),ground_(cellCount(s)),delta_(ground_.size()) {}
Ground& GroundCover::at(int x,int y) {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) throw std::out_of_range("Ground cell");
    return ground_[y*size_.w+x];
}
const Ground& GroundCover::at(int x,int y) const {return const_cast<GroundCover*>(this)->at(x,y);}
void GroundCover::advance(float dt,Precipitation p,float temperature) {
    validStep(dt);
    std::fill(delta_.begin(),delta_.end(),0);
    for(auto& c:ground_) {
        float exposure=saturate(c.exposure);
        c.snow+=dt*std::max(p.snow,0.f)*exposure;
        float thaw=std::min(c.snow,dt*std::max(0.f,melt*temperature));
        c.snow-=thaw;
        c.water=std::max(0.f,c.water+thaw+dt*(exposure*std::max(0.f,p.rain)-evaporation));
        c.imprint=std::max(0.f,c.imprint-dt*(recovery+p.snow*exposure));
    }
    // Pairwise fluxes use the previous water level. At most a quarter of
    // a cell's water can leave through any single edge.
    auto edge=[&](int a,int b){
        auto& x=ground_[a];auto& y=ground_[b];
        float difference=x.height+x.water-y.height-y.water;
        float flux=std::clamp(difference*saturate(dt*flow)*.25f,-y.water*.25f,x.water*.25f);
        delta_[a]-=flux;delta_[b]+=flux;
    };
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=y*size_.w+x;
        if(x+1<size_.w) edge(i,i+1);
        if(y+1<size_.h) edge(i,i+size_.w);
    }
    for(size_t i=0;i<ground_.size();++i) ground_[i].water=std::max(0.f,ground_[i].water+delta_[i]);
}
void GroundCover::press(Vec2 center,Vec2 radius,float depth) {
    if(!(radius.x>0 && radius.y>0)) throw std::invalid_argument("Invalid footprint");
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        float dx=(x+.5f-center.x)/radius.x,dy=(y+.5f-center.y)/radius.y;
        if(dx*dx+dy*dy<=1) at(x,y).imprint=std::max(at(x,y).imprint,saturate(depth));
    }
}
void GroundCover::stamp(const Sprite& sole,Point p,float depth) {
    if(sole.w<0 || sole.h<0 || sole.pixels.size()!=size_t(sole.w)*sole.h) throw std::invalid_argument("Invalid stamp");
    for(int y=0;y<sole.h;++y) for(int x=0;x<sole.w;++x) {
        int64_t tx=int64_t(p.x)+x,ty=int64_t(p.y)+y;
        if(tx<0 || ty<0 || tx>=size_.w || ty>=size_.h) continue;
        auto& cell=at(int(tx),int(ty));
        float weight=(sole.pixels[size_t(y)*sole.w+x]>>24)/255.f;
        cell.imprint=std::max(cell.imprint,saturate(depth*weight));
    }
}
Sprite GroundCover::puddles(float threshold) const {
    Sprite out{size_.w,size_.h,{}};
    out.pixels.reserve(ground_.size());
    for(auto& c:ground_) out.pixels.push_back(c.water>threshold?rgb(0xffffff):0);
    return out;
}
void GroundCover::draw(Canvas& target,Point origin,Color wet,Color snow) const {
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        auto& c=at(x,y);
        int u=x+origin.x,v=y+origin.y;
        if(c.water>0) target.pixel(u,v,alpha(wet,unsigned((wet>>24)*saturate(c.water))));
        if(c.snow>0) target.pixel(u,v,alpha(snow,unsigned((snow>>24)*saturate(c.snow)*(1-.85f*c.imprint))));
        if(c.imprint>0) target.pixel(u,v,rgb(0x13152c,unsigned(80*c.imprint)));
    }
}
Color cycleColor(std::span<const Color> colors,float phase) {
    if(colors.empty() || !std::isfinite(phase)) throw std::invalid_argument("Invalid color cycle");
    double at=(double(phase)-std::floor(double(phase)))*colors.size();
    size_t i=size_t(at);
    return mix(colors[i%colors.size()],colors[(i+1)%colors.size()],float(at-i));
}
void Flock::advance(float dt,const std::function<Vec2(const Agent&)>& steering) {
    validStep(dt);
    auto cfg=settings;
    if(!(cfg.radius>0 && cfg.separation>=0 && cfg.speed>=0 && cfg.maxForce>=0))
        throw std::invalid_argument("Invalid flock settings");
    std::unordered_map<uint64_t,std::vector<size_t>> hash;
    auto cell=[&](Vec2 p) {
        double x=std::floor(double(p.x)/cfg.radius),y=std::floor(double(p.y)/cfg.radius);
        if(!(x>INT_MIN && x<INT_MAX && y>INT_MIN && y<INT_MAX)) throw std::out_of_range("Agent position");
        return Point{int(x),int(y)};
    };
    auto key=[](int x,int y){return uint64_t(uint32_t(x))<<32|uint32_t(y);};
    for(size_t i=0;i<agents.size();++i) {
        auto p=cell(agents[i].position);
        hash[key(p.x,p.y)].push_back(i);
    }
    velocities_.resize(agents.size());
    for(size_t i=0;i<agents.size();++i) {
        auto& a=agents[i];
        auto p=cell(a.position);
        Vec2 avoid{},mean{},align{};
        int count=0;
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx) {
            auto it=hash.find(key(p.x+dx,p.y+dy));
            if(it==hash.end()) continue;
            for(auto j:it->second) if(i!=j && agents[j].group==a.group) {
                Vec2 delta=agents[j].position-a.position;
                float d=length(delta);
                if(d>cfg.radius) continue;
                if(d<cfg.separation) avoid=avoid-normalized(delta)*(cfg.separation-d);
                mean=mean+delta;
                align=align+agents[j].velocity;
                ++count;
            }
        }
        Vec2 force=steering?steering(a):Vec2{};
        if(count) force=force+avoid*cfg.avoid+mean*(cfg.gather/count)+(align/float(count)-a.velocity)*cfg.align;
        velocities_[i]=limit(a.velocity+limit(force,cfg.maxForce)*dt,cfg.speed);
    }
    for(size_t i=0;i<agents.size();++i) {
        agents[i].velocity=velocities_[i];
        agents[i].position=agents[i].position+velocities_[i]*dt;
    }
}
WaterInteraction::WaterInteraction(Rect area,Size size):area_(area),wave_(size) {
    if(area.w<=0 || area.h<=0) throw std::invalid_argument("Invalid interaction area");
}
bool WaterInteraction::move(Vec2 prev,Vec2 now,float dt,float radius) {
    validStep(dt);
    if(dt==0 || !(radius>0)) return false;
    bool cross=(prev.y<area_.y)!=(now.y<area_.y);
    auto delta=now-prev;
    auto pos=cross?prev+delta*((area_.y-prev.y)/delta.y):now;
    float u=(pos.x-area_.x)/area_.w,v=(pos.y-area_.y)/area_.h;
    if(u<0 || u>=1 || (!cross && (v<0 || v>=1))) return false;
    float speed=std::min(length(delta)/dt,400.f);
    if(speed==0) return false;
    auto size=wave_.size();
    float r=std::max(1.5f,radius*size.w/area_.w);
    wave_.disturb({u*(size.w-1),std::max(1.f,saturate(v)*(size.h-1))},r,speed*(cross?.026f:.002f));
    if(cross) {
        if(rings_.size()>=Frame::maxRipples) rings_.erase(rings_.begin());
        rings_.push_back({pos,radius,std::min(speed*.025f,7.f),radius+2,8});
    }
    return cross;
}
void WaterInteraction::advance(float dt) {
    validStep(dt);
    wave_.advance(dt);
    for(auto& r:rings_) { r.radius+=dt*57; r.amplitude*=std::exp(-2.6f*dt); }
    std::erase_if(rings_,[](auto& r){return r.amplitude<.05f;});
}
void WaterInteraction::apply(Frame& f) const {
    f.waves(wave_);
    for(auto& r:rings_) {
        if(f.ripples().size()>=Frame::maxRipples) break;
        f.ripple(r);
    }
}
} // namespace px
