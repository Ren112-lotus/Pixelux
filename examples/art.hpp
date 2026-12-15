#pragma once
#include <pixelux/pixelux.hpp>
#include <cmath>
#include <algorithm>
#include <array>
#include <string_view>

namespace lake {
using namespace px;
using std::abs;
using std::cos;
using std::sin;
using std::sqrt;
using std::min;
using std::max;
constexpr float pi=3.14159265f;
constexpr float horizon=169.f;
constexpr float ground=207.f;
inline int ir(float v) { return int(std::round(v)); }
inline float clamp(float v) { return std::clamp(v,0.f,1.f); }
inline float fract(float v) { return v-std::floor(v); }
inline float smooth(float v) { v=clamp(v); return v*v*(3-2*v); }
inline Color fade(Color c,float amount) { return alpha(c,unsigned(255*clamp(amount))); }
inline unsigned hash(unsigned i) {
    i^=i>>16; i*=0x7feb352d; i^=i>>15; i*=0x846ca68b; return i^(i>>16);
}
inline float lattice(int x,int y,int seed=0) {
    return float(hash(unsigned(x)*739393u+unsigned(y)*19349663u+unsigned(seed))>>8)/16777216.f;
}
inline float noise(float x,float y,int seed=0) {
    int i=int(std::floor(x)),j=int(std::floor(y));
    float fx=smooth(x-i), fy=smooth(y-j);
    return std::lerp(std::lerp(lattice(i,j,seed),lattice(i+1,j,seed),fx),
                     std::lerp(lattice(i,j+1,seed),lattice(i+1,j+1,seed),fx),fy);
}
struct Random {
    unsigned state;
    explicit Random(unsigned seed) : state(seed) {}
    float next() { state+=0x9e3779b9u; return float(hash(state)>>8)/16777216.f; }
    float range(float a,float b) { return a+(b-a)*next(); }
    int integer(int a,int b) { return a+int(next()*(b-a+1)); }
    bool chance(float p) { return next()<p; }
};

struct Art {
    Frame& f;
    Canvas& c;
    float time;
    float cam;
    float summer, dawn;
    float scale,offset=0,extraX=0;
    bool lockParallax=false;
    const Water* customWater=nullptr;
    Art(Frame& frame,float clock,float camera,float warm,float sun):
        f(frame),c(frame.canvas),time(clock),cam(camera),summer(warm),dawn(sun),
        scale(c.height()/270.f) { layer(1); }
    // One world unit is one pixel at 480x270. The view widens on ultrawide displays.
    void layer(float parallax) {
        const Camera eye{{cam,0},scale};
        offset=std::round(c.width()*.5f+extraX+eye.project({-240,0},lockParallax?1:parallax).x);
    }
    float left() const { return -offset/scale; }
    float right() const { return (c.width()-offset)/scale; }
    int X(float v) const { return ir(v*scale+offset); }
    int Y(float v) const { return ir(v*scale); }
    Color tone(unsigned night,unsigned sunset,unsigned morning) const {
        if (dawn>=1) return rgb(morning);
        if (summer>=1) return rgb(sunset);
        auto a=rgb(night);
        if (summer>0) a=mix(a,rgb(sunset),summer/(1-dawn));
        return dawn>0 ? mix(a,rgb(morning),dawn) : a;
    }
    void dot(float x,float y,Color col) {
        if (scale<1.5f) c.pixel(X(x),Y(y),col);
        else c.rect(X(x),Y(y),max(1,Y(.76f)),max(1,Y(.76f)),col);
    }
    void box(float x,float y,float w,float h,Color col) {
        if (w<=0 || h<=0) return;
        c.rect(X(x),Y(y),max(1,X(x+w)-X(x)),max(1,Y(y+h)-Y(y)),col);
    }
    void oval(float x,float y,float rx,float ry,Color col) {
        c.ellipse(X(x),Y(y),max(0,Y(rx)),max(0,Y(ry)),col);
    }
    void line(float x1,float y1,float x2,float y2,Color col) {
        c.line(X(x1),Y(y1),X(x2),Y(y2),col);
    }
    void tri(float ax,float ay,float bx,float by,float cx,float cy,Color col) {
        c.polygon({{X(ax),Y(ay)},{X(bx),Y(by)},{X(cx),Y(cy)}},col);
    }
    void quad(float ax,float ay,float bx,float by,float cx,float cy,float dx,float dy,Color col) {
        c.polygon({{X(ax),Y(ay)},{X(bx),Y(by)},{X(cx),Y(cy)},{X(dx),Y(dy)}},col);
    }
    void light(float x,float y,float radius,Color col,float power) {
        if (x+radius<left() || x-radius>right() || y+radius<0 || y-radius>270) return;
        f.light({float(X(x)),float(Y(y)),radius*scale,col,power});
    }
    void beam(float x,float y,float x2,float y2,float thickness,Color color) {
        float dx=x2-x,dy=y2-y,len=std::hypot(dx,dy);
        if (len<.01f) return;
        float ix=dy*.5f*thickness/len, iy=-dx*.5f*thickness/len;
        if (thickness*scale<1.2f) line(x,y,x2,y2,color);
        else quad(x+ix,y+iy,x2+ix,y2+iy,x2-ix,y2-iy,x-ix,y-iy,color);
    }
    void sparkle(float x,float y,float size,Color color) {
        line(x-size,y,x+size,y,fade(color,.59f));
        line(x,y-size-1,x,y+size+1,fade(color,.68f));
        dot(x,y,color);
    }
};
// Cache immutable scenery as scrollable horizontal bands. Store only the
// occupied rows and lazily render each time-of-day palette on first use.
struct Band {
    Size size{};
    std::array<std::vector<Color>,3> images;
    template<class Paint> void draw(Art& a,float parallax,int top,int bottom,Paint paint) {
        a.layer(parallax);
        Size screen=a.c.size();
        int width=screen.w+int(std::ceil(610*parallax*a.scale))+2;
        if (!validResolution({width,screen.h})) { paint(a); return; }
        if (screen!=size) { size=screen; images={}; }
        int start=a.Y(float(top)),end=min(screen.h,a.Y(float(bottom))+1);
        int dx=ir(screen.w*.5f-240*a.scale)-ir(a.offset);
        if(dx<0 || dx>width-screen.w) { paint(a);return; }
        const float weights[]={clamp(1-a.summer-a.dawn),a.summer,a.dawn};
        int base=0;
        for(int i=0;i<3;++i) {
            if(weights[i]<=0) continue;
            if (weights[i]>weights[base]) base=i;
            if(!images[i].empty()) continue;
            Frame buffer;
            buffer.canvas.resize({width,screen.h});
            Art wide(buffer,0,0,i==1,i==2);
            wide.extraX=(screen.w-width)*.5f;
            wide.layer(parallax);
            paint(wide);
            auto pixels=buffer.canvas.data();
            images[i].assign(pixels.begin()+start*width,pixels.begin()+end*width);
        }
        auto data=a.c.data();
        for(int j=start;j<end;++j) {
            int offset=(j-start)*width+dx;
            auto* src=images[base].data()+offset;
            auto* dst=data.data()+j*screen.w;
            if (top==0 && weights[base]==1) {
                std::copy_n(src,screen.w,dst);
                continue;
            }
            for(int i=0;i<screen.w;++i) {
                Color c=src[i];
                if (!c) continue;
                if(weights[base]<1) {
                    float total=weights[base];
                    for(int k=0;k<3;++k) if(k!=base && weights[k]>0) {
                        total+=weights[k];
                        c=mix(c,images[k][offset+i],weights[k]/total);
                    }
                }
                dst[i]=c;
            }
        }
    }
};
struct Scenery { Band sky, ridges[2], forest[3]; };
void sky(Art& a,Scenery& cache);
void distance(Art& a,Scenery& cache,bool reflect=true);
void tableau(Art& a,Scenery& cache,bool framing=true);
void hillside(Art& a);
void cabin(Art& a);
void garden(Art& a);
void pier(Art& a);
void foreground(Art& a);
void lantern(Art& a,float x,float y,float size,float phase);
void pine(Art& a,float x,float base,float h,float width,Color deep,Color mid,unsigned seed);
void blossoms(Art& a,float x,float y,float w,float h,float light,unsigned seed);
void signText(Art& a,float x,float y,std::string_view str,Color col);
} // namespace lake
