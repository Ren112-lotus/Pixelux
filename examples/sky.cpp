#include "art.hpp"

namespace lake {
namespace {
void gradientSky(Art& a) {
    a.layer(.045f);
    struct Stop { float y; Color c; };
    Stop stops[] = {
        {0,a.tone(0x0b1746,0x35326a,0x187cac)},
        {36,a.tone(0x253382,0x864897,0x41b9d5)},
        {78,a.tone(0x6c57ae,0xee707f,0x9ae0da)},
        {108,a.tone(0xbf74b3,0xffac73,0xffe7ba)},
        {138,a.tone(0xfaaba1,0xffdc8d,0xffce92)},
        {169,a.tone(0xffdcaf,0xffedb8,0xffeeb8)}
    };
    int index=0;
    float night=1-.86f*a.summer-a.dawn;
    float ox=a.X(139), oy=a.Y(61);
    auto pixels=a.c.data();
    int w=a.c.width(),h=a.c.height();
    for (int row=0;row<min(h,a.Y(169)+1);++row) {
        float y=row/a.scale;
        while (index<4 && y>=stops[index+1].y) ++index;
        auto top=stops[index],end=stops[index+1];
        float t=(y-top.y)/(end.y-top.y);
        Color c=mix(top.c,end.c,t);
        for (int i=0;i<w;++i) {
            float x=(i-a.offset)/a.scale;
            float dx=(i-ox)/a.scale, dy=(row-oy)/a.scale;
            float d2=dx*dx+dy*dy;
            Color p=c;
            if (night>.001f && y<130) {
                // Faint star clouds run obliquely across the view.
                float band=y+x*.385f-98.f-7.f*sin(x*.037f);
                float weight=clamp(1-abs(band)/42.f);
                if (weight>0) {
                    float dust=noise(x*.037f,y*.058f,9)*.64f+noise(x*.11f,y*.13f,8)*.36f;
                    float k=weight*weight*(.2f+dust*1.2f);
                    p=mix(p,rgb(0x7887ff),k*night*.38f);
                    if (dust>.59f) p=mix(p,rgb(0xffb6fc),weight*(dust-.59f)*night*.36f);
                }
            }
            if (d2<28000) {
                float glow=1/(1.f+d2*.00042f);
                float strength=glow*glow+.35f*glow-.038f;
                p=mix(p,a.tone(0xffbdac,0xffd672,0xffefbd),strength*.78f);
            }
            pixels[row*w+i]=p;
        }
    }
}
void aurora(Art& a) {
    float night=1-.86f*a.summer-a.dawn;
    if (night<=0) return;
    auto pixels=a.c.data();
    for (int i=max(0,a.X(120));i<min(a.X(430),a.c.width());++i) {
        float x=(i-a.offset)/a.scale;
        float veil=24+13*sin(x*.029f+1+a.time*.045f)+7*sin(x*.053f-a.time*.08f);
        float curtain=smooth((x-120)/115)*clamp((430-x)*.008f);
        float k=curtain*(.1f+.36f*noise(x*.08f,a.time*.17f)+.08f*noise(x*.9f,.4f))*night;
        for(int j=0;j<a.Y(veil);++j) {
            float d=veil-j/a.scale;
            auto& pixel=pixels[j*a.c.width()+i];
            pixel=mix(pixel,rgb(0x45efd9),clamp(1-d*.02f)*clamp(d*.46f)*k);
        }
    }
}
void stars(Art& a) {
    float strength=1-a.dawn-.82f*a.summer;
    if (strength<.02f) return;
    Random stars(1209);
    for (int i=0;i<1150;++i) {
        float x=stars.range(-100,680),y=stars.range(-1,124);
        if (i>690) y=99-x*.385f+stars.range(-27,27)+stars.range(-9,9);
        float twinkle=.68f+.32f*sin(a.time*stars.range(1.1f,3.f)+i);
        float bright=stars.range(.19f,1.f)*twinkle*clamp((122-y)/48)*strength;
        Color col=stars.chance(.54f)?rgb(0xffefca):rgb(0xbce7ff);
        if (i%41==0 && y<85) {
            a.sparkle(x,y,1+twinkle,fade(col,bright));
            a.light(x,y,5,col,.32f*twinkle*strength);
        } else a.c.pixel(a.X(x),a.Y(y),fade(col,bright));
    }
    for (int i=0;i<3;++i) {
        float age=std::fmod(a.time+.54f+3.9f*i,12.3f);
        if (age>1.35f) continue;
        float x=306-106*age+95*i,y=8+51*age;
        float life=clamp(age*3)*clamp((1.35f-age)*2)*strength;
        for (int j=0;j<34;++j) {
            float k=1-j/34.f;
            a.dot(x+j,y-j*.48f,fade(rgb(0xb6ebff),k*k*life));
        }
        a.sparkle(x,y,1,fade(rgb(0xffffff),life));
        a.light(x,y,12,rgb(0x96eaff),life*.75f);
    }
}
void moon(Art& a) {
    constexpr float x=139,y=61;
    float r=27-a.dawn*6-a.summer*3;
    int radius=max(1,a.Y(r));
    auto bright=a.tone(0xfff6da,0xffffcd,0xffffe1);
    auto shade=a.tone(0xffcf9c,0xffde8a,0xffedaf);
    for(int j=-radius;j<=radius;j++) {
        int span=int(sqrt(max(0.f,(radius+.29f)*(radius+.29f)-j*j)));
        for(int i=-span;i<=span;i++) {
            float u=float(i)/radius, v=float(j)/radius;
            float crater=noise(u*4,v*4,42)*.52f+noise(u*10,v*11,41)*.32f+noise(u*23,v*23,9)*.16f;
            float lighting=clamp(.19f+v*.34f+u*.065f);
            if (crater>.56f) lighting+=.12f;
            if (crater>.63f) lighting+=.13f;
            if (crater>.73f) lighting+=.09f;
            if (u*u+v*v>.918f) lighting*=.23f;
            a.c.pixel(a.X(x)+i,a.Y(y)+j,mix(bright,shade,lighting*(1-a.dawn*.86f)));
        }
    }
    a.light(x,y,71,rgb(0xffc989),.12f);
}
// Clouds are drawn in horizontal strips. The lit edges are stepped at the pixel grid.
void cloud(Art& a,float x,float y,float w,float h,int id,float opacity) {
    Color base=a.tone(0x625292,0xb04b79,0xf0cbba);
    Color middle=a.tone(0xb074ad,0xff936b,0xffedce);
    Color rim=a.tone(0xffbab3,0xffde8e,0xfffbe4);
    if (y>95) {base=mix(base,middle,.48f); middle=mix(middle,rim,.43f);}
    if (y<67) {base=mix(base,rgb(0x272b71),.46f*(1-a.dawn));}
    int start=max(0,a.X(x-w));
    int finish=min(a.c.width(),a.X(x+w));
    for (int i=start;i<finish;++i) {
        float u=((i-a.offset)/a.scale-x)/w;
        float dx=u*w;
        float hump=sqrt(max(0.f,1-abs(u)))*(.77f+.26f*cos(u*8+id));
        float n=noise(dx*.048f,0,id)*.52f+noise(dx*.13f,0,id+33)*.35f+noise(dx*.45f,0,id+19)*.13f;
        float edge=(n-.48f)*1.3f;
        float thickness=h*(hump+edge*sqrt(hump));
        int bottom=a.Y(y+2*(noise(dx*.04f,0,id+1)-.4f)-.05f*thickness);
        int top=a.Y(y-thickness);
        int lip=max(1,int((1+n*2)*a.scale));
        if (top>=bottom) continue;
        int shade=ir(thickness*a.scale*(.25f+.36f*n));
        a.c.rect(i,top,1,bottom-top,fade(base,opacity));
        a.c.rect(i,top,1,shade,fade(middle,opacity*.84f));
        if (u<.52f || n>.5f) a.c.rect(i,top,1,min(lip,bottom-top),fade(rim,opacity*.93f));
        if (n>.32f) a.c.rect(i,bottom,1,1,fade(middle,opacity*.5f));
    }
    Random rnd(id);
    for (int s=0;s<28;++s) {
        float dx=rnd.range(-w*1.05f,w),dy=rnd.range(-2,4);
        a.box(x+dx,y+dy,rnd.range(2,w*.3f),.7f,fade(rnd.chance(.4f)?rim:middle,opacity*rnd.range(.15f,.68f)));
    }
}
void clouds(Art& a) {
    a.layer(.09f);
    struct Puff { float x,y,w,h,opacity; };
    constexpr Puff puffs[] = {
        {34,66,86,17,.78f},{-18,54,65,13,.56f},{91,79,64,4,.74f},
        {217,88,75,8,.48f},{185,99,112,6,.86f},{286,83,77,13,.75f},
        {391,62,103,18,.70f},{408,108,124,23,.89f},{76,110,119,8,.8f},
        {160,117,116,6,.86f},{461,86,76,11,.80f},{505,95,136,7,.82f}
    };
    int i=0;
    for (auto p:puffs) {
        ++i;
        float drift=5*sin(a.time*.046f+float(i)*4.f);
        cloud(a,p.x+drift,p.y,p.w,p.h,i*31,p.opacity);
    }
    Random rnd(518);
    for (int i=0;i<65;++i) {
        float x=rnd.range(-70,580),y=rnd.range(63,130);
        a.box(x+7*sin(a.time*.035f+i),y,rnd.range(4,31),.7f,
              fade(a.tone(0xffc9b5,0xffda88,0xfff9d3),rnd.range(.09f,.44f)));
    }
}
void birds(Art& a) {
    a.layer(.25f);
    for (int i=0;i<8;i++) {
        float x=std::fmod(194+a.time*5.4f,715.f)-i*6.f+sin(i*9.f)*6;
        float y=98+sin(i*7.f)*6+i*.69f+sin(a.time*.72f+i*.2f)*2;
        float flap=sin(a.time*4+i)*1.4f;
        auto ink=rgb(0x3d2952,220);
        a.line(x-2,y-flap,x,y+1,ink);
        a.line(x,y+1,x+2,y-flap*.61f,ink);
    }
}
} // namespace
void sky(Art& a,Scenery& cache) {
    cache.sky.draw(a,.045f,0,169,gradientSky);
    aurora(a);
    stars(a);
    moon(a);
    clouds(a);
    birds(a);
}
} // namespace lake
