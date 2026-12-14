#include <pixelux/fluid.hpp>
#include <stdexcept>

namespace px {
namespace {
void finite(Vec2 p) {
    if(!std::isfinite(p.x) || !std::isfinite(p.y)) throw std::invalid_argument("Invalid fluid vector");
}
void rate(float x) {
    if(!(std::isfinite(x) && x>=0)) throw std::invalid_argument("Invalid fluid coefficient");
}
}
FluidGrid::FluidGrid(Size s):size_(s) {
    if(!validResolution(s) || s.w<2 || s.h<2) throw std::invalid_argument("Invalid fluid grid");
    stride_=s.w+2;
    size_t total=size_t(stride_)*(s.h+2);
    wall_.assign(total,1);
    for(int y=0;y<s.h;++y) std::fill_n(wall_.data()+index(0,y),s.w,0);
    for(auto* grid:{&u_,&v_,&ink_,&heat_,&nextU_,&nextV_,&nextInk_,&nextHeat_}) grid->resize(total);
}
void FluidGrid::clear() {
    for(auto* grid:{&u_,&v_,&ink_,&heat_}) std::fill(grid->begin(),grid->end(),0);
}
bool FluidGrid::blocked(int x,int y) const {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) return true;
    return wall_[index(x,y)];
}
void FluidGrid::solid(int x,int y,bool block) {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) throw std::out_of_range("Fluid cell");
    int i=index(x,y);
    wall_[i]=block;
    if(block) {
        ink_[i]=heat_[i]=0;
        u_[i]=u_[i+1]=v_[i]=v_[i+stride_]=0;
    }
}
void FluidGrid::inject(Vec2 c,float r,Vec2 speed,float dye,float heat) {
    finite(c); finite(speed); rate(r); rate(dye);
    if(!std::isfinite(heat) || r==0) throw std::invalid_argument("Invalid fluid source");
    int x0=int(std::clamp(c.x-r,0.f,float(size_.w)));
    int y0=int(std::clamp(c.y-r,0.f,float(size_.h)));
    int x1=int(std::clamp(std::ceil(c.x+r),0.f,float(size_.w)));
    int y1=int(std::clamp(std::ceil(c.y+r),0.f,float(size_.h)));
    for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        Vec2 p=(Vec2{x+.5f,y+.5f}-c)/r;
        float w=std::max(0.f,1-dot(p,p));
        ink_[i]+=dye*w;
        heat_[i]+=heat*w;
        if(!wall_[i-1]) u_[i]+=speed.x*w*.5f;
        if(!wall_[i+1]) u_[i+1]+=speed.x*w*.5f;
        if(!wall_[i-stride_]) v_[i]+=speed.y*w*.5f;
        if(!wall_[i+stride_]) v_[i+stride_]+=speed.y*w*.5f;
    }
}
float FluidGrid::sample(const std::vector<float>& grid,Vec2 p,Vec2 offset) const {
    float fx=std::clamp(p.x-offset.x,0.f,size_.w-2*offset.x);
    float fy=std::clamp(p.y-offset.y,0.f,size_.h-2*offset.y);
    int x=int(fx),y=int(fy);
    int i=index(x,y);
    int j=index(std::min(x+1,size_.w),y);
    int row=y==size_.h?0:stride_;
    return std::lerp(std::lerp(grid[i],grid[j],fx-x),std::lerp(grid[i+row],grid[j+row],fx-x),fy-y);
}
Vec2 FluidGrid::velocity(Vec2 p) const {
    finite(p);
    return {sample(u_,p,{0,.5f}),sample(v_,p,{.5f,0})};
}
float FluidGrid::density(Vec2 p) const {finite(p); return sample(ink_,p,{.5f,.5f});}
float FluidGrid::temperature(Vec2 p) const {finite(p);return sample(heat_,p,{.5f,.5f});}
float FluidGrid::divergence() const {
    double sum=0;
    size_t count=0;
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        double d=u_[i+1]-u_[i]+v_[i+stride_]-v_[i];
        sum+=d*d;++count;
    }
    return count?float(std::sqrt(sum/count)):0;
}
void FluidGrid::project(int iterations) {
    if(iterations<1 || iterations>512) throw std::invalid_argument("Invalid pressure iterations");
    // Successive over-relaxation on the pressure gradient. Each update
    // redistributes the local net flux through open faces only.
    for(int k=0;k<iterations;++k) for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        int l=1-wall_[i-1],r=1-wall_[i+1],t=1-wall_[i-stride_],b=1-wall_[i+stride_];
        int open=l+r+t+b;
        if(!open) continue;
        float pressure=(u_[i+1]-u_[i]+v_[i+stride_]-v_[i])*1.75f/open;
        u_[i]+=pressure*l; u_[i+1]-=pressure*r;
        v_[i]+=pressure*t; v_[i+stride_]-=pressure*b;
    }
}
void FluidGrid::substep(float dt) {
    auto& cfg=settings;
    float decay=std::exp(-dt*cfg.drag),fade=std::exp(-dt*cfg.dissipation),cool=std::exp(-dt*cfg.cooling);
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        if(!wall_[i-1]) u_[i]+=dt*cfg.acceleration.x;
        if(!wall_[i-stride_]) {
            float heat=.5f*(heat_[i]+heat_[i-stride_]),mass=.5f*(ink_[i]+ink_[i-stride_]);
            v_[i]+=dt*(cfg.acceleration.y+cfg.weight*mass-cfg.buoyancy*heat);
        }
    }
    auto trace=[&](Vec2 p) {
        Vec2 mid=p-velocity(p)*(.5f*dt);
        return p-velocity(mid)*dt;
    };
    for(auto* next:{&nextU_,&nextV_,&nextInk_,&nextHeat_}) std::fill(next->begin(),next->end(),0);
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        if(!wall_[i-1]) nextU_[i]=decay*sample(u_,trace({float(x),y+.5f}),{0,.5f});
        if(!wall_[i-stride_]) nextV_[i]=decay*sample(v_,trace({x+.5f,float(y)}),{.5f,0});
    }
    u_.swap(nextU_);v_.swap(nextV_);
    project(cfg.iterations);
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        int i=index(x,y);
        if(wall_[i]) continue;
        auto src=trace({x+.5f,y+.5f});
        nextInk_[i]=fade*sample(ink_,src,{.5f,.5f});
        nextHeat_[i]=cool*sample(heat_,src,{.5f,.5f});
    }
    ink_.swap(nextInk_);heat_.swap(nextHeat_);
}
void FluidGrid::advance(float seconds) {
    rate(seconds); rate(settings.drag);rate(settings.dissipation);rate(settings.cooling);
    finite(settings.acceleration);finite({settings.buoyancy,settings.weight});
    if(seconds==0) return;
    if(seconds>.5f) throw std::invalid_argument("Use fixed time steps for fluid simulation");
    float peak=0;
    for(size_t i=0;i<u_.size();++i)
        peak=std::max({peak,std::abs(u_[i]),std::abs(v_[i])+
                       seconds*(std::abs(settings.weight*ink_[i])+std::abs(settings.buoyancy*heat_[i]))});
    peak+=seconds*length(settings.acceleration);
    auto steps=std::ceil(std::max(seconds*60,peak*seconds*1.5f));
    if(!(steps>=1 && steps<=128)) throw std::domain_error("Reduce fluid timestep or velocity");
    for(int i=0;i<int(steps);++i) substep(seconds/steps);
}
Sprite FluidGrid::flowMap(float maxSpeed) const {
    if(!(maxSpeed>0)) throw std::invalid_argument("Expected a positive flow scale");
    Sprite out{size_.w,size_.h,{}};
    out.pixels.reserve(size_t(size_.w)*size_.h);
    auto encode=[maxSpeed](float x){return uint32_t(std::round(std::clamp(x/maxSpeed,-1.f,1.f)*127.5f+127.5f));};
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        auto v=velocity({x+.5f,y+.5f});
        out.pixels.push_back(rgb((encode(v.x)<<16)|(encode(v.y)<<8)));
    }
    return out;
}
void FluidGrid::draw(Canvas& c,Rect area,Color ink,float opacity) const {
    rate(opacity);
    for(int y=0;y<area.h;++y) for(int x=0;x<area.w;++x) {
        float d=density({(x+.5f)*size_.w/area.w,(y+.5f)*size_.h/area.h});
        c.pixel(x+area.x,y+area.y,alpha(ink,unsigned(std::clamp(d*opacity,0.f,1.f)*(ink>>24))));
    }
}
} // namespace px
