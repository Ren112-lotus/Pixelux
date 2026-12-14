#include "exhibits.hpp"

namespace gallery {
namespace {
using namespace px;
using lake::Art;
using lake::ir;
using std::sin;
using std::cos;

constexpr Color dark=rgb(0x13132e),night=rgb(0x23214b),tile=rgb(0x303565),slate=rgb(0x535884);
constexpr Color coral=rgb(0xf07765),gold=rgb(0xffca72),light=rgb(0xfff1aa);
constexpr Color wood=rgb(0x612c49),red=rgb(0xa53a47),edge=rgb(0xee7549);

// Draw both symmetrical pitches a column at a time. A rising tip, tiled ribs,
// and a fine gold edge make the silhouette readable in the mirrored image.
void eaves(Canvas& c,int x,int y,int half,int height) {
    for(int dir:{-1,1}) {
        for(int j=0;j<=half;++j) {
            float t=float(j)/half;
            int start=y-ir(height*(1-t)*(1-t)+std::pow(t,9.f)*6.f);
            int end=y-ir(std::pow(t,6.f)*5.f);
            int px=x+j*dir;
            c.rect(px,start,1,end-start+5,dark);
            c.rect(px,start+1,1,std::max(1,end-start),j%4==0?slate:dir<0?tile:night);
            c.pixel(px,start,j%5?slate:coral);
            c.pixel(px,end+2,j%4==0?edge:red);
            c.pixel(px,end+4,j%6==0?gold:wood);
            if(j%3==0) c.pixel(px,end+1,dark);
        }
        c.line(x+dir*(half-4),y-1,x+dir*(half+1),y-7,gold);
        c.line(x+dir*half,y-6,x+dir*half,y-9,edge);
        c.pixel(x+dir*half,y-10,light);
    }
    c.rect(x-2,y-height-1,5,3,dark);
    c.rect(x-1,y-height-2,3,2,gold);
}
void upperFloor(Art& a,int x,int y,int half,int h) {
    auto& c=a.c;
    c.rect(x-half,y,2*half+1,h,dark);
    for(int j=x-half+2;j<=x+half-4;j+=5) {
        c.rect(j,y+3,4,h-6,red);
        c.rect(j,y+4,3,h-8,edge);
        c.rect(j,y+5,3,h-10,gold);
        c.rect(j+1,y+6,1,h-12,light);
    }
    c.rect(x-half,y+h/2,half*2+1,1,wood);
    for(int dir:{-1,1}) {
        int px=x+dir*half;
        c.rect(px-2,y,5,h,dark);
        c.rect(px-1,y+1,3,h-1,red);
        c.rect(px-1,y+4,1,h-6,coral);
        c.rect(px-1,y+5,3,1,gold);
        a.light(x+dir*.55f*half,y+h*.52f,h*1.36f,rgb(0xff7827),.32f);
    }
    c.rect(x-half-3,y+h-3,2*half+7,3,wood);
    c.rect(x-half-3,y+h-3,2*half+7,1,edge);
}
void dock(Art& a) {
    auto& c=a.c;
    c.rect(247,162,233,7,dark);
    c.rect(247,162,233,1,edge);
    c.rect(250,164,230,1,red);
    for(int i=0;i<14;i++) {
        int x=253+i*17;
        c.rect(x-1,153,3,16,wood);
        c.rect(x,155,1,10,edge);
        c.rect(x-1,153,3,2,gold);
        c.rect(x,156,17,1,red);
        c.rect(x,159,17,1,wood);
        if(i%3==0) lake::lantern(a,x,149,.82f,i);
    }
}
void tower(Art& a) {
    auto& c=a.c;
    constexpr int center=324;
    for(int side:{-1,1}) for(int j=0;j<4;++j) {
        int x=center+side*(45+j*14);
        int y=169;
        lake::pine(a,x,y,31+17*sin(float(j*4+side))+j*3,11,dark,tile,j+254);
    }
    upperFloor(a,center,130,29,33);
    upperFloor(a,center,104,21,25);
    upperFloor(a,center,83,13,22);
    c.rect(center-1,43,3,31,dark);
    c.line(center,43,center,72,edge);
    for(int i=0;i<4;++i) {
        int y=50+i*4;
        c.rect(center-2-i/2,y,5+(i/2)*2,2,dark);
        c.rect(center-1-i/2,y,3+(i/2)*2,1,gold);
    }
    c.ellipse(center,43,2,2,gold);
    c.pixel(center,42,light);
    a.light(center,43,18,gold,.85f);
    eaves(c,center,84,28,16);
    eaves(c,center,107,38,16);
    eaves(c,center,131,49,17);
    c.rect(316,138,17,24,dark);
    c.rect(318,139,13,24,wood);
    c.rect(320,140,9,23,red);
    c.rect(324,140,1,23,dark);
    c.ellipse(324,146,7,7,dark);
    c.ellipse(324,146,5,5,gold);
    c.ellipse(324,146,3,3,light);
    c.rect(324,141,1,11,red);c.rect(319,146,11,1,red);
    a.light(324,146,20,edge,1.1f);
    for(int dir:{-1,1}) for(int i=0;i<3;i++) {
        int x=center+dir*(23+i*10),y=84+i*23;
        c.rect(x,y+1,1,9,dark);
        lake::lantern(a,x,y+11,.72f+.1f*i,dir*13.f+i);
    }
    dock(a);
}
} // namespace

void island(lake::Art& a) {
    a.layer(1);
    tower(a);
    lake::Random r(346);
    for(int i=0;i<18;++i) {
        float phase=r.next()*6.28f;
        float x=r.range(60,249);
        float y=154-106*lake::fract(r.next()+a.time*.029f);
        float size=r.range(.38f,.73f)*std::min(1.f,std::min(y-48,154-y)/12.f);
        if(size<.15f) continue;
        lake::lantern(a,x+sin(phase+a.time*.42f)*6,y,size,phase);
    }
}
void bank(lake::Art& a) {
    auto& c=a.c;
    lake::Random r(192);
    for(int dir:{-1,1}) {
        for(int i=0;i<94;++i) {
            float v=r.next();
            int x=ir(dir==1?64*v:479-64*v);
            int y=ir(209+v*v*26+r.range(-5,9));
            int width=r.integer(4,10);
            c.ellipse(x,y,width,5,rgb(0x0e1129));
            c.ellipse(x,y-3,width-1,2,rgb(0x173348));
            c.rect(x-2,y-5,width,1,rgb(0x2a5365));
            if(r.chance(.54f)) {
                int tx=x+ir(r.range(-7,7)+sin(a.time+v*7)*3),ty=y-r.integer(6,18);
                c.line(x,y-5,tx,ty,rgb(0x357569));
                if(r.chance(.32f)) {
                    c.rect(tx-1,ty,3,2,coral);
                    c.pixel(tx,ty,gold);
                }
            }
        }
        for(int i=0;i<28;++i) {
            int x=r.integer(0,101);
            int y=r.integer(245,272)-x/10;
            if(dir<0) x=480-x;
            int w=r.integer(3,10);
            c.ellipse(x,y,w,w/3,rgb(0x111934));
            c.ellipse(x,y-1,w-1,w/3,rgb(0x255563));
            c.rect(x-w/2,y-w/3-1,w,1,rgb(0x52a79a));
            if(r.chance(.14f)) {
                c.ellipse(x,y-4,4,2,rgb(0xb1467b));
                c.line(x,y-4,x-3,y-7,rgb(0xff9aa1));
                c.line(x,y-4,x+3,y-7,rgb(0xff9aa1));
                c.line(x,y-5,x,y-8,rgb(0xffcfa9));
            }
        }
    }
}
} // namespace gallery
