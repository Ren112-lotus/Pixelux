#pragma once
#include "art.hpp"
#include <pixelux/runtime.hpp>

namespace showcase {
using namespace px;
enum Case { Evening, Bounce, Bands, Glass, Ice, Waterline, Clouds, Mist, Relief, Metal, Cinema, Motes, Tracking, Panel, Constellation, Count };
struct Caption {const char* name;const char* en;};
constexpr Caption titles[]={
    {"月あかりの湖","Moonlit lake"},{"間接光と遮蔽","Indirect light"},{"光の階調","Light bands"},
    {"ガラスの屈折","Glass refraction"},{"氷と霜","Frosted ice"},{"水深と波打ち際","Water and foam"},
    {"雲の立体感","Cloud layers"},{"霧と光の散乱","Scattering"},{"絵から作る法線","Sprite normals"},
    {"金属の反射","Metallic surface"},{"映画調の色","Cinema curve"},{"光の粒と軌跡","Particle trails"},
    {"滑らかなカメラ","Smooth camera"},{"半透明のUI","UI shaders"},
    {"四つの光","Four lights"}
};
static_assert(std::size(titles)==Count);
inline void ring(Canvas& canvas,int x,int y,int radius,Color ink) {
    int d=1-radius;
    for(int a=radius,b=0;b<=a;++b) {
        for(int i:{-1,1}) for(int j:{-1,1}) {
            canvas.pixel(x+i*a,y+j*b,ink);
            canvas.pixel(x+i*b,y+j*a,ink);
        }
        if(d<0) d+=2*b+3;
        else {d+=2*(b-a)+5;--a;}
    }
}
inline Sprite makeCharm() {
    Canvas c({61,61});c.clear();
    c.ellipse(30,30,30,30,rgb(0x442034));c.ellipse(30,30,29,29,rgb(0xd98448));
    c.ellipse(30,30,25,25,rgb(0x562f4b));c.ellipse(30,30,23,23,rgb(0x246175));
    ring(c,30,30,27,rgb(0xf6c974));ring(c,30,30,21,rgb(0x58a7a0));
    for(int i=0;i<16;++i) {
        float phase=lake::pi*i/8;
        auto pt=[&](float radius,float angle){return snap(Vec2{30,30}+Vec2{std::cos(angle),std::sin(angle)}*radius);};
        auto a=pt(6,phase-.36f),b=pt(i%2?14:21,phase),d=pt(6,phase+.36f);
        c.polygon({a,b,d},rgb(i%2?0xe18647:0xffcd65));
        c.line(30,30,b.x,b.y,rgb(0xffeda5));
        auto q=pt(27,phase);
        c.ellipse(q.x,q.y,1,1,rgb(0x6b3946));
    }
    c.ellipse(30,30,9,9,rgb(0x814246));c.ellipse(30,30,8,8,rgb(0xffcf6c));
    c.ellipse(30,30,6,6,rgb(0x206281));c.ellipse(30,30,4,4,rgb(0x2dd5cd));
    c.ellipse(29,28,2,1,rgb(0xfff9cb));
    return c.snapshot();
}
struct Scene {
    lake::Scenery art;
    Sprite charm=makeCharm();
    Sprite normals=normalMap(charm,NormalSettings{HeightSource::Luminance,4,.6f,.76f,2});
    std::shared_ptr<const SurfaceMap> fixed;
    void medallion(Frame& f,lake::Art& a,int mode,bool on) {
        int radius=std::max(12,a.Y(36)),x=a.X(220),y=a.Y(114+2*std::sin(a.time));
        Rect r{x-radius,y-radius,2*radius+1,2*radius+1};
        f.canvas.blit(charm,{0,0,charm.w,charm.h},r);
        Surface m;m.specular=.35f;m.height=.45f;m.occlusion=.9f;
        if(mode==Metal&&on) {
            f.fx.materials[3].roughness=.38f;f.fx.materials[3].metallic=.94f;
            m.material=3;
        }
        SurfaceImages maps;
        if(mode==Metal || on) maps.normals=&normals;
        maps.mask=&charm;maps.height=&charm;
        f.surface().stamp(r,maps,m);
        ring(f.canvas,x,y,radius+3,rgb(0xfdd78b,157));
        a.sparkle(248,93,4,rgb(0xffebbf));
    }
    void lenses(Frame& f,lake::Art& a,int mode,bool on) {
        auto material=mode==Glass?OpticalMaterial::glass(rgb(0xbef9f7)):OpticalMaterial::ice();
        material.thickness=32*a.scale;
        material.dispersion=.16f;
        f.fx.materials[1]=material;
        auto& map=f.surface();
        auto disk=[&](int cx,int cy,int radius) {
            if(on) for(int y=-radius;y<=radius;++y) for(int x=-radius;x<=radius;++x) {
                Vec2 v{float(x)/radius,float(y)/radius};
                float d=dot(v,v);
                if(d>1) continue;
                Surface s;s.material=1;s.normal=v*.994f;s.specular=.72f;
                s.depth=.34f;s.height=.26f*std::sqrt(1-d);
                map.set(cx+x,cy+y,s);
            }
            auto& c=f.canvas;
            ring(c,cx,cy,radius+2,rgb(0x392039));ring(c,cx,cy,radius+1,rgb(0xffde97));
            ring(c,cx,cy,radius,rgb(0xb26a53));ring(c,cx,cy,radius-1,rgb(0x85eaf2,120));
            for(int j:{-1,1}) {
                c.ellipse(cx+j*(radius+1),cy,2,2,rgb(0xf09e53));
                c.ellipse(cx,cy+j*(radius+1),2,2,rgb(0xffc35e));
            }
            if(on) {
                c.line(cx-radius/2,cy-radius*4/5,cx-radius/4,cy-radius*9/10,rgb(0xedfeff,190));
                c.ellipse(cx-radius*3/5,cy-radius*3/5,2,1,rgb(0xfffaff));
            }
        };
        int y=a.Y(103+std::sin(a.time*1.3f)*3);
        disk(a.X(222),y,a.Y(47));disk(a.X(292),y-a.Y(30),a.Y(19));disk(a.X(163),y+a.Y(42),a.Y(14));
        a.sparkle(251,66,4,rgb(0xffffdd));
    }
    void bounce(Frame& f,lake::Art& a,bool on) {
        if(!fixed || fixed->size()!=f.canvas.size()) {
            auto& m=f.surface();
            Surface lamp;lamp.radiance=1.6f;lamp.emission=rgb(0xff9936);
            for(auto p:std::array<Point,6>{{{321,171},{345,126},{389,171},{414,171},{351,175},{299,173}}})
                m.fill({a.X(p.x-3),a.Y(p.y-4),a.Y(7),a.Y(9)},lamp);
            Surface pillar;pillar.occlusion=1;pillar.height=.9f;
            for(auto x:{307,335,377,401,426}) m.fill({a.X(float(x)),a.Y(150),a.Y(3),a.Y(50)},pillar);
            fixed=std::make_shared<const SurfaceMap>(m);
        }
        f.useSurface(fixed);
        if(on) {
            auto& rc=f.fx.lighting.cascades;
            rc.strength=1.55f;rc.diffuse=.16f;rc.edgeGuard=.91f;rc.spacing=2;rc.saturation=1.28f;
        }
    }
    static void constellation(Frame& f,float scale,unsigned mask) {
        auto at=[=](float x,float y){return Vec2{x*scale,y*scale};};
        if(mask&1) {
            GpuEmitter fireflies;
            fireflies.count=115;fireflies.seed=511;
            fireflies.origin=at(329,207);fireflies.spread=at(126,20);
            fireflies.velocity=at(-1,-4);fireflies.variation=at(5,5);
            fireflies.acceleration={};fireflies.turbulence=10*scale;fireflies.drag=.4f;
            fireflies.start=rgb(0xd4ff87);fireflies.end=rgb(0x20ffd1);
            fireflies.lifetime=4;fireflies.size=std::max(1.f,1.24f*scale);fireflies.endSize=.5f;
            fireflies.twinkle=.92f;fireflies.glow=2.2f;
            f.emit(101,fireflies);
        }
        if(mask&2) {
            GpuEmitter embers;
            embers.count=84;embers.seed=721;
            embers.origin=at(210,196);embers.spread=at(24,5);
            embers.velocity=at(5,-32);embers.variation=at(11,15);
            embers.acceleration=at(-4,6);embers.turbulence=13*scale;embers.lifetime=1.7f;
            embers.start=rgb(0xffdc70);embers.end=rgb(0xff3c27);
            embers.size=std::max(1.f,scale);embers.endSize=.3f;embers.glow=1.6f;embers.trail=.064f;
            f.emit(102,embers);
        }
        if(mask&4) {
            GpuEmitter snow;
            snow.count=460;snow.seed=814;
            snow.origin=at(230,33);snow.spread=at(277,70);
            snow.velocity=at(8,31);snow.variation=at(8,14);
            snow.acceleration=at(2,2);snow.turbulence=9*scale;snow.lifetime=6;
            snow.start=rgb(0xd2eaff,180);snow.end=rgb(0x68baff,90);
            snow.size=std::max(1.f,scale);snow.endSize=.55f;snow.twinkle=.46f;snow.glow=1.2f;
            f.emit(103,snow);
        }
        if(mask&8) {
            GpuEmitter magic;
            magic.count=126;magic.seed=401;
            magic.origin=at(119,197);magic.spread=at(20,5);
            magic.velocity=at(14,-21);magic.variation=at(12,7);magic.acceleration={};
            magic.start=rgb(0x67ffff);magic.end=rgb(0xdd82ff);magic.lifetime=3.4f;
            magic.attractor=at(137,171);magic.attraction=32*scale;magic.swirl=37*scale;
            magic.drag=.46f;magic.twinkle=.4f;magic.glow=1.78f;magic.trail=.082f;
            magic.size=std::max(1.f,scale);magic.endSize=.44f;
            f.emit(104,magic);
        }
    }
    void render(Frame& f,int mode,bool on,float time,Size output,unsigned mask=15) {
        bool beauty=mode==Evening && on;
        auto& fx=f.fx;
        fx.time=time;fx.bloom=.28f;fx.vignette=.27f;
        float scale=f.canvas.height()/270.f;
        float x=mode==Tracking?19+20.05f*std::sin(time*.47f):0;
        if(mode==Tracking) {
            CameraRig rig;rig.center={x+240,135};rig.zoom=scale;
            x=rig.pixelCamera(f,output).origin.x;
            if(!on) fx.cameraOffset={};
        }
        float warm=mode==Cinema?.79f:mode==Clouds?.28f:0;
        lake::Art a(f,time,x,warm,0);a.lockParallax=mode==Tracking;
        Water water{a.Y(169),rgb(0x173363),.32f,1.08f,float(a.X(139)),rgb(0xffca91)};
        if((mode==Waterline && on)||beauty) {
            water.refraction=.6f;water.transmission=.14f;water.caustics=beauty?.14f:.86f;
            water.fresnel=.49f;water.absorption=beauty?.38f:1.12f;water.shoreFoam=beauty?.29f:1.2f;
            a.customWater=&water;
            f.ripple({{float(a.X(124)),float(a.Y(211))},scale*(14+6*std::sin(time)),3*scale,6*scale,8*scale});
        }
        if(mode==Bands || mode==Relief || mode==Metal || mode==Glass || mode==Ice) {
            bool panel=mode==Bands;
            float px=panel?332:220,py=panel?163:114;
            float r=panel?107:83;
            Light lamp{float(a.X(px+34*std::cos(time))),float(a.Y(py+24*std::sin(time))),r*scale,
                       rgb(0xffca81),panel?1.38f:.77f};
            lamp.elevation=.91f;f.light(lamp);
            if(panel && on) {fx.lighting.bands=5;fx.lighting.wrap=.25f;}
            fx.lighting.ambient=panel?Vec3{.44f,.52f,.63f}:Vec3{.74f,.76f,.88f};
            fx.lighting.heightScale=24*scale;
        }
        lake::tableau(a,art);
        a.layer(1);
        if(mode==Constellation && on) constellation(f,scale,mask);
        if(mode==Bounce) bounce(f,a,on);
        if(mode==Relief || mode==Metal) medallion(f,a,mode,on);
        if(mode==Glass || mode==Ice) lenses(f,a,mode,on);
        if((mode==Clouds && on)||beauty) {
            auto& sky=fx.atmosphere;
            sky.clouds=beauty?.24f:.81f;sky.coverage=beauty?.43f:.62f;
            sky.cloudLine=.49f;sky.samples=14;sky.wind={.067f,-.022f};
            sky.sun={.29f,.225f};sky.fogColor=rgb(0x9e79cd);sky.sunColor=rgb(0xffbb98);
            sky.anisotropy=.58f;
            // Preserve the tree silhouettes. The far sky alone receives clouds.
            auto& map=f.surface();
            Surface skyPixel;skyPixel.depth=.94f;
            auto pixels=f.canvas.data();
            for(int y=0;y<a.Y(137);++y) for(int sx=0;sx<f.canvas.width();++sx)
                if(!(pixels[size_t(y)*f.canvas.width()+sx]>>24)) map.set(sx,y,skyPixel);
        }
        if((mode==Mist && on)||beauty) {
            auto& sky=fx.atmosphere;sky.sun={.29f,.225f};
            sky.fogColor=rgb(0x7d76bd);sky.sunColor=rgb(0xffc7a0);
            sky.shafts=beauty?.095f:.44f;sky.scattering=beauty?.035f:.13f;
            sky.volumeFog=beauty?.055f:.55f;sky.volumeLight=beauty?.04f:.26f;
        }
        if((mode==Cinema && on)||beauty) {
            fx.grade.toneMap=ToneMap::Cinema;fx.grade.toe=.36f;fx.grade.shoulder=beauty?.48f:.78f;
            fx.grade.vibrance=.15f;fx.grade.contrast=1.06f;
            fx.grade.shadows={-.005f,.017f,.037f};fx.grade.highlights={.05f,.012f,-.026f};
            fx.exposure=beauty?1.02f:1.16f;
        }
        if((mode==Motes && on)||beauty) {
            auto& e=fx.particles;
            e.count=beauty?94:370;e.origin={float(a.X(185)),float(a.Y(194))};
            e.spread={scale*97,scale*40};e.acceleration={4*scale,-3*scale};
            e.velocity={-2*scale,-28*scale};e.variation={16*scale,12*scale};
            e.start=rgb(0xffb94b);e.end=rgb(0x74e7f8);e.lifetime=3.7f;
            e.attractor={float(a.X(190)),float(a.Y(135))};e.attraction=28*scale;e.swirl=38*scale;
            e.trail=beauty?.033f:.14f;e.twinkle=.63f;e.drag=.27f;e.glow=beauty?.98f:1.85f;
            e.size=std::max(1.f,scale);e.endSize=.55f;
        }
    }
};
} // namespace showcase
