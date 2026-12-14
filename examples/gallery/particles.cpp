#include "exhibits.hpp"
#include "artifacts.hpp"
#include <pixelux/vfx.hpp>

namespace gallery {
namespace {
using namespace px;
using std::sin;
using std::cos;
using lake::ir;
constexpr Color warm=rgb(0xffb852),mint=rgb(0x77ffed),sky=rgb(0x629dff),rose=rgb(0xff6586);
constexpr Color deep=rgb(0x101533),core=rgb(0xfff1ba);
constexpr float tau=lake::pi*2;
Vec2 path(float t) {
    return {240+132*cos(t*2.26f),132+69*sin(t*4.52f)};
}
void glow(Frame& f,Vec2 p,Color color) {
    auto q=snap(p);
    f.canvas.ellipse(q.x,q.y,6,6,color);
    f.canvas.ellipse(q.x,q.y,3,3,core);
    f.canvas.line(q.x-10,q.y,q.x+10,q.y,core);
    f.canvas.line(q.x,q.y-9,q.x,q.y+9,core);
    f.light({p.x,p.y,41,color,1.37f});
}
void comets(Frame& f,Id id,bool on,float t) {
    for(int j=0;j<2;j++) {
        float phase=t+j*1.25f;
        Color tint=j?rose:mint;
        if(on && id==Id::TrailRendering) {
            Trail trail(.68f);
            for(int k=65;k>=0;k--) {
                float s=phase-k/96.f;
                trail.push(path(s),s);
            }
            trail.draw(f.canvas,phase,13,tint,alpha(sky,0));
        }
        if(on && id==Id::RibbonRendering) {
            for(int strip=0;strip<3;++strip) {
                std::vector<TrailPoint> points;
                for(int k=0;k<120;k++) {
                    float u=k/119.f;
                    Vec2 xy=path(phase-u*.85f);
                    xy.y+=sin(13*u+strip*2+phase*5)*u*24;
                    float width=(2.f+sin(10*u+phase*3))*3*(1-u);
                    Color color=alpha(mix(tint,strip==0?sky:core,u),unsigned(228*(1-u)));
                    points.push_back({xy,width,color});
                }
                ribbon(f.canvas,points);
            }
        }
        glow(f,path(phase),tint);
    }
}
void simulated(Frame& f,Id id,bool on,float time) {
    ParticleSystem pool(3000);
    auto& c=f.canvas;
    bool collisions=id==Id::ParticleCollision;
    if(collisions) {
        c.rect(79,208,322,4,deep);
        c.rect(79,208,322,1,mint);
        if(on) pool.collider=ParticleSystem::floor(208);
    }
    if(id==Id::ParticleSubEmitter && on) {
        pool.onDeath=[](const Particle& p,ParticleSystem& pool) {
            if(p.generation>0) return;
            for(int i=0;i<23;++i) {
                float angle=i*tau/23;
                Particle child;
                child.generation=1; child.position=p.position;
                child.velocity=Vec2{cos(angle),sin(angle)}*(i%2?97.f:156.f);
                child.drag=1.5f; child.lifetime=.72f; child.size=2;
                child.start=i%2?mint:core;child.end=alpha(rose,0);
                child.emission=1.3f;
                pool.emit(child);
            }
        };
    }
    if(id==Id::VectorField && on) {
        pool.field=[time](Vec2 p,float clock){
            clock+=time-117.f/60;
            float angle=4*noise(p*.012f+Vec2{clock*.22f,0},21);
            return Vec2{sin(angle*2),cos(angle*2)}*270;
        };
    }
    if(id==Id::ParticleLighting) {
        pool.lit=on;
        f.light({216+cos(time*2)*63,132,143,rgb(0xff6223),2.45f});
    }
    pool.gravity={0,collisions?390.f:78.f};
    int ticks=int(time*60);
    // Reconstruct only the lifetime-sized history so ON and OFF see identical seeds.
    // Each emission has a stable seed even when the window slides forward.
    for(int i=ticks-116;i<=ticks;++i) {
        lake::Random rng(lake::hash(unsigned(i)+407));
        int count=id==Id::ParticleSubEmitter?(i%9==0?1:0):id==Id::ParticleLighting?10:5;
        for(int j=0;j<count;j++) {
            float tm=i/60.f;
            Particle p;
            p.position={240+72*sin(tm*3.43f),collisions?54.f:180.f+20*cos(tm*3.76f)};
            p.velocity={rng.range(-107,107),collisions?rng.range(-50,30):rng.range(-160,-61)};
            p.lifetime=id==Id::ParticleSubEmitter?.63f:1.86f;
            p.start=rng.chance(.5f)?mint:warm;
            p.end=alpha(rng.chance(.51f)?sky:rose,0);
            p.size=rng.range(1.7f,4);
            if(id==Id::PixelParticle && on) p.size=1;
            if(id==Id::ParticleSubEmitter) p.size=5;
            if(id==Id::ParticleEmission && on) p.emission=2.64f;
            if(id==Id::ParticleLighting) {
                p.size+=1.5f;
                p.start=rgb(0x69939e);p.end=rgb(0x42697e,34);
            }
            if(id!=Id::CPUParticle || on) pool.emit(p);
        }
        pool.update(1.f/60);
    }
    pool.draw(f);
    glow(f,{240+72*sin(time*3.43f),collisions?54.f:180.f+20*cos(time*3.76f)},warm);
}
} // namespace
void particles(Frame& f,Id id,bool on,float t) {
    auto& c=f.canvas;
    c.rect(0,0,480,270,rgb(0x0a0e24,156));
    f.fx.bloom=.71f; f.fx.optics.bloomRadius=1.1f;
    switch(id) {
    case Id::GPUParticle: {
        Vec2 pos{240+48*cos(t),190+8*sin(t)};
        if(on) {
            auto& e=f.fx.particles;
            e.count=8800; e.lifetime=2.72f;e.seed=327;
            e.origin=pos;e.spread={45,6};e.velocity={0,-85};e.variation={49,59};
            e.acceleration={0,23};e.turbulence=121;e.glow=.76f;
            e.start=rgb(0xffb452);e.end=rgb(0x9652ff);
        }
        glow(f,pos,warm);
        break;
    }
    case Id::TrailRendering: case Id::RibbonRendering: comets(f,id,on,t);break;
    case Id::Afterimage: {
        Afterimages ghosts;ghosts.duration=.72f;
        auto origin=[](float s) {return snap(path(s)-Vec2{56,44});};
        if(on) {
            for(int k=8;k>=1;k--) ghosts.push(moth(),origin(t-k*.084f),t-k*.084f);
            ghosts.draw(c,t,.82f);
        }
        auto p=origin(t);c.sprite(moth(),p.x,p.y);break;
    }
    case Id::Lightning: {
        Vec2 a{140,42},b{337,213};
        if(on) lightning(f,a,b,76,mint,unsigned(t*13)+21);
        glow(f,a,mint);glow(f,b,mint);break;
    }
    case Id::Shockwave: {
        Vec2 origin{240,135};
        float age=lake::fract(t*.54f);
        if(on) shockwave(f,origin,24+age*153,21,mint,1-.33f*age);
        glow(f,origin,mint);break;
    }
    case Id::SpriteFragmentation: {
        medallion(f,t);
        if(on) {
            ParticleSystem pieces(3600);pieces.gravity={0,81};
            pieces.fragment(moth(),{184,91},2,138,314);
            int ticks=ir(lake::fract(t*.53f)*66);
            for(int k=0;k<ticks;k++) pieces.update(1.f/60);
            pieces.draw(f);
        } else c.sprite(moth(),184,91);
        break;
    }
    case Id::Decal: {
        c.rect(71,61,338,148,deep);
        Stencil masonry(c.size());
        lake::Random r(123);
        for(int y=0;y<9;++y) for(int x=0;x<10;x++) {
            int px=74+33*x,py=64+y*16;
            c.rect(px,py,31,14,mix(rgb(0x563854),rgb(0xab7770),r.next()));
            c.rect(px+1,py,30,1,rgb(0xba896f));masonry.rect({px,py,31,14},1);
        }
        if(on) {
            Composite brush;
            brush.stencil=&masonry;brush.opacity=.95f;
            brush.blend=Blend::Overlay;
            decal(c,moth(),{146,62,188,146},brush);
        }
        break;
    }
    default:simulated(f,id,on,t);break;
    }
}
} // namespace gallery
