#include <pixelux/vfx.hpp>
#include <numbers>

namespace px {
namespace {
float saturate(float f) { return std::clamp(f,0.f,1.f); }
float smooth(float x) { x=saturate(x);return x*x*(3-2*x); }
float frac(float f) { return f-std::floor(f); }
float unit(unsigned seed) {
    seed=(seed^(seed>>16))*0x21f0aaadu;
    seed=(seed^(seed>>15))*0x735a2d97u;
    return float((seed^(seed>>15))>>8)/16777216.f;
}
int rounded(float f) {return int(std::round(f));}
Color translucent(Color c,float alphaScale) {
    return alpha(c,unsigned((c>>24)*saturate(alphaScale)));
}
} // namespace
Vec2 Wind::at(Vec2 location,float time) const {
    Vec2 pos=location*scale;
    float phase=time*frequency;
    Vec2 q=pos+Vec2{-.76f*phase,.22f*phase};
    float x=(noise(q,119)-.5f)*2+.45f*std::sin(pos.x*2.8f-phase*3);
    float y=(noise(q*1.76f,217)-.5f)*.83f;
    return velocity+Vec2{x,y}*gust;
}
Vec2 Wind::bend(Vec2 root,Vec2 tip,float time,float flexibility) const {
    Vec2 stalk=tip-root;
    float h=length(stalk);
    if(h<.001f) return root;
    Vec2 cross=normalized({-stalk.y,stalk.x});
    float k=std::clamp(dot(at(root,time),cross)*flexibility*.018f,-1.25f,1.25f);
    return root+stalk*std::cos(k)+cross*(h*std::sin(k));
}
Daylight DayCycle::sample(float seconds) const {
    float angle=(frac(seconds/std::max(.001f,duration)+phase)-.25f)*2*std::numbers::pi_v<float>;
    float elevation=std::sin(angle);
    float day=smooth((elevation-.035f)*2.47f);
    float night=smooth((-elevation-.04f)*2.8f);
    float dusk=1-day-night;
    return {day,dusk,night,{.5f-std::cos(angle)*.54f,.68f-.49f*elevation},
            {day+1.08f*dusk+.32f*night,day+.64f*dusk+.43f*night,day+.51f*dusk+.69f*night}};
}
void Weather::transition(Precipitation target,float seconds) {
    start_=current_;
    target_={saturate(target.rain),saturate(target.snow),saturate(target.dust)};
    elapsed_=0;
    duration_=std::max(0.f,seconds);
    if(duration_==0) current_=target_;
}
void Weather::update(float dt) {
    if(elapsed_>=duration_) return;
    elapsed_=std::clamp(elapsed_+dt,0.f,duration_);
    float t=smooth(elapsed_/duration_);
    current_={std::lerp(start_.rain,target_.rain,t),std::lerp(start_.snow,target_.snow,t),
              std::lerp(start_.dust,target_.dust,t)};
}
void Weather::draw(Frame& frame,float time) const {
    Canvas& c=frame.canvas;
    float w=float(c.width()),h=float(c.height()),scale=h/270.f;
    auto count=[&](float intensity,float density) {
        return std::min(30000,int(std::round(intensity*density*w/h*.5625f)));
    };
    // Depth-banded, deterministic trajectories make paused frames reproducible.
    for(int i=0;i<count(current_.rain,1120);++i) {
        unsigned id=i*37u+seed;
        float z=.34f+.66f*unit(id),vel=.84f+.84f*z;
        float y=frac(unit(id+1)+vel*time)*(h+24*scale)-12*scale;
        float x=unit(id+2)*w;
        float push=wind.at({x,y*.16f},time).x*scale;
        x=frac((x+push*y/(h*vel))/w)*w;
        float fall=z*13*scale;
        c.line(rounded(x),rounded(y),rounded(x+push*fall/(h*vel)),rounded(y+fall),
               translucent(rainColor,.19f+z*.35f));
        if(frame.hasWater() && i%9==0) {
            float u=frac(unit(id+3)+time*1.9f);
            float row=std::lerp(float(frame.water().y),h,unit(id+4));
            int r=rounded(u*scale*6);
            c.rect(rounded(x)-r,rounded(row),2*r+1,1,translucent(rainColor,.48f*(1-u)));
        }
    }
    for(int i=0;i<count(current_.snow,788);++i) {
        unsigned id=i*53u+seed+1717u;
        float z=unit(id),x0=unit(id+1)*w;
        float y=frac(unit(id+2)+(.071f+.19f*z)*time)*h;
        float drift=wind.velocity.x*time+std::sin(time*(.64f+z)+i*5.7f)*(12.f+.65f*wind.gust);
        int x=rounded(frac((x0+drift*scale)/w)*w);
        c.ellipse(x,rounded(y),rounded(scale*z*z*1.67f),rounded(scale*z*1.25f),
                  translucent(snowColor,.44f+.56f*z));
    }
    for(int i=0;i<count(current_.dust,420);++i) {
        unsigned id=i*251u+seed+17057u;
        float z=.2f+.8f*unit(id);
        float drift=wind.velocity.x*time*z+wind.gust*std::sin(time+id*.05f);
        float x=frac(unit(id+2)+scale*drift/w)*w;
        float y=frac(unit(id+4)-.033f*z*time+.048f*std::sin(time*z+i))*h;
        float glow=.53f+.44f*std::sin(time*2.51f+i);
        c.rect(rounded(x),rounded(y),std::max(1,rounded(scale*z*2)),1,translucent(dustColor,glow));
        if(glow>.82f && i%4==1) frame.light({x,y,7*scale,dustColor,glow*.47f});
    }
}
} // namespace px
