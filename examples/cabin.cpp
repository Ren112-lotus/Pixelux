#include "art.hpp"

namespace lake {
namespace {
constexpr Color ink=rgb(0x17152e), dark=rgb(0x2a1d37), wood=rgb(0x593044);
constexpr Color beam=rgb(0x8c4851), rim=rgb(0xc37a60);
constexpr Color honey=rgb(0xffba50), fire=rgb(0xff7c37), core=rgb(0xffec90);

void chimney(Art& a,float x,float y) {
    // Smoke dissolves into the star field in overlapping wisps.
    for(int i=43;i>=0;--i) {
        float u=fract(i/44.f+a.time*.097f),dx=u*u*34+u*6*sin(u*12-a.time*.94f);
        float px=x+4+dx, py=y-u*58;
        float s=(1+u*9)*(.88f+.22f*sin(u*26-a.time*2));
        a.oval(px,py,s,s*.73f,fade(a.tone(0xe5c6f2,0xffdaa8,0xffecd4),.095f*(1-u)));
        if (i%3==0) a.dot(px-s*.7f,py,rgb(0xffd27d,unsigned((1-u)*166)));
    }
    a.box(x-1,y,12,37,ink);
    a.box(x,y,9,35,rgb(0x593041));
    a.box(x,y,3,34,rgb(0x985051));
    Random r(814);
    for (int row=0;row<8;row++) {
        for(int col=0;col<2;col++)
            a.box(x+col*4,y+row*4,4,3,r.chance(.52f)?rgb(0x7a3d45):rgb(0x472137));
        a.box(x+(row%2)*3+1,y+row*4,1,3,dark);
    }
    a.box(x-3,y-1,17,5,dark);
    a.box(x-3,y-1,16,1,rim);
    a.box(x-1,y+5,12,2,beam);
    a.box(x-1,y+7,12,1,ink);
    a.box(x-1,y-2,13,1,rgb(0x678690));
    a.box(x+2,y-4,7,2,rgb(0x362338));
}
void window(Art& a,float x,float y,int w,int h,unsigned seed,bool shutters=true) {
    Random r(seed);
    a.box(x-3,y-3,w+6,h+6,ink);
    a.box(x-2,y-2,w+4,h+3,beam);
    a.box(x-1,y-1,w+2,h+2,dark);
    for(int i=0;i<h;++i) {
        auto c=mix(fire,core,smooth(i/(h*.72f)));
        a.box(x,y+i,w,1,c);
    }
    a.box(x+1,y+1,2,h-2,rgb(0xff892b));
    a.box(x+w-2,y,2,h,rgb(0xff7229));
    for(int i=0;i<w;i++) {
        float high=r.range(.6f,3.2f);
        a.box(x+i,y+h-high,1,high,rgb(0xe66028));
    }
    a.box(x+w/2-1,y,2,h,rgb(0x672a28));
    a.box(x,y+h*.43f,w,1,rgb(0x773022));
    if (w>=16) {
        a.box(x+3,y,1,h,wood);
        a.box(x+w-4,y,1,h,wood);
    }
    a.box(x-4,y+h+1,w+8,3,ink);
    a.box(x-4,y+h+1,w+8,1,rim);
    if (shutters) {
        for(int i=0;i<2;++i) {
            float xx=i==0?x-6:x+w+2;
            a.box(xx-1,y-1,5,h+2,ink);
            a.box(xx,y,3,h,wood);
            a.box(xx+(i?0:2),y,1,h,beam);
            for(int dy=1;dy<h;dy+=4) a.box(xx,y+dy,3,1,dark);
        }
    }
    a.light(x+w*.5f,y+h*.5f,w*1.9f+9,rgb(0xff7024),.56f+.035f*sin(seed+a.time*4.7f));
}
void roundWindow(Art& a,float x,float y) {
    a.oval(x,y,12,12,ink);
    a.oval(x,y,11,11,beam);
    a.oval(x,y,10,10,rgb(0x351d2e));
    a.oval(x,y,8,8,fire);
    a.oval(x,y,7,7,honey);
    a.oval(x,y,6,6,core);
    for(int i=0;i<8;++i) {
        float r=i*pi*.25f;
        a.line(x,y,x+8*cos(r),y+8*sin(r),wood);
    }
    a.oval(x,y,3,3,wood);
    a.oval(x,y,2,2,core);
    a.dot(x-7,y-7,rim);
    a.box(x-4,y+10,8,1,rim);
    a.light(x,y,33,rgb(0xff872d),.68f);
}
void door(Art& a,float x,float y) {
    a.oval(x,y-21,11,11,ink); a.box(x-11,y-21,23,22,ink);
    a.oval(x,y-21,9,9,beam); a.box(x-9,y-21,19,21,beam);
    a.oval(x,y-21,8,8,dark); a.box(x-8,y-21,17,21,dark);
    a.oval(x,y-21,6,6,honey);
    a.box(x-7,y-21,15,21,wood);
    for (int i=-7;i<=7;i+=4) {
        a.box(x+i,y-21,1,21,dark);
        a.box(x+i+1,y-20,1,20,beam);
    }
    a.box(x-8,y-22,16,2,ink);
    a.line(x,y-21,x,y-28,wood);
    a.line(x,y-21,x-5,y-26,wood); a.line(x,y-21,x+5,y-26,wood);
    a.box(x-7,y-15,5,2,dark);
    a.box(x-7,y-5,5,2,dark);
    a.box(x+3,y-13,3,5,ink); a.box(x+4,y-12,2,2,honey);
    a.box(x-8,y,16,1,honey);
    a.light(x,y-23,20,fire,.4f);
}
void stoneBase(Art& a) {
    Random r(766);
    a.box(306,189,128,18,ink);
    for (int j=0;j<4;++j) {
        for(int x=306+(j%2)*-4;x<431;x+=9) {
            auto color=r.chance(.64f)?rgb(0x46304a):rgb(0x31263e);
            a.box(x,189+j*4,8,3.5f,color);
            a.box(x+1,189+j*4,6,1,mix(color,rgb(0x9e6271),.3f));
        }
    }
}
void walls(Art& a) {
    stoneBase(a);
    Random r(664);
    Color plaster=a.tone(0xad6557,0xc77b50,0xf2b66b);
    a.box(306,144,123,46,ink);
    a.box(310,144,65,44,plaster);
    a.box(377,139,50,49,wood);
    a.tri(302,151,344,81,383,151,dark);
    a.tri(309,151,344,95,377,151,beam);
    for (int j=0;j<14;++j) {
        float half=(j+1)*2.34f;
        a.box(344-half,99+j*4,half*2,3.5f,r.chance(.5f)?wood:rgb(0x6d3946));
        a.box(344-half,99+j*4,half*2,.72f,rgb(0x98504b,141));
    }
    for(int i=0;i<48;++i) {
        float x=r.range(311,418),y=r.range(156,188);
        a.box(x,y,r.range(1,6),1,fade(beam,r.range(.25f,.6f)));
    }
    for(int j=0;j<11;++j) {
        a.box(377,145+j*4,49,1,dark);
        a.box(377,146+j*4,49,1,rgb(0x713b40));
    }
    for(int x:{307,336,354,376,401,426}) {
        a.box(x-2,145,6,48,ink);
        a.box(x-1,146,3,44,wood);
        a.box(x-1,147,1,43,beam);
    }
    a.box(306,145,120,7,ink);
    a.box(306,146,119,3,wood);
    a.box(306,147,119,1,beam);
    a.box(306,189,124,4,ink);
    a.box(306,189,124,1,rim);
    a.beam(306,166,322,150,3,dark);
    a.beam(361,150,377,166,4,dark);
    a.beam(379,167,396,150,3,dark);
    a.beam(404,151,424,168,3,dark);
    a.beam(309,146,344,100,4,dark);
    a.beam(378,148,344,100,4,dark);
    a.box(342,95,5,50,dark);
    a.box(345,99,1,44,rim);
    roundWindow(a,344,126);
    window(a,314,163,16,19,83);
    door(a,352,199);
    window(a,384,162,12,17,258,false);
    window(a,408,162,12,17,26,false);
    for(int i=0;i<4;++i) {
        a.box(340-i*2,199+i*2,25+i*4,3,ink);
        a.box(340-i*2,199+i*2,25+i*4,1,i==0?rim:beam);
        a.box(347-i,199+i*2,8+i*2,1,fade(honey,.73f-i*.12f));
    }
}
void roof(Art& a) {
    const auto tile=a.tone(0x22415b,0x533557,0x235865);
    const auto tileLight=a.tone(0x498290,0x9a5660,0x61a390);
    const auto tileDark=a.tone(0x172440,0x291e41,0x183750);
    Random r(114);
    // Project each course of overlapping shingles onto the pitched roof.
    auto edgeX=[](float t){return 344+30*t+14*t*t*t;};
    auto edgeY=[](float t){return 84+71*t;};
    auto width=[](float t){return 47+7*t;};
    auto lift=[](float t){return 5-13*t;};
    for(int row=13;row>=0;--row) {
        float t=row/14.f,t2=(row+1.34f)/14;
        float ax=edgeX(t),ay=edgeY(t),bx=edgeX(t2),by=edgeY(t2);
        a.quad(ax,ay,ax+width(t),ay+lift(t),bx+width(t2),by+lift(t2),bx,by,tileDark);
        for(int j=0;j<9;++j) {
            float u=j/9.f,v=(j+1)/9.f;
            float x0=ax+width(t)*u,y0=ay+lift(t)*u;
            float x1=bx+width(t2)*u,y1=by+lift(t2)*u-1;
            Color c=mix(tileDark,tile,r.range(.54f,1));
            if(r.chance(.18f)) c=mix(c,tileLight,.31f);
            a.quad(x0,y0,ax+width(t)*v,ay+lift(t)*v,x1+5,y1,x1,y1,c);
            if(r.chance(.7f)) a.box(x1,y1-1,r.range(2,5),1,mix(c,tileLight,.52f));
            if(r.chance(.14f)) a.dot(x1+1,y1-2,tileLight);
        }
    }
    a.beam(343,84,394,89,6,ink);
    a.beam(343,82,394,87,3,tileLight);
    a.beam(382,158,446,149,7,ink);
    a.beam(382,156,446,147,2,beam);
    a.beam(380,155,446,146,1,rim);
    for(int s:{-1,1}) {
        auto slope=[&](float u){return 344+s*(30*u+14*u*u*u);};
        for(int i=0;i<14;i++) {
            float t=i/14.f,t2=(i+1.f)/14;
            float x=slope(t),y=edgeY(t),xx=slope(t2),yy=edgeY(t2);
            a.beam(x,y-1,xx,yy+2,10,ink);
            a.beam(x,y-1,xx,yy+1,6,wood);
            a.beam(x+s*2,y-1,xx+s*2,yy,2,beam);
            a.beam(x+s*4,y-1,xx+s*4,yy+1,2,s==-1?tileLight:tile);
            if (s==-1 || r.chance(.41f)) a.line(x+s*5,y-1,xx+s*5,yy,rim);
            if (i%2==0) a.dot(x,y,rim);
        }
        a.box(slope(1)-5,153,10,6,ink);
        a.box(slope(1)-6,152,12,3,beam);
        a.box(slope(1)-5,152,10,1,rim);
    }
    a.oval(344,82,5,4,ink); a.oval(344,82,3,3,beam);
    a.box(343,74,2,9,dark); a.dot(343,74,honey);
    // Dormer and flashing.
    a.quad(381,125,393,110,403,122,403,138,dark);
    a.box(381,123,22,15,wood);
    a.tri(376,125,391,105,408,124,ink);
    a.tri(381,124,391,112,403,124,beam);
    a.beam(376,126,391,106,3,tileLight);
    a.beam(391,106,409,125,3,tileDark);
    a.beam(392,104,410,123,1,tileLight);
    window(a,387,121,9,12,4,false);
    for(int i=0;i<42;i++) {
        float x=r.range(387,444),y=155-(x-387)*.15f;
        a.oval(x,y-2,r.range(.5f,2.5f),1,r.chance(.5f)?rgb(0x274957):rgb(0x37685b));
        if (r.chance(.4f)) a.box(x,y-3,3,1,rgb(0x84a767));
    }
}
void flowerBox(Art& a,float x,float y,int w,int seed) {
    a.box(x,y,w,5,dark);
    a.box(x,y,w,1,rim);
    a.box(x+2,y+2,w-4,1,wood);
    Random r(seed);
    for(int i=0;i<w*2;i++) {
        float xx=x+r.range(0,w),yy=y-r.range(0,4);
        a.box(xx,yy,2,2,r.chance(.5f)?rgb(0x34514a):rgb(0x647744));
        if (r.chance(.52f)) a.dot(xx,yy-1,r.chance(.5f)?rgb(0xef5371):rgb(0xffdf81));
    }
}
} // namespace

void lantern(Art& a,float x,float y,float size,float phase) {
    float strength=.95f+.06f*sin(phase+a.time*4)+.04f*sin(phase*7+a.time*7);
    a.box(x-size*2,y-size*4,size*5,size*9,dark);
    a.oval(x,y,size*2.8f,size*3.4f,fire);
    a.box(x-size*1.5f,y-size*2.6f,size*3.8f,size*5.8f,honey);
    a.box(x-size*.5f,y-size*2,size*1.9f,size*4,core);
    a.box(x-size*2,y-size*4,size*5,size,wood);
    a.box(x-size*2,y+size*3,size*5,size,beam);
    a.line(x,y+size*4,x-.7f+sin(a.time*1.8f+phase),y+size*6,fire);
    a.light(x,y,size*27,rgb(0xff7621),strength*.8f);
    a.light(x,y,size*9,rgb(0xffbd4f),strength*.4f);
}
void cabin(Art& a) {
    a.layer(1);
    if (a.left()>461 || a.right()<276) return;
    chimney(a,375,70);
    walls(a);
    roof(a);
    flowerBox(a,311,184,22,91);
    flowerBox(a,381,181,17,18);
    flowerBox(a,405,181,17,47);
    a.box(296,159,15,2,ink);
    a.line(308,169,299,160,wood);
    a.line(297,160,297,169,ink);
    lantern(a,297,172,1.25f,2);
    a.line(367,152,367,161,ink);
    lantern(a,367,165,.84f,8);
    a.light(324,193,38,fire,.23f);
    a.light(353,204,22,honey,.24f);
}
} // namespace lake
