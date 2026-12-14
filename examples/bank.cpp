#include "art.hpp"

namespace lake {
namespace {
constexpr Color black=rgb(0x0b1025), deep=rgb(0x141933), teal=rgb(0x183047);
constexpr Color timber=rgb(0x392139), rail=rgb(0x7c3e46), oak=rgb(0xb86750);
void grass(Art& a,float x,float y,float size,int seed,bool rim) {
    Random r(seed);
    const Color low=a.tone(0x10192d,0x20162a,0x113342);
    const Color mid=a.tone(0x1a4251,0x482b46,0x246555);
    const Color high=a.tone(0x347469,0x9f534c,0x7eaa51);
    float wind=sin(x*.063f-a.time*1.7f)*1.1f+.33f*sin(x*.2f-a.time*3);
    for(int i=0;i<13;++i) {
        float dx=r.range(-1,1),h=r.range(.14f,1)*size*(1-.25f*abs(dx));
        float x0=x+dx*size*.42f,x1=x0+dx*h*.63f+wind*h*.12f;
        Color c=r.chance(.55f)?mid:low;
        a.tri(x0-1.3f,y,x1,y-h,x0+1.6f,y,c);
        a.line(x0,y,x1,y-h,c);
        if (rim && r.chance(.68f)) a.line(x1,y-h,std::lerp(x1,x0,.43f),y-.57f*h,high);
    }
}
void flower(Art& a,float x,float y,float h,int seed,bool big) {
    Random r(seed);
    float bend=r.range(-2,2)+sin(x*.16f+a.time*1.5f)*h*.16f;
    Color c=r.chance(.57f)?rgb(0xff6d97):rgb(0x49dacf);
    if (r.chance(.19f)) c=rgb(0xffbf6a);
    a.line(x,y,x+bend,y-h,rgb(0x398075));
    a.line(x+bend*.5f,y-h*.5f,x+bend+2,y-h*.7f,rgb(0x609a73));
    x+=bend; y-=h;
    if (big) {
        a.box(x-2,y,5,1,c);
        a.box(x-1,y-1,3,3,c);
        a.dot(x,y-2,c);
        a.dot(x,y+1,mix(c,rgb(0x421952),.49f));
    } else a.box(x-1,y,2,1.7f,c);
    a.dot(x,y-1,rgb(0xffeda8));
    if (big && r.chance(.28f)) a.light(x,y,9,c,.35f);
}
void rocks(Art& a,float x,float y,float w,float h,int seed) {
    Random r(seed);
    for(int i=0;i<12;++i) {
        float px=x+r.range(-w,w),py=y+r.range(-h*.36f,h*.45f);
        float bw=r.range(.21f,.86f)*w,bh=r.range(.45f,1)*h;
        auto col=r.chance(.53f)?deep:rgb(0x1f2540);
        a.quad(px-bw*.64f,py,px+bw*.6f,py-bh*.15f,px+bw,py+bh,px-bw,py+bh,black);
        a.quad(px-bw*.52f,py,px+bw*.38f,py-bh*.16f,px+bw*.51f,py+bh*.43f,px-bw*.82f,py+bh*.43f,col);
        a.tri(px-bw*.54f,py,px+bw*.4f,py-bh*.18f,px-bw*.75f,py+bh*.17f,teal);
        if(r.chance(.55f)) a.box(px-bw*.45f,py,bw*.72f,1,rgb(0x416173));
    }
}
void bridge(Art& a) {
    for(int i=0;i<3;++i) {
        int x=183+33*i;
        a.beam(x,211,x+33,235,5,black);
        a.beam(x,210,x+33,234,2,timber);
        a.beam(x,232,x+33,211,5,black);
        a.beam(x,231,x+33,210,2,timber);
    }
    a.box(179,210,116,9,black);
    a.box(180,212,113,3,timber);
    a.box(180,212,113,1,rail);
    Random r(622);
    for(int i=0;i<13;++i) {
        float x=177+i*9.6f;
        a.box(x,207,10,6,black);
        a.box(x,207,9,4,r.chance(.55f)?timber:rail);
        a.box(x,207,9,2,mix(rail,oak,r.range(.38f,1)));
        a.box(x,207,r.range(3,8),1,rgb(0xf2a372));
        a.dot(x+2,208,timber);
    }
    for(int x:{183,216,250,282}) {
        int len=x==216?39:34;
        a.box(x-3,202,8,len,black);
        a.box(x-2,202,5,len-1,timber);
        a.box(x-2,202,1,len-2,rail);
        a.box(x+1,205,1,len-5,black);
        a.box(x-4,202,10,3,rail);
        a.box(x-4,202,10,1,oak);
        for(int j=0;j<3;++j) a.box(x-4,207+j*2,10,1,j==0?oak:rail);
        a.box(x-5,200+len,12,2,teal);
        for(int i=0;i<8;i++) {
            float width=(14-i)*(.68f+.2f*sin(a.time*1.9f+i));
            a.box(x-width*.5f+2*sin(i*4.f+a.time),202+len+i*2.2f,width,1,
                  fade(i%3?deep:rgb(0x91a8cd),.51f-i*.055f));
        }
    }
    for(int x:{182,277}) {
        a.box(x-2,192,6,16,black);
        a.box(x-1,194,3,13,timber);
        a.box(x-2,193,5,1,oak);
        for(int y:{196,198,200}) a.box(x-3,y,8,1,rail);
        for(int i=min(x,240);i<=max(x,240);++i) {
            float t=float(i-x)/(240-x);
            float y=198+20*t*(1-t);
            a.box(i,y,1,2,black); a.dot(i,y,rail);
        }
    }
    a.light(239,208,24,rgb(0xfe9748),.21f);
}
void cliff(Art& a) {
    a.box(285,208,900,65,black);
    for (int i=0;i<64;++i) {
        Random r(955+i);
        float x=293+i*13.6f;
        float width=r.range(7,21), h=r.range(16,46);
        if (x+width<a.left()-16 || x-width>a.right()+16) continue;
        float y=209+r.range(1,7);
        a.quad(x-width,y+2,x+width,y,x+width*.6f,y+h,x-width*.35f,y+h+7,black);
        auto col=r.chance(.48f)?deep:rgb(0x191932);
        a.quad(x-width,y+1,x+width*.25f,y,x+width*.17f,y+h,x-width*.6f,y+h*.86f,col);
        a.tri(x-width,y+1,x-width*.52f,y+h,x-width*.26f,y+1,teal);
        for(int j=0;j<5;j++) {
            float u=r.range(-width*.4f,width*.28f);
            a.box(x+u,y+r.range(1,h*.8f),r.range(1,4),r.range(2,9),black);
        }
    }
    rocks(a,282,224,16,14,88);
    for (int i=0;i<105;++i) {
        Random r(i+823);
        float x=277+i*8.f,y=210+r.range(-1,2);
        if(x+18<a.left() || x-18>a.right()) continue;
        a.oval(x,y,9,r.range(4,8),deep);
        a.oval(x,y-2,10,r.range(4,7),a.tone(0x255052,0x683346,0x3e774b));
        a.box(x-7,y-4,14,3,a.tone(0x448464,0xb86150,0x79a44a));
        for(int j=0;j<13;++j) {
            float xx=x+r.range(-6,6),yy=y+r.range(-3,4);
            a.box(xx,yy,r.range(1,4),r.range(1,2),r.chance(.49f)?teal:rgb(0x436d54));
        }
        if (i%3==0) {
            float len=r.range(9,39);
            for(float t=0;t<len;++t) {
                float xx=x+sin(t*.33f)*2;
                a.dot(xx,212+t,teal);
                if (r.chance(.75f)) a.box(xx+r.range(-2,2),212+t,2,1.66f,r.chance(.66f)?rgb(0x265453):teal);
            }
        }
    }
    for (int j=0;j<310;++j) {
        Random r(j+3198);
        float x=r.range(279,1030);
        if (x+12<a.left() || x-12>a.right()) continue;
        bool door=x>330 && x<375;
        float h=door?3:r.range(5,14);
        grass(a,x,208,h,j+61,true);
        if (!door && j%3!=0) flower(a,x,208,h+r.range(-3,6),j+701,j%3==1);
    }
    Random r(471);
    for(int i=0;i<11;i++) {
        float x=280+r.range(0,32);
        flower(a,x,209,r.range(4,16),i+63,i%2);
    }
    for(int i=0;i<44;i++) {
        float x=331+r.range(0,45),y=206+r.range(-1,6);
        a.box(x,y,r.range(1,4),1,r.chance(.62f)?rail:oak);
    }
}
} // namespace
void pier(Art& a) {
    a.layer(1);
    if(a.left()<308) bridge(a);
    cliff(a);
}

namespace {
void bank(Art& a) {
    a.layer(1.08f);
    if (a.left()>141) return;
    for (int i=0;i<7;++i) {
        float x=-93+21*i;
        float h=125+43*sin(3.4f*i)-i*6;
        pine(a,x,221,h,h*.195f,deep,a.tone(0x1d324b,0x361836,0x23444b),i*14+32);
    }
    pine(a,10,213,176,34,black,teal,19);
    pine(a,43,223,81,16,black,teal,1340);
    pine(a,57,219,61,14,deep,teal,19);
    a.box(-310,204,340,68,black);
    a.tri(7,187,111,270,0,270,black);
    rocks(a,30,207,29,22,76);
    rocks(a,67,234,23,12,232);
    rocks(a,89,252,14,6,92);
    for(int i=0;i<49;++i) {
        Random r(i+6356);
        float x=r.range(-26,103),y=211+max(0.f,x-31)*.72f+r.range(-4,7);
        grass(a,x,y,r.range(5,17),218+i,true);
        if(i%3) flower(a,x,y,r.range(6,20),i*2,i%3==1);
    }
    a.layer(1.29f);
    // Overhanging foliage frames the moon on the left.
    a.beam(-8,92,23,50,9,black);
    a.beam(18,56,66,25,5,black);
    a.beam(21,56,53,49,3,black);
    a.beam(-6,64,31,9,12,black);
    for(int i=0;i<7;++i) {
        float x=i*12,y=12-i*3;
        Random r(i+633);
        for(int j=0;j<90;++j) {
            float px=x+r.range(-17,17),py=y+r.range(-13,11);
            Color c=r.chance(.74f)?black:deep;
            a.oval(px,py,r.range(1,6),r.range(1,4),c);
            if(r.chance(.48f)) a.box(px+2,py+3,3,1,teal);
        }
    }
    Random r(733);
    for(int i=0;i<310;++i) {
        float x=r.range(-18,72), y=63-.55f*x+r.range(-6,8);
        if (i%3==0) {x-=6; y=54-x*.2f+r.range(-6,6);}
        auto c=r.chance(.59f)?black:deep;
        a.oval(x,y,r.range(.5f,5),r.range(.5f,2.5f),c);
        if (r.chance(.34f)) a.box(x+3,y+2,2,1,teal);
    }
    for(int i=0;i<16;++i) {
        float x=r.range(-8,63),y=58-.25f*x,len=r.range(4,32);
        for(float j=0;j<len;j+=.8f) {
            float t=j/len,px=x+sin(t*3+a.time*.9f)*t*3;
            a.dot(px,y+j,black);
            if (r.chance(.64f)) a.box(px+r.range(-2,2),y+j,2,3,r.chance(.63f)?black:teal);
        }
    }
    a.line(61,28,61,58,black);
    lantern(a,61,63,1.1f,8);
}
} // namespace
void foreground(Art& a) {
    bank(a);
    a.layer(1.19f);
    for(int i=-25;i<205;++i) {
        float x=i*6;
        if (x<a.left()-30 || x>a.right()+30) continue;
        float y=271-24*clamp((95-x)/75)-15*clamp((x-226)/111)
              -14*clamp((x-325)/110)+7*sin(x*.035f)+5*sin(x*.083f);
        if (x>=112 && x<213) y+=15;
        Random r(i+244);
        a.oval(x,y+7,12,r.range(10,15),black);
        for(int j=0;j<12;++j) {
            float cx=x+r.range(-6,6),cy=y+r.range(0,18);
            a.oval(cx,cy,r.range(1,5),r.range(1,3),r.chance(.5f)?deep:teal);
        }
        grass(a,x,y,r.range(5,18),i+466,true);
        if (r.chance(.82f)) flower(a,x,y,r.range(9,22),i+328,i%2);
        for(int j=0;j<3;++j) {
            float cx=x+r.range(-5,5),cy=y+r.range(6,16);
            grass(a,cx,cy,r.range(5,16),i*3+j,false);
            if(r.chance(.28f)) flower(a,cx,cy,r.range(7,15),i*4+j,true);
        }
    }
}
} // namespace lake
