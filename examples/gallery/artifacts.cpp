#include "artifacts.hpp"
#include "exhibits.hpp"
#include <numbers>
namespace gallery {
namespace {
using namespace px;
using lake::ir;
using std::sin;
using std::cos;
constexpr float tau=2*std::numbers::pi_v<float>;
constexpr Color ink=rgb(0x0e1026),navy=rgb(0x1e2e54),purple=rgb(0x624584);
constexpr Color blue=rgb(0x237e9d),cyan=rgb(0x48dace),mint=rgb(0xb7ffe3),white=rgb(0xfff2bd);
constexpr Color brass=rgb(0xdb8755),amber=rgb(0xffc15e);

void circle(Canvas& c,int x,int y,int r,Color color,float from=0,float span=tau) {
    int n=std::max(12,int(span*r));
    for(int j=0;j<n;++j) {
        float a=from+j*span/n,b=from+(j+1)*span/n;
        c.line(x+ir(cos(a)*r),y+ir(sin(a)*r),x+ir(cos(b)*r),y+ir(sin(b)*r),color);
    }
}
Sprite wings() {
    Canvas c({113,89});
    c.clear();
    c.polygon({{55,39},{34,16},{16,6},{2,3},{4,18},{9,31},{18,43},{30,48},{53,52}},ink);
    c.polygon({{48,44},{15,43},{13,55},{21,69},{18,85},{25,80},{32,68},{43,65},{54,52}},ink);
    c.polygon({{53,44},{31,45},{22,49},{18,55},{24,68},{21,80},{31,65},{44,61},{53,51}},purple);
    c.polygon({{52,47},{32,48},{22,52},{21,56},{28,65},{40,61},{52,52}},blue);
    c.polygon({{49,48},{33,50},{24,55},{31,62},{43,58}},cyan);
    c.line(23,75,31,61,mint); c.line(29,62,45,53,mint);
    c.ellipse(33,55,5,4,navy);c.ellipse(33,55,3,3,brass);c.ellipse(34,54,2,2,white);
    c.polygon({{52,39},{34,19},{15,8},{4,6},{7,20},{15,35},{26,44},{51,49}},navy);
    c.polygon({{51,40},{28,18},{9,9},{11,19},{17,31},{35,44},{53,46}},blue);
    c.polygon({{51,40},{27,20},{12,12},{20,29},{36,38},{51,45}},cyan);
    c.polygon({{50,41},{33,26},{18,17},{22,26},{38,36}},mint);
    c.line(4,5,18,10,amber); c.line(18,10,36,22,brass);c.line(36,22,53,40,amber);
    c.line(6,9,12,25,cyan);c.line(12,25,22,39,blue);
    for(auto q:{Point{12,12},Point{17,31},Point{30,41},Point{39,47},Point{34,17}}) c.line(q.x,q.y,52,46,navy);
    for(int i=0;i<14;++i) {
        float t=i/14.f;
        int x=ir(9+12*t+19*t*t),y=ir(20+40*t-13*t*t);
        c.rect(x,y,2,2,i%3?cyan:white);
    }
    c.ellipse(30,28,9,7,navy);c.ellipse(30,28,7,6,brass);
    c.ellipse(30,28,6,5,amber);c.ellipse(32,27,5,4,ink);
    c.line(31,25,31,29,mint);c.line(29,27,33,27,mint);
    for(auto q:{Point{20,18},Point{11,16},Point{40,31},Point{41,39},Point{24,41},Point{22,54},Point{43,55}})
        c.rect(q.x,q.y,2,1,white);
    c.line(55,36,49,24,brass);c.line(49,24,43,21,amber);c.ellipse(42,21,1,1,white);
    for(int y=0;y<c.height();y++) for(int x=0;x<56;x++) c.pixel(112-x,y,c.get(x,y));
    c.ellipse(56,47,5,16,ink); c.ellipse(56,46,3,13,brass);
    for(int i=0;i<5;i++) c.rect(53,43+i*4,7,2,navy);
    c.ellipse(56,38,4,4,amber);c.ellipse(56,38,2,2,white);
    c.ellipse(56,46,3,5,ink);c.ellipse(56,46,1,3,mint);
    return c.snapshot();
}
Sprite flow() {
    Sprite image{96,72,{}};
    for(int j=0;j<72;j++) for(int i=0;i<96;i++) {
        Vec2 dir=normalized({36.f-j,i-48.f});
        image.pixels.push_back(rgb((ir((dir.x+1)*127.5f)<<16)|(ir((dir.y+1)*127.5f)<<8)));
    }
    return image;
}
void compass(Frame& f,bool high,float time) {
    auto& base=f.canvas;
    auto rect=f.destination;
    auto size=f.overlayImage()->size();
    Canvas& c=high?f.overlay(size):base;
    int scale=high?2:1;
    int x=(high?rect.x:0)+139*scale,y=(high?rect.y:0)+61*scale;
    circle(c,x,y,40*scale,white);
    circle(c,x,y,48*scale,alpha(amber,174));
    circle(c,x,y,53*scale,alpha(white,193),time*.13f,2.28f);
    circle(c,x,y,53*scale,alpha(white,193),time*.13f+3.14159f,2.28f);
    for(int i=0;i<96;++i) {
        float a=i*tau/96.f+time*.13f;
        int inner=(i%4?46:42)*scale;
        c.line(x+ir(cos(a)*inner),y+ir(sin(a)*inner),
               x+ir(cos(a)*48*scale),y+ir(sin(a)*48*scale),i%4?brass:white);
        if(i%12==0) {
            int px=x+ir(cos(a)*53*scale),py=y+ir(sin(a)*53*scale);
            c.ellipse(px,py,3*scale,3*scale,navy);
            circle(c,px,py,3*scale,amber);
            c.ellipse(px,py,scale,scale,white);
        }
    }
    auto image=moth();
    c.blit(image,{0,0,image.w,image.h},
           {(high?rect.x:0)+206*scale,(high?rect.y:0)+48*scale,84*scale,66*scale});
}
} // namespace

const px::Sprite& moth() {
    static const auto img=wings();
    return img;
}
void medallion(px::Frame& f,float t) {
    using namespace px;
    auto& c=f.canvas;
    c.rect(0,0,480,270,rgb(0x060d20,188));
    circle(c,240,135,106,alpha(cyan,111));
    circle(c,240,135,111,alpha(brass,213));
    for(int j=0;j<72;j++) {
        float a=j*tau/72+t*.091f;
        int radius=j%6?104:98;
        c.line(240+ir(cos(a)*radius),135+ir(sin(a)*radius),
               240+ir(cos(a)*109),135+ir(sin(a)*109),j%6?brass:white);
        if(j%6==0) {
            int x=240+ir(cos(a)*112),y=135+ir(sin(a)*112);
            c.ellipse(x,y,4,4,navy);
            circle(c,x,y,4,amber);
            c.ellipse(x,y,1,1,cyan);
        }
    }
    for(int i=0;i<32;i++) {
        float a=t*.21f+i*2.399963f;
        int r=ir(67+24*cos(i*19.2f));
        c.pixel(240+ir(r*cos(a)),135+ir(r*sin(a)),i%3?white:cyan);
    }
}
void foundation(px::Frame& f,Id id,bool on,float t) {
    using namespace px;
    auto& c=f.canvas;
    if(id==Id::DualResolutionRendering) { compass(f,on,t); return; }
    if(id==Id::PixelPerfectRendering || id==Id::IntegerScaling) return;
    if(id==Id::HDRRendering) {
        f.light({125,60,88,rgb(0xffb94a),4.4f});
        f.light({373,134,118,rgb(0xed4a2f),3.2f});
        f.fx.hdr=on;
        f.fx.grade.toneMap=ToneMap::Filmic;
        f.fx.exposure=.54f;
        f.fx.optics.threshold=1.1f;
        f.fx.optics.bloomRadius=1.3f;
        f.fx.bloom=.54f;
        return;
    }
    if(id==Id::PixelSnapping || id==Id::SubpixelRendering) {
        Vec2 pos{158.42f+sin(t*.61f)*48.73f,58.66f+cos(t*1.64f)*26.5f};
        if(on==(id==Id::PixelSnapping)) {
            auto q=snap(pos); c.sprite(moth(),q.x,q.y);
        } else c.subpixel(moth(),pos);
        for(int k=0;k<8;++k) {
            auto p=pos+Vec2{float(68+20*k),sin(k+t)*11+53};
            Sprite s{3,3,{0,cyan,0,white,white,white,0,cyan,0}};
            if(on==(id==Id::PixelSnapping)) {auto q=snap(p); c.sprite(s,q.x,q.y);}
            else c.subpixel(s,p);
        }
        return;
    }
    medallion(f,t);
    const auto& butterfly=moth();
    if(id==Id::RenderLayer) {
        // Submit in reverse depth order to exercise the actual layer sort.
        auto& front=f.layer(on?20:-20).image;
        auto& back=f.layer(0).image;
        front.sprite(butterfly,127,48,2);
        back.ellipse(240,135,70,70,ink);
        back.ellipse(240,135,66,66,brass);
        back.ellipse(240,135,63,63,navy);
        circle(back,240,135,59,cyan);
        return;
    }
    if(id==Id::RenderTexture) {
        RenderTexture icon({131,108});
        icon.ellipse(65,54,53,53,navy);
        circle(icon,65,54,49,amber);
        icon.sprite(butterfly,9,10);
        auto image=icon.snapshot();
        c.sprite(image,174,81);
        if(on) for(int i=0;i<8;++i) {
            float a=t*.39f+tau*i/8;
            c.blit(image,{0,0,131,108},{210+ir(132*cos(a)),111+ir(87*sin(a)),60,49},i%2);
        }
        return;
    }
    if(id==Id::CustomBlendMode) {
        c.sprite(butterfly,127,48,2);
        Canvas discs({240,180});
        discs.ellipse(92,81,71,71,rgb(0xff4c80,188));
        discs.ellipse(149,104,57,57,rgb(0x42e8f1,192));
        Composite options;
        if(on) options.custom=[](Color src,Color dst) {
            return mix(blend(src,dst,Blend::Difference),blend(src,dst,Blend::Screen),.44f);
        };
        composite(c,discs,{120,45},options);
        return;
    }
    Canvas pattern({226,178});
    for(int y=0;y<178;y++) {
        float p=sin(y*.044f+t)*.5f+.5f;
        pattern.rect(0,y,226,1,mix(purple,cyan,p));
        for(int x=0;x<226;x++) {
            float f=sin((x+y)*.11f+t*.78f);
            if(f>.75f) pattern.pixel(x,y,alpha(white,120));
        }
    }
    Canvas silhouette({226,178});
    silhouette.sprite(butterfly,0,0,2);
    auto image=silhouette.snapshot();
    Composite options;
    Stencil stencil(stage);
    if(on && id==Id::StencilMask) {
        stencil.stamp(image,{127,48},1);
        for(int k=0;k<4;k++) stencil.rect({135+k*58,73,9,126},2);
        options.stencil=&stencil;
    }
    if(on && id==Id::SpriteMask) {
        for(int y=0;y<178;y++) for(int x=0;x<226;x++) {
            auto& p=image.pixels[y*226+x];
            p=alpha(p,unsigned((p>>24)*(.16f+.84f*x/225)));
        }
        options.mask=&image;
        options.maskOrigin={127,48};
    }
    composite(c,pattern,{127,48},options);
}

void materials(px::Frame& f,Id id,bool on,float t) {
    using namespace px;
    medallion(f,t);
    SpriteStyle style;
    style.time=t;
    style.glowRadius=12;
    style.glowColor=rgb(0x75fff3);
    static const Sprite currents=flow();
    if(on) switch(id) {
    case Id::Dissolve: style.dissolve=.49f+.39f*sin(t*1.27f-1.32f); break;
    case Id::Hologram: style.hologram=1;break;
    case Id::RimLight: style.rim=1.7f; style.lightDirection={cos(t),sin(t)};break;
    case Id::SpriteOutline: style.outline=3;style.outlineColor=amber;break;
    case Id::InnerGlow: style.innerGlow=1.14f;break;
    case Id::OuterGlow: style.outerGlow=1.3f;break;
    case Id::FlowMapping: style.flowMap=&currents;style.flow=.27f;break;
    case Id::UVAnimation: style.uvVelocity={.25f,.1f};break;
    default: break;
    }
    if(id==Id::ProceduralNoise && on) {
        Sprite image=moth();
        for(int y=0;y<image.h;y++) for(int x=0;x<image.w;x++) {
            auto& c=image.pixels[y*image.w+x];
            if(!(c>>24)) continue;
            Vec2 p{x*.17f-t,y*.18f+t*.4f};
            float n=noise(p,17)*.72f+noise(p*2.3f,90)*.28f;
            c=mix(c,n<.54f?mix(purple,blue,n):mix(amber,white,n),.86f);
        }
        f.canvas.sprite(image,127,48,2);
    } else styledSprite(f.canvas,moth(),{127,48,226,178},style);
}
} // namespace gallery
