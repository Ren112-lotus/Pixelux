#include "art.hpp"

namespace lake {
namespace {
constexpr Color bark=rgb(0x23172f), barkLight=rgb(0x5b2941), barkShadow=rgb(0x100f26);
void limb(Art& a,float x1,float y1,float x2,float y2,float r1,float r2,int seed) {
    float dx=x2-x1,dy=y2-y1,n=std::hypot(dx,dy);
    if(n<.1f) return;
    float ux=dy/n,uy=-dx/n;
    Random r(seed);
    auto strip=[&](float l,float h,Color c){
        a.quad(x1+ux*r1*l,y1+uy*r1*l,x1+ux*r1*h,y1+uy*r1*h,
               x2+ux*r2*h,y2+uy*r2*h,x2+ux*r2*l,y2+uy*r2*l,c);
    };
    a.oval(x1,y1,r1,r1,barkShadow);
    strip(-1,1,barkShadow);
    strip(.12f,.93f,bark);
    strip(.68f,.95f,barkLight);
    strip(-.61f,-.46f,bark);
    for (int i=0;i<15;i++) {
        float t=r.range(0,.71f),offset=r.range(-.94f,1.f),end=t+r.range(.04f,.28f);
        float s=offset*std::lerp(r1,r2,t),s2=offset*std::lerp(r1,r2,end);
        a.line(x1+t*dx+ux*s,y1+t*dy+uy*s,x1+end*dx+ux*s2,y1+end*dy+uy*s2,
               r.chance(.48f)?bark:barkShadow);
    }
}
void cherry(Art& a,float x) {
    float dx=x-460;
    auto branch=[&](float x1,float y1,float x2,float y2,float w,float w2){
        limb(a,x1+dx,y1,x2+dx,y2,w,w2,ir(x1+y2));
    };
    branch(461,201,459,163,18,11);
    branch(458,167,473,121,12,10);
    branch(473,126,466,98,10,8);
    branch(466,102,437,73,9,6);
    branch(437,74,399,50,6,4);
    branch(399,50,362,43,4,2);
    branch(361,43,329,53,2,1);
    branch(362,43,342,24,2,1);
    branch(409,56,392,21,3,1);
    branch(438,75,428,26,6,3);
    branch(469,98,481,56,8,4);
    branch(481,56,515,35,5,2);
    branch(472,124,508,96,7,4);
    branch(505,96,531,70,4,2);
    branch(455,188,435,206,7,2);
    branch(469,189,489,205,9,3);
    branch(467,76,457,47,3,2);
    a.line(349+dx,49,349+dx,62,bark);
    lantern(a,349+dx,65,.89f,3);
    a.line(422+dx,68,422+dx,86,bark);
    lantern(a,422+dx,90,1,7);
    Random r(247);
    for(int i=0;i<30;++i) {
        float t=r.next(),bx=339+79*t+dx, by=40+t*16+r.range(-5,4);
        float h=r.range(1,15);
        a.line(bx,by,bx-h*.26f,by+h,bark);
        for(float j=0;j<h;j+=1.7f)
            a.box(bx-j*.26f+r.range(-1,1),by+j,2,2,r.chance(.64f)?rgb(0x842c5e):rgb(0xd64779));
    }
    struct Bough { float x,y,rx,ry,level; };
    constexpr Bough crowns[]={
        {473,49,55,34,.16f},{516,74,49,24,.21f},{424,37,47,27,.22f},
        {360,32,51,17,.21f},{325,47,26,11,.42f},{394,43,35,16,.32f},
        {488,24,43,36,.43f},{413,16,47,19,.43f},{365,16,47,25,.53f},
        {309,32,28,12,.63f},{338,20,34,18,.74f},{397,-1,45,23,.82f},
        {456,4,46,27,.64f},{509,32,38,14,.64f},{538,58,41,13,.61f},
        {438,49,22,9,.54f},{525,86,22,9,.54f},{478,74,19,10,.4f}
    };
    int i=0;
    for(auto b:crowns) blossoms(a,b.x+dx,b.y,b.rx,b.ry,b.level,938+ ++i);
}
void stringLights(Art& a,float x,float y,float xx,float yy,float sag,int count,int seed) {
    auto height=[=](float t){return std::lerp(y,yy,t)+sag*4*t*(1-t);};
    for(int i=0;i<32;++i) {
        float t=i/32.f, t2=t+1/32.f;
        a.line(std::lerp(x,xx,t),height(t),std::lerp(x,xx,t2),height(t2),bark);
    }
    for(int i=1;i<count;++i) {
        float t=float(i)/count, ax=std::lerp(x,xx,t), ay=height(t);
        a.box(ax,ay,1,3,bark);
        if (i%2==1) lantern(a,ax+.64f*sin(a.time*1.33f+i),ay+5,.78f,i+seed);
        else {
            a.oval(ax,ay+2,1,1,rgb(0xffba54));
            a.dot(ax,ay+2,rgb(0xffffce));
            a.light(ax,ay+2,11,rgb(0xff8b31),.76f);
        }
    }
}

void waterfall(Art& a,float x,float y,float w,float h) {
    if (x+w+22<a.left() || x-20>a.right()) return;
    for(int k=0;k<3;++k) {
        float cx=x+w*.5f,s=w*(.75f+k*.19f);
        a.oval(cx,y+h,s,4+k*1.45f,rgb(0x91e3db,64));
    }
    Random r(1827);
    for(int i=0;i<int(w);i++) {
        float offset=noise(i*.24f,3.5f,3);
        float len=h-r.range(.1f,4);
        Color darkWater=a.tone(0x374a83,0xb25b79,0x5fb1bc);
        Color bright=a.tone(0x6fe4f4,0xffe6b6,0xf5ffda);
        a.box(x+i,y,1.3f,len,mix(darkWater,bright,offset*.65f));
        for(int j=0;j<3;++j) {
            float t=fract(a.time*r.range(.59f,1.1f)+r.next());
            float b=y+len*t*t;
            a.box(x+i,b,1,min(r.range(3,24),y+h-b),fade(bright,offset*.7f));
        }
        a.box(x+i,y,1,r.range(1,5),fade(bright,.75f));
    }
    for(int i=0;i<74;++i) {
        float px=x+r.range(-4,w+5);
        float t=fract(a.time*r.range(.88f,2.1f)+r.next());
        float d=r.range(3,13)*sin(t*pi);
        a.dot(px+5*t,y+h-d,fade(rgb(0xcbffff),1-t));
        a.oval(px,y+h-sin(a.time*3+i)*2,r.range(.7f,3.2f),r.range(1,4),rgb(0x94f7ef,126));
    }
    a.light(x+w*.5f,y+h-2,w*1.9f,rgb(0x6effee),.55f);
}
void forestPath(Art& a) {
    a.layer(.77f);
    Random r(176);
    if (a.right()<486) return;
    auto dark=a.tone(0x232046,0x422546,0x17435a);
    auto leaf=a.tone(0x2c4760,0x734065,0x32655d);
    for(int i=0;i<31;++i) {
        float x=486+i*4.3f;
        pine(a,x,184,r.range(43,116),r.range(6,18),dark,leaf,i*96);
    }
    for(int i=0;i<41;++i) {
        float x=748+i*6.2f;
        pine(a,x,185,r.range(43,145),r.range(7,18),dark,leaf,i*93);
    }
    for (int j=0;j<12;j++) {
        float xx=559+j*13.f;
        float y=104-r.range(0,12)+abs(j-6)*4;
        a.box(xx,y,19,181-y,dark);
        for (int k=0;k<8;++k) {
            float y0=y+k*10.f;
            if (y0>176) break;
            float x0=xx+r.range(-7,2),w=r.range(8,18),h=r.range(8,18);
            auto c=mix(dark,leaf,r.range(.1f,.67f));
            a.quad(x0,y0,x0+w,y0-3,x0+w*.82f,y0+h,x0+1,y0+h+3,c);
            a.tri(x0,y0,x0+w,y0-3,x0+2,y0+h*.26f,leaf);
            for(int m=0;m<4;++m) a.box(x0+r.range(0,w),y0+r.range(1,h),r.range(1,6),1,dark);
        }
        for(int k=0;k<28;++k) {
            float bx=xx+r.range(-7,13),by=y+r.range(-12,4),radius=r.range(2,6);
            a.oval(bx,by,radius,radius*.74f,r.chance(.7f)?leaf:dark);
            a.oval(bx-1,by-radius*.58f,radius*.69f,1,mix(leaf,rgb(0x57a88c),r.range(.1f,.69f)));
            a.box(bx+r.range(-5,5),by-5,2,1,rgb(0x68c997));
        }
        for(int k=0;k<6;k++) {
            float px=xx+r.range(-5,14),len=r.range(3,34);
            for(float dy=1;dy<len;dy+=1.5f) {
                float vx=px+sin(dy*.3f);
                a.box(vx,y+dy,1,2,leaf);
                if(r.chance(.54f)) a.box(vx-1,y+dy,3,1,rgb(0x2a816e));
            }
        }
    }
    waterfall(a,615,97,34,82);
    waterfall(a,653,100,8,78);
    waterfall(a,602,112,7,69);
    for(int i=0;i<37;i++) {
        bool left=i%2;
        float x=left?r.range(545,614):r.range(654,743),y=r.range(173,182);
        float w=r.range(3,14),h=r.range(2,7);
        a.oval(x,y,w,h,dark);
        a.oval(x,y-h*.4f,w*.84f,h*.54f,leaf);
        a.box(x-w*.53f,y-h,w,.7f,rgb(0x62b6a6));
    }
    for(int j=0;j<98;++j) {
        float x=r.range(512,788),y=r.range(165,192);
        a.box(x+sin(a.time*1.3f+j)*3,y,r.range(1,18),1,rgb(0x7fe7e1,77));
    }
}
} // namespace

void blossoms(Art& a,float x,float y,float w,float h,float light,unsigned seed) {
    if(x-w-9>a.right() || x+w+9<a.left()) return;
    // Large shadow masses, overlapping sprays, then loose petals at the edges.
    const Color colors[]={
        a.tone(0x301b43,0x471b42,0x693656),a.tone(0x60204d,0x7c2044,0xa34065),
        a.tone(0x942653,0xb5314e,0xd65976),a.tone(0xc93862,0xe04a53,0xf5858b),
        a.tone(0xf4607b,0xfb7058,0xffac9c),a.tone(0xff9493,0xffac76,0xffd0b3),
        a.tone(0xffc0a4,0xffdc8c,0xffefcd)
    };
    Random r(seed);
    auto hue=[&](float t){return colors[std::clamp(int(t*5+.6f),0,6)];};
    a.oval(x,y,w*.89f,h*.86f,hue(light-.3f));
    int n=ir(w*.91f+h*.6f);
    for (int level=0;level<3;++level) {
        for(int i=0;i<n;++i) {
            float angle=r.next()*pi*2;
            float dist=sqrt(r.next());
            float dx=dist*cos(angle),dy=dist*sin(angle)-level*.096f;
            float size=min(h*.57f,8.f)*r.range(.47f,1.18f)*(1-.21f*level);
            float px=x+dx*w+sin(a.time*1.06f+seed)*.66f;
            float py=y+dy*h;
            float l=light+level*.11f-.24f-dy*.18f-dx*.16f+r.range(-.09f,.12f);
            a.oval(px,py,size*1.28f,size*.75f,hue(l));
            a.oval(px-size*.34f,py-size*.34f,size*.86f,size*.54f,hue(l+.085f));
            for(int j=0;j<8;++j) {
                float xx=px+r.range(-1.37f,1.29f)*size;
                float yy=py+r.range(-.88f,.62f)*size;
                a.box(xx,yy,r.range(.9f,2.7f),r.range(.69f,1.68f),hue(l+r.range(-.2f,.29f)));
            }
        }
    }
    for(int i=0;i<n*2;++i) {
        float angle=r.next()*pi*2,dist=r.range(.72f,1.31f);
        float dx=dist*cos(angle),dy=dist*sin(angle);
        float x1=x+dx*w+sin(a.time*1.15f+i*.2f)*.66f,y1=y+dy*h;
        Color p=hue(light-.19f*dy-.17f*dx+r.range(-.28f,.32f));
        a.box(x1,y1,r.range(.9f,2.6f),1,p);
        if (r.chance(.37f)) a.dot(x1+.8f,y1-1,p);
    }
}
void hillside(Art& a) {
    forestPath(a);
    a.layer(.89f);
    for(int i=0;i<11;++i) {
        float x=284+i*15.f;
        float h=86+29*sin(i*15.34f);
        pine(a,x,196,h,h*.18f,a.tone(0x171938,0x331e36,0x173648),
             a.tone(0x20304a,0x4c2944,0x20534f),i*123);
    }
    a.layer(1);
    for(int j=0;j<12;++j) {
        float x=283+j*20;
        float h=12+9*sin(j*6.99f);
        a.oval(x,197,22,h,rgb(0x121b33));
    }
    if (a.left()<558) cherry(a,460);
    if (a.right()>750) cherry(a,936);
    if (a.right()>520) {
        stringLights(a,468,143,568,148,19,8,41);
        a.box(566,145,5,65,bark);
        a.box(566,145,1,64,barkLight);
        a.box(564,145,9,2,barkLight);
        lantern(a,568,140,1.24f,2);
        stringLights(a,568,148,742,145,24,12,11);
        a.box(741,143,4,65,bark);
        a.box(739,143,8,2,barkLight);
        lantern(a,742,138,1.24f,8);
        stringLights(a,742,145,840,135,16,8,91);
    }
}
void garden(Art& a) {
    a.layer(1);
    if (a.left()<324) {
        a.box(239,152,4,59,rgb(0x1b172c));
        a.box(239,154,1,56,rgb(0x9b4850));
        a.box(237,151,8,3,bark);
        a.box(237,151,8,1,rgb(0xe9956e));
        a.oval(241,148,2,2,rgb(0x5d3446));
        a.dot(240,146,rgb(0xffaf73));
        a.line(233,159,246,159,bark);
        a.line(234,160,234,165,bark);
        lantern(a,234,169,1.02f,5);
        stringLights(a,241,154,301,152,10,6,19);
    }
    if (a.right()>747) {
        // A small wayside shrine on the far side of the falls.
        a.box(784,124,9,83,bark); a.box(835,124,9,83,bark);
        a.box(784,127,6,71,rgb(0xaf3441)); a.box(835,127,6,71,rgb(0xaf3441));
        a.box(784,127,1,70,rgb(0xf37151)); a.box(835,127,1,70,rgb(0xf37151));
        a.box(775,136,78,6,bark); a.box(775,136,78,4,rgb(0xdb4e43));
        for(int i=-50;i<=50;i++) {
            float y=115-i*i*.0034f;
            a.box(814+i,y,1,11,bark); a.box(814+i,y+6,1,5,rgb(0xae3244));
            a.dot(814+i,y,rgb(0xeba660));
        }
        a.box(809,120,10,21,rgb(0xe7a14e)); a.box(810,121,8,19,bark);
        for(int i=0;i<3;i++) a.box(812,124+i*5,4,2,rgb(0xffc962));
        for(int x:{778,850}) {
            a.line(x,127,x,146,bark);
            lantern(a,x,153,1.74f,3);
        }
    }
}
} // namespace lake
