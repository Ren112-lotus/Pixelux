#include "exhibits.hpp"
#include <pixelux/vfx.hpp>

namespace gallery {
namespace {
using namespace px;
using lake::ir;
using std::sin;
using std::cos;
void grass(Frame& f,Id id,bool on,float t) {
    Wind wind;
    wind.velocity={17,0};wind.frequency=1.7f;wind.gust=21;
    if(id==Id::WindSimulation && !on) wind=Wind{{},0};
    lake::Random r(43);
    for(int i=0;i<248;++i) {
        float x=r.range(-5,480),y=269-17*std::abs(cos(.0071f*x));
        Vec2 root{x,y+10};
        float h=r.range(26,69);
        Vec2 tip{x+r.range(-9,9),y-h};
        if(id!=Id::VegetationSway || on) tip=wind.bend(root,tip,t,.92f);
        Vec2 joint=root*.59f+tip*.41f+Vec2{-4,0};
        Color stem=r.chance(.5f)?rgb(0x17333f):rgb(0x142138);
        auto& c=f.canvas;
        c.polygon({snap(root+Vec2{-3,0}),snap(joint+Vec2{-1,0}),snap(tip),
                   snap(joint+Vec2{2,0}),snap(root+Vec2{2,0})},stem);
        c.line(ir(joint.x),ir(joint.y),ir(tip.x),ir(tip.y),rgb(0x64bca1));
        if(r.chance(.32f)) {
            c.ellipse(ir(tip.x),ir(tip.y),2,2,r.chance(.5f)?rgb(0xffcd7a):rgb(0xf9688a));
            c.pixel(ir(tip.x)-1,ir(tip.y)-1,rgb(0xffefae));
        }
    }
    if(id==Id::WindSimulation) {
        for(int j=0;j<115;++j) {
            float s=r.range(.6f,1.1f);
            Vec2 source{r.range(0,480),r.range(85,240)};
            auto v=wind.at(source,t);
            auto q=source+wind.velocity*(t*s*2.6f)+v*.74f;
            q.x=lake::fract(q.x/480)*480;
            q.y+=sin(t*2+j)*4;
            Vec2 end=q+v*.17f;
            f.canvas.line(ir(q.x),ir(q.y),ir(end.x),ir(end.y),rgb(0xff919d));
            f.canvas.pixel(ir(q.x),ir(q.y)-1,rgb(0xffdfb0));
        }
    }
}
void submerged(Frame& f,float time) {
    auto& c=f.canvas;
    c.gradient(169,101,rgb(0x51989a),rgb(0x143b58));
    lake::Random r(531);
    for(int i=0;i<680;++i) {
        int x=r.integer(-5,485),y=r.integer(170,273);
        int size=r.integer(2,9);
        c.ellipse(x,y,size,size/2,rgb(0x152947,104));
        c.ellipse(x-1,y-1,size-1,size/2,rgb(0x388081,160));
        c.rect(x-size/2,y-size/2-1,size,1,rgb(0x72c9aa,126));
    }
    for(int i=0;i<8;i++) {
        int x=ir(505*lake::fract((time*(14+i)+i*113)/505))-12;
        int y=ir(191+8*i+8*cos(time+i));
        Color orange=rgb(0xff9148);
        c.polygon({{x-6,y},{x-17,y-6},{x-16,y+6}},orange);
        c.ellipse(x,y,11,4,rgb(0xffdfbc));
        c.ellipse(x+4,y,6,4,orange);c.ellipse(x-6,y-1,3,3,orange);
        c.rect(x+7,y-2,2,2,rgb(0x152447));
    }
}
} // namespace
void Exhibits::water(px::Frame& f,Id id,bool on,float t,bool reset) {
    lake::Art a(f,t,0,0,0);
    lake::sky(a,landscape_);
    lake::distance(a,landscape_,false);
    island(a);
    bool bottom=id==Id::Refraction || id==Id::WaterCaustics || id==Id::FresnelEffect;
    if(bottom) submerged(f,t);
    else f.canvas.gradient(169,101,rgb(0x263c6a),rgb(0x0e1834));
    Water water{169,rgb(0x123c64),.25f,.91f,139,rgb(0xffcb7a)};
    if(id==Id::PixelDistortion && !on) water.distortion=0;
    if(id==Id::PixelDistortion && on) water.distortion=2.5f;
    if(bottom) {
        water.transmission=.84f;
        water.refraction=id==Id::Refraction?(on?1.21f:0.f):.33f;
        water.shimmerX=-1;
        water.distortion=.38f;
        if(id==Id::Refraction) water.amplitude=1.17f;
        if(id==Id::WaterCaustics && on) water.caustics=.91f;
        if(id==Id::FresnelEffect && on) {
            water.fresnel=1;
            water.viewAngle=62+16*sin(t*.77f);
        }
    }
    if(id==Id::WaveSimulation) {
        water.amplitude=.07f;
        if(on) {
            // Fixed steps, with an initial impulse so still captures show propagating fronts.
            int target=ir(60*std::fmod(t,5.f))+45;
            int previous=ir(waveTime_);
            if(reset || previous<0 || target<previous) {
                water_=WaveField({160,40});
                previous=0;
            }
            for(int k=previous;k<target;k++) {
                if(k%43==0) water_.disturb({float(25+(k*47)%113),float(13+(k%15))},3.75f,6.2f);
                water_.advance(1.f/60,29,.88f);
            }
            waveTime_=float(target);
            f.waves(water_);
        }
    }
    if(id==Id::Ripple && on) {
        for(int i=0;i<6;++i) {
            float u=lake::fract(t*.51f+.21f*i);
            f.ripple({{float(45+(i*117)%405),float(193+(i*23)%63)},6+u*69,6*(1-u),8+u*4,9});
        }
    }
    if(id!=Id::WaterReflection || on) f.reflect(water);
    a.layer(1);
    lake::pine(a,11,221,178,33,rgb(0x0e142e),rgb(0x18394c),14);
    lake::pine(a,443,218,139,31,rgb(0x13132d),rgb(0x14405a),9);
    a.oval(-9,222,66,39,rgb(0x10132a));
    a.oval(481,225,72,47,rgb(0x0d142a));
    bank(a);
    for(int i=0;i<3;i++) lake::lantern(a,434+i*16,177+i*2,.91f,i);
    f.fx.vignette=.32f;
    f.fx.bloom=.31f;
}
void Exhibits::scenic(px::Frame& f,Id id,bool on,float t) {
    float camera=0,dusk=0,sun=0;
    if(id==Id::ParallaxScrolling || id==Id::DepthLayering) {
        float shift=(.5f+.5f*sin(t*.59f))*153;
        camera=shift;
    }
    if(id==Id::PixelateTransition && std::cos(t*1.6f)<0) {
        // Reveal the next scene at the coarsest step of the pixel transition.
        dusk=1;
        camera=116;
    }
    if(id==Id::DayNightCycle && on) {
        auto sky=DayCycle{15,.21f}.sample(t);
        dusk=sky.dusk;sun=sky.day;
    }
    lake::Art art(f,t,camera,dusk,sun);
    art.lockParallax=id==Id::ParallaxScrolling && !on;
    bool full=id!=Id::VegetationSway && id!=Id::WindSimulation;
    lake::tableau(art,landscape_,full);
    f.fx.bloom=.31f; f.fx.vignette=.31f;
    auto& air=f.fx.atmosphere;
    if(id==Id::HeatHaze) {
        f.fx.warp.haze=on?1.72f:0.f;
        return;
    }
    if(id==Id::VegetationSway || id==Id::WindSimulation) grass(f,id,on,t);
    if(id==Id::RainSnowDust || id==Id::DynamicWeather) {
        if(!on) return;
        Weather weather;
        weather.wind={{-56,0},13};
        float phase=std::fmod(t,12.f);
        if(id==Id::RainSnowDust) {
            weather.transition({.22f,.73f,.86f},0);
        } else {
            constexpr Precipitation cycle[]={{0,0,.85f},{1,0,0},{0,.92f,0},{0,0,.85f}};
            int index=std::clamp(int(phase/4),0,2);
            weather.transition(cycle[index],0);weather.transition(cycle[index+1],2.14f);
            weather.update(std::fmod(phase,4.f));
            air.cloudShadow=weather.current().rain*.81f;
            air.volumeFog=weather.current().snow*.59f;
        }
        weather.draw(f,t);
    }
    if(id==Id::DepthLayering && on) {
        // Split the scene into three depth ranges and add atmospheric perspective.
        auto& map=f.surface();
        Surface s; s.depth=.94f;
        map.fill({0,0,480,169},s);s.depth=.43f;map.fill({0,169,480,101},s);
        s.depth=.09f;
        for(int y=0;y<270;y++) for(int x=0;x<480;x++) {
            if(f.canvas.get(x,y)>>24) map.set(x,y,s);
        }
        air.distanceFog=.87f;air.fogColor=rgb(0xd2a8db);
    }
    if(id==Id::GodRays) {
        // Several broken cloud banks mask the same light in both states.
        // Their changing gaps determine the directions of the shafts.
        auto& map=f.surface();
        Surface cloud;cloud.depth=.68f;cloud.occlusion=.94f;
        lake::Random random(166);
        for(int j=0;j<12;++j) {
            int x=39+24*j+ir(10*sin(t*.37f+j));
            int y=ir(79+8*sin(j*1.3f));
            int w=random.integer(6,12);
            for(int dx=-w;dx<w;dx++) {
                int h=std::max(1,ir((w-std::abs(dx))*.37f+sin(.63f*dx+j)+1));
                f.canvas.rect(x+dx,y-h,1,h,rgb(0x69538c));
                f.canvas.pixel(x+dx,y-h,rgb(0xffc6a9));
                f.canvas.pixel(x+dx,y,rgb(0x965f8c));
                map.fill({x+dx,y-h,1,h+1},cloud);
            }
        }
    }
    if(!on) return;
    air.sun={.291f,.225f};
    switch(id) {
    case Id::VolumetricFog: air.volumeFog=1.69f;air.fogColor=rgb(0x8fabe6);air.scale=1.24f;break;
    case Id::GodRays: air.rays=1.25f;air.sunColor=rgb(0xffca8c);break;
    case Id::DistanceFog: air.distanceFog=1.35f;air.fogColor=rgb(0xb19bcc);break;
    case Id::HeightFog: air.heightFog=1.64f;air.fogColor=rgb(0x6c99b3);air.fogLine=.72f;break;
    case Id::AtmosphericScattering: air.scattering=.4f;break;
    case Id::CloudShadow: air.cloudShadow=.86f;air.scale=1.52f;air.wind={.17f,.03f};break;
    default: break;
    }
}

void Exhibits::paint(px::Frame& f,Id id,bool on,float t,bool panel,bool reset) {
    auto value=int(id);
    if(!valid(value)) throw std::invalid_argument("Unknown gallery effect");
    if(id==Id::IntegerScaling) f.canvas.resize(integerStage);
    if(panel || scaledOutput(id)) {
        f.overlay(panel?dashboard:solo);
        f.destination=panel?preview:Rect{0,0,solo.w,solo.h};
        if(id==Id::IntegerScaling && on) {
            auto adjusted=viewport(solo,f.canvas.size(),true);
            adjusted.x+=f.destination.x;
            adjusted.y+=f.destination.y;
            f.destination=adjusted;
        }
        if(id==Id::PixelPerfectRendering) f.filterBase=!on;
    }
    f.fx.time=t;
    f.fx.resetHistory=reset;
    if((value>=12 && value<=31) || id==Id::PixelatedShadow) observatory(f,id,on,t);
    else if(value>=45 && value<=51) water(f,id,on,t,reset);
    else {
        scenic(f,id,on,t);
        if(value<=11) foundation(f,id,on,t);
        else if(value>=53 && value<=61) materials(f,id,on,t);
        else if(value>=62 && value<=76) particles(f,id,on,t);
        else if(value>=77) filters(f,id,on,t);
    }
}
} // namespace gallery
