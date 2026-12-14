#include "exhibits.hpp"

namespace gallery {
namespace {
using namespace px;
using lake::Random;
using lake::ir;
using std::cos;
using std::sin;
constexpr float tau=lake::pi*2;
constexpr Color midnight=rgb(0x0c1024),brass=rgb(0xc48c55),gold=rgb(0xffdb88);
constexpr Color jade=rgb(0x56f3dd),pale=rgb(0xe2fff0);
constexpr Vec2 center{240,135};
Vec2 radial(float factor,float radius) {return center+Vec2{cos(factor*tau),sin(factor*tau)}*radius;}
void stroke(Canvas& c,Vec2 a,Vec2 b,Color color) {
    c.line(ir(a.x),ir(a.y),ir(b.x),ir(b.y),color);
}
void ring(Canvas& c,Vec2 origin,float radius,Color color) {
    Vec2 last{origin.x+radius,origin.y};
    int segments=std::max(32,ir(radius*4));
    for(int i=1;i<=segments;i++) {
        float t=i*tau/segments;
        auto next=origin+Vec2{cos(t),sin(t)}*radius;
        stroke(c,last,next,color);
        last=next;
    }
}
Sprite mosaic() {
    Canvas c(stage);
    c.clear(midnight);
    Random r(553);
    for(int j=-1;j<16;++j) for(int i=-1;i<18;++i) {
        int x=i*28+(j&1)*14,y=j*18;
        Color tone=mix(rgb(0x14243d),rgb(0x445170),r.next());
        c.rect(x+1,y+1,27,17,tone);
        c.rect(x+2,y+1,25,1,mix(tone,rgb(0x7991a9),.42f));
        c.rect(x+2,y+17,25,1,mix(tone,midnight,.5f));
        c.rect(x+1,y+2,1,15,mix(tone,rgb(0x8594a5),.2f));
        for(int k=0;k<13;k++) {
            int px=x+r.integer(2,24),py=y+r.integer(2,15);
            c.rect(px,py,r.integer(1,3),1,r.chance(.39f)?rgb(0x97c0cc,46):rgb(0x0c1b2c,61));
        }
        if(r.chance(.37f)) {
            int xx=x+r.integer(3,19);
            c.line(xx,y,xx+4,y+5,rgb(0x172240));
            c.line(xx+4,y+5,xx+1,y+7,rgb(0x172240));
        }
    }
    for(int side:{0,1}) {
        int x=side?392:46;
        c.rect(x,0,42,270,rgb(0x141329));
        c.rect(x+2,0,38,270,rgb(0x472139));
        for(int line:{3,6,35,38}) c.rect(x+line,0,1,270,brass);
        for(int j=-18;j<280;j+=28) {
            c.polygon({{x+21,j},{x+35,j+14},{x+21,j+28},{x+7,j+14}},rgb(0x833447));
            c.polygon({{x+21,j+3},{x+32,j+14},{x+21,j+25},{x+10,j+14}},rgb(0x46213c));
            c.ellipse(x+21,j+14,3,3,brass);
            c.ellipse(x+21,j+14,1,1,midnight);
        }
    }
    c.ellipse(240,135,124,124,rgb(0x121829,129));
    for(int r:{123,116,113,106,91,88,62,36,32,16}) {
        ring(c,center,float(r+1),midnight);
        ring(c,center,float(r),r%2?brass:rgb(0x704948));
    }
    for(int i=0;i<120;i++) {
        float t=i/120.f;
        stroke(c,radial(t,106),radial(t,i%5?109.f:113.f),i%5?rgb(0x895947):gold);
    }
    for(int i=0;i<12;i++) {
        float t=i/12.f;
        for(float d:{-.04f,.04f}) {
            stroke(c,radial(t+d,32),radial(t,i%3?61.f:87.f),brass);
            stroke(c,radial(t+d,90),radial(t,106),brass);
        }
        Vec2 centerMark=radial(t,98);
        c.ellipse(ir(centerMark.x),ir(centerMark.y),2,2,gold);
        c.pixel(ir(centerMark.x),ir(centerMark.y),midnight);
    }
    // Ferns between the flagstones.
    for(int i=0;i<500;++i) {
        float x=r.chance(.5f)?r.range(-9,50):r.range(430,490);
        if(i%8==0) x=r.range(88,391);
        float y=r.range(-13,288);
        if(x>52 && x<428 && y>14 && y<250) continue;
        c.ellipse(ir(x),ir(y),r.integer(3,8),r.integer(2,5),rgb(0x0e2934));
        for(int k=0;k<10;++k) {
            Vec2 p{x+r.range(-7,7),y+r.range(-6,7)};
            float dir=r.range(-3,3);
            stroke(c,p,p+Vec2{dir,-3},r.chance(.4f)?rgb(0x458269):rgb(0x1e5759));
            if(r.chance(.05f)) c.pixel(ir(p.x),ir(p.y),rgb(0xd6948a));
        }
    }
    return c.snapshot();
}
void steps(Canvas& c,int x,int y,int radius,Color color) {
    int s=radius,k=ir(radius*.52f);
    c.polygon({{x-s,y-k},{x-k,y-s},{x+k,y-s},{x+s,y-k},{x+s,y+k},{x+k,y+s},{x-k,y+s},{x-s,y+k}},color);
}

struct Atlas {
    Sprite mask,normal,emission,specular,height,cookie;
    Atlas() {
        auto stamp=[] {return Sprite{40,40,std::vector<Color>(1600)};};
        mask=normal=emission=height=specular=stamp();
        for(int y=0;y<40;y++) for(int x=0;x<40;x++) {
            int i=y*40+x;
            Vec2 p{(x-19.5f)/20.f,(y-19.5f)/20.f};
            float r=length(p);
            if(r>1) continue;
            mask.pixels[i]=rgb(0xffffff);
            float angle=std::atan2(p.y,p.x);
            float facet=std::round(angle*8/tau)*tau/8;
            float magnitude=.85f*std::sqrt(r);
            float nx=std::cos(facet)*magnitude,ny=std::sin(facet)*magnitude;
            normal.pixels[i]=rgb((ir(128+127*nx)<<16)|(ir(128+127*ny)<<8)|255);
            specular.pixels[i]=rgb(0xf3f3f3);
            bool line=std::abs(r-.68f)<.045f || (x>=18 && x<22 && r<.48f) || (y==19 && r<.41f);
            emission.pixels[i]=line?rgb(0x50ffea):rgb(0x143239,88);
            height.pixels[i]=rgb(ir(255*std::sqrt(1-r*r))<<16);
        }
        Canvas rose({64,64});
        rose.ellipse(32,32,31,31,rgb(0x111227));
        ring(rose,{32,32},26,gold);
        for(int i=0;i<12;++i) {
            float angle=tau*i/12;
            Vec2 d{cos(angle),sin(angle)},n{-d.y,d.x},o{32,32};
            rose.polygon({snap(o+d*4),snap(o+d*14+n*3),snap(o+d*24),snap(o+d*14-n*3)},
                i%2?rgb(0xffd173):rgb(0x76e8ff));
        }
        rose.ellipse(32,32,3,3,pale);
        cookie=rose.snapshot();
    }
};
void jewel(Frame& f,const Atlas& a,Point p,Id id,bool enabled,bool detailed) {
    auto& c=f.canvas;
    int x=p.x,y=p.y;
    int s=detailed?25:16;
    c.ellipse(x,y+4,s+4,s+5,rgb(0x090c1f,145));
    steps(c,x,y+3,s+2,midnight);
    steps(c,x,y,s+2,rgb(0x0e1831));
    steps(c,x,y,s,brass);
    steps(c,x,y,s-1,rgb(0x473041));
    steps(c,x,y,s-4,rgb(0x6e7a8a));
    steps(c,x,y,s-6,midnight);
    for(int i=0;i<8;++i) {
        float t=tau*(i+.5f)/8;
        c.ellipse(x+ir(cos(t)*(s-2)),y+ir(sin(t)*(s-2)),1,1,gold);
    }
    int r=s-7;
    c.ellipse(x,y,r,r,rgb(0x14738a));
    for(int j=0;j<8;++j) {
        float t=tau*(j+.5f)/8;
        c.polygon({{x,y},{x+ir(r*cos(t)),y+ir(r*sin(t))},
            {x+ir(r*cos(t+tau/8)),y+ir(r*sin(t+tau/8))}},
            mix(rgb(0x213463),rgb(0x66bfbc),.49f-.41f*sin(t)));
    }
    ring(c,{float(x),float(y)},float(r-1),rgb(0x4693a6));
    c.ellipse(x,y,3,3,midnight);
    c.line(x-2,y,x+2,y,pale);
    c.line(x,y-3,x,y+3,jade);

    Surface srf;
    srf.occlusion=1; srf.height=.87f; srf.depth=.21f;
    srf.lightMask=uint16_t(x<240?1:2);
    if(id==Id::ColoredShadow && enabled)
        srf.transmission=x<240?rgb(0xfa275f):rgb(0x24bbff);
    SurfaceImages maps{};
    maps.mask=&a.mask;
    f.surface().stamp({x-s,y-s,s*2+1,s*2+1},maps,srf);
    if(!detailed) return;

    srf.height=.2f;
    if(id!=Id::NormalMapping || enabled) maps.normals=&a.normal;
    if(id==Id::EmissionMapping && enabled) { maps.emission=&a.emission;srf.radiance=2.55f; }
    if(id==Id::SpecularMapping && enabled) maps.specular=&a.specular;
    if(id==Id::HeightMapping && enabled) maps.height=&a.height;
    f.surface().stamp({x-r,y-r,2*r+1,2*r+1},maps,srf);
}
} // namespace

void observatory(px::Frame& f,Id id,bool enabled,float time) {
    using namespace px;
    static const auto dial=mosaic();
    static const Atlas atlas;
    static auto cookie=std::make_shared<Sprite>(atlas.cookie);
    auto& c=f.canvas;
    auto& fx=f.fx;
    c.sprite(dial,0,0);
    fx.vignette=.58f; fx.bloom=.43f;
    fx.lighting.ambient={.49f,.57f,.78f};
    fx.lighting.heightScale=45;
    auto& surface=f.surface();
    Surface floor;floor.depth=.86f;
    if(id==Id::LightMask) {
        floor.lightMask=1;surface.fill({0,0,240,270},floor);
        floor.lightMask=2;surface.fill({240,0,240,270},floor);
    } else surface.fill({0,0,480,270},floor);
    bool mapped=id>=Id::NormalMapping && id<=Id::HeightMapping;
    bool shadow=id==Id::Dynamic2DShadow || id==Id::SoftShadow || id==Id::ColoredShadow ||
                id==Id::PixelatedShadow || id==Id::VolumetricLighting;
    bool showLamp=true;
    int number=mapped?5:7;
    for(int j=0;j<number;++j) {
        float phase=float(j)/number-.25f;
        auto p=radial(phase,mapped?76.f:84.f);
        jewel(f,atlas,snap(p),id,enabled,mapped);
    }
    for(int k=0;k<4;k++) {
        int x=k%2?413:67,y=k/2?215:55;
        c.ellipse(x,y,11,11,midnight);
        ring(c,{float(x),float(y)},9,brass);
        c.ellipse(x,y,4,4,jade);
        c.ellipse(x,y,2,2,pale);
        f.light({float(x),float(y),73,jade,.79f});
    }
    Vec2 pos=center+Vec2{cos(time*1.17f)*47.f,sin(time*1.17f)*40.f};
    Light lamp{pos.x,pos.y,253,rgb(0xffaf53),1.47f};
    lamp.shadows=shadow && (enabled || id!=Id::Dynamic2DShadow);
    if(mapped) {
        lamp.radius=219; lamp.power=2.9f; lamp.color=rgb(0xffe69a);
        fx.lighting.diffuse=.85f;
        fx.lighting.ambient={.34f,.43f,.53f};
        fx.lighting.heightScale=77;
    }
    if(id==Id::PointLight || id==Id::PixelAwareLighting || id==Id::SpotLight ||
       id==Id::DirectionalLight || id==Id::AreaLight) {
        if(!enabled) lamp.power=0;
        if(id==Id::PointLight) lamp.radius=186;
        if(id==Id::PixelAwareLighting) {
            lamp.radius=106; lamp.color=jade;
            fx.lighting.diffuse=.77f;
            fx.lighting.heightScale=55;
        }
    }
    if(id==Id::SpotLight || id==Id::VolumetricLighting) {
        lamp.x=210+cos(time)*82; lamp.y=23;
        lamp.direction={.44f*sin(time*1.8f),1};lamp.kind=LightKind::Spot;
        lamp.angle=49;lamp.feather=7;lamp.radius=342;lamp.power=enabled?2.2f:0.f;
        if(id==Id::VolumetricLighting) {
            lamp.power=.92f;
            fx.atmosphere.volumeFog=.44f;
            if(enabled) fx.atmosphere.volumeLight=1.42f;
        }
    }
    if(id==Id::DirectionalLight) {
        lamp.kind=LightKind::Directional;lamp.shadows=true;lamp.power*=.47f;
        lamp.direction={cos(time),sin(time)};lamp.radius=215;showLamp=false;
    }
    if(id==Id::AreaLight) {
        lamp.kind=LightKind::Area;lamp.extent={126,23};lamp.radius=98;
        c.rect(ir(lamp.x)-63,ir(lamp.y)-11,126,23,rgb(0xffd67b));
        c.rect(ir(lamp.x)-61,ir(lamp.y)-9,122,19,rgb(0xfffcd5));
        showLamp=false;
    }
    if(id==Id::AmbientLight) {
        lamp.power=.55f;
        fx.lighting.ambient=enabled?Vec3{.58f,.87f,.91f}:Vec3{.081f,.087f,.138f};
    }
    if(id==Id::SoftShadow && enabled) lamp.softness=21;
    if(id==Id::PixelatedShadow && enabled) fx.lighting.shadowPixel=9;
    if(id==Id::ContactShadow || id==Id::AmbientOcclusion) {
        lamp.power=.54f;
        fx.lighting.ambient={.97f,1,1.18f};
        fx.lighting.occlusionRadius=id==Id::ContactShadow?24.f:17.f;
        if(enabled && id==Id::ContactShadow) fx.lighting.contact=1.1f;
        if(enabled && id==Id::AmbientOcclusion) fx.lighting.occlusion=1.6f;
    }
    if(id==Id::GlobalIllumination2D) {
        lamp.radius=90; lamp.power=1.2f;
        fx.lighting.ambient={.31f,.32f,.4f};
        fx.lighting.bounceRadius=42;
        Surface glow;
        glow.radiance=3;glow.emission=rgb(0x16e8bd);
        surface.fill({103,39,5,190},glow);
        glow.emission=rgb(0xff3d59);surface.fill({371,39,5,190},glow);
        if(enabled) fx.lighting.indirect=1.78f;
    }
    if(id==Id::LightMask && enabled) lamp.mask=1;
    if(id==Id::LightCookie) {
        lamp.x=240;lamp.y=135;lamp.radius=151;lamp.direction={sin(time*.5f),cos(time*.5f)};
        lamp.power=2.87f;lamp.color=rgb(0xffefcd);
        if(enabled) lamp.cookie=cookie;
    }
    if(id==Id::LightFlickering && enabled) {lamp.flicker=.94f;lamp.frequency=9.8f;}
    f.light(lamp);
    if(showLamp) {
        int x=ir(lamp.x),y=ir(lamp.y);
        ring(c,{float(x),float(y)},10,brass);
        for(int i=0;i<4;++i) {
            float phase=i*tau/4+time;
            c.ellipse(x+ir(cos(phase)*13),y+ir(sin(phase)*13),1,1,gold);
        }
        c.ellipse(x,y,6,6,rgb(0xff8742));
        c.ellipse(x,y,4,4,gold); c.ellipse(x,y,2,2,rgb(0xfffdf3));
    }
}
} // namespace gallery
