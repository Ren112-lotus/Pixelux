#include "art.hpp"

namespace lake {
void pine(Art& a,float x,float base,float h,float width,Color deep,Color mid,unsigned seed) {
    if (x+width<a.left() || x-width>a.right()) return;
    Random r(seed);
    float top=base-h;
    a.box(x-max(.3f,h*.014f),top,max(.7f,h*.032f),h,deep);
    if(h<15) {
        a.tri(x,top,x-width,base,x+width,base,deep);
        a.tri(x,top,x-width*.74f,top+h*.59f,x+width*.67f,top+h*.64f,mid);
        return;
    }
    a.tri(x,top,x-width*.62f,base-h*.11f,x+width*.62f,base-h*.09f,deep);
    auto shadow=mix(deep,mid,.32f);
    int rows=std::clamp(ir(h/5),5,18);
    for(int i=0;i<rows;++i) {
        float t=(i+.68f)/rows, trunkY=top+t*h*.79f;
        for(int side:{-1,1}) {
            float len=width*(.1f+t*.95f)*r.range(.65f,1.18f);
            float dy=len*r.range(.24f,.77f)+h*.019f;
            float y=trunkY+r.range(-.03f,.03f)*h;
            float end=x+len*side;
            Color hue=side<0 && r.chance(.65f)?shadow:deep;
            a.tri(x,y-h*.057f,end,y+dy,x,y+dy*.8f,hue);
            int twigs=std::clamp(ir(len*.62f),2,13);
            for(int k=0;k<twigs;++k) {
                float u=r.range(.19f,1);
                float xx=std::lerp(x,end,u),yy=y+dy*u+r.range(-1,1);
                float d=r.range(.095f,.4f)*len+1;
                Color col=r.chance(side<0?.24f:.07f)?mid:hue;
                a.tri(xx-side*d*.6f,yy-d*.54f,xx+side*d*.58f,yy+d,
                      xx-side*d*.52f,yy+d*.36f,col);
                a.line(xx,yy,xx+side*d*.68f,yy+d,col);
            }
        }
    }
}

namespace {
float ridge(float x,int mountain) {
    float mid=mountain==0 ? 139.f:151.f;
    float height=mountain==0? 1.f:.76f;
    float edge=mountain==0? .65f:1.f;
    auto peak=[&](float at,float slope) {
        return abs(x-at)*slope;
    };
    float y=mid+6*sin(x*.03f);
    if (mountain==0) {
        y=min({y,80+peak(48,.77f),95+peak(82,.96f),125+peak(160,.46f),
               102+peak(214,.74f),85+peak(267,.74f),95+peak(306,.62f),
               83+peak(440,.59f),98+peak(551,.97f),84+peak(677,.87f)});
    } else {
        y=min({y,112+peak(18,.42f),129+peak(91,.66f),119+peak(195,.74f),
               100+peak(305,.49f),95+peak(501,.82f),113+peak(647,.79f)});
    }
    float broken=(noise(x*.07f,4,mountain)-.5f)*10+(noise(x*.16f,8,4+mountain)-.5f)*5
                +(noise(x*.66f,1,12+mountain)-.5f)*3;
    return y+broken*height*edge;
}
void mountainRange(Art& a,int layer) {
    a.layer(layer==0?.16f:.225f);
    Color shadow=layer==0?a.tone(0x625298,0x9b517a,0x7c91ab):a.tone(0x443c83,0x733e69,0x507b96);
    Color rock=layer==0?a.tone(0x9874b0,0xd97c78,0xb2bab3):a.tone(0x735598,0x9d5c78,0x819b9e);
    Color snow=a.tone(0xf1b5ca,0xffce95,0xfff4d4);
    Color mist=layer==0?a.tone(0xf8abc2,0xffbd85,0xffdebd):a.tone(0xce8dbc,0xeb947c,0xffcfb2);
    for (int i=0;i<a.c.width();++i) {
        float x=(i-a.offset)/a.scale;
        float top=ridge(x,layer);
        int start=max(0,a.Y(top));
        float slope=(ridge(x+4,layer)-ridge(x-4,layer))*.125f;
        float side=x<139 ? -1.f:1.f;
        float steep=slope*side;
        float snowy=clamp((129-top)*.031f);
        for(int j=start;j<a.Y(horizon);++j) {
            float y=j/a.scale,d=y-top;
            float face=x+side*d*.56f;
            float n=noise(face*.095f,y*.036f,layer+92)*.55f
                +noise(face*.21f,y*.07f,layer+72)*.28f+noise(face*.52f,y*.21f,layer+21)*.17f;
            float k=clamp(.35f-steep*.43f+(n-.5f)*1.74f);
            float facet=std::floor(k*4)*.25f;
            Color c=mix(shadow,rock,facet);
            if (layer==0 && d<28 && snowy>0) {
                float cap=snowy*(.25f+.88f*k)*19;
                float drift=clamp((cap-d+(n-.55f)*29)*.28f);
                if (drift>0) c=mix(c,snow,(.18f+.63f*facet)*drift);
            }
            float fog=clamp((y-104.f-layer*14)/(53.f-layer*7));
            c=mix(c,mist,fog*fog*.94f);
            a.c.pixel(i,j,c);
        }
    }
}
void woods(Art& a,int layer) {
    a.layer(.29f+.075f*layer);
    Random r(700+layer);
    Color deep[3]={a.tone(0x7b5e9b,0xa85974,0x749596),a.tone(0x4d4481,0x75416c,0x4d8086),
                   a.tone(0x292b5e,0x48305b,0x28636f)};
    Color soft[3]={a.tone(0xe7a2be,0xf2a880,0xf6dbb4),a.tone(0xb580ae,0xc27675,0xafb99d),
                   a.tone(0x785996,0x875271,0x66998a)};
    auto slope=[&](float x){
        float valley=std::min(1.f,abs(x-145)/126);
        float n=noise(x*.021f,2,layer+114)*.69f+noise(x*.06f,4,layer+13)*.31f;
        return 153+layer*7-(14+7*layer)*valley-(n-.5f)*17.f;
    };
    for (int i=0;i<a.c.width();i++) {
        float x=(i-a.offset)/a.scale;
        int y=a.Y(slope(x));
        for(int j=y;j<a.Y(horizon);j++) {
            float t=clamp((j/a.scale-141)/28);
            a.c.pixel(i,j,mix(deep[layer],soft[layer],t*t*.8f));
        }
    }
    for (float x=-150;x<780;x+=r.range(.72f,2.1f)) {
        float y=slope(x)+1;
        float h=r.range(2,5+layer*2)*(1+.38f*cos(x*.086f));
        auto c=mix(deep[layer],soft[layer],clamp((y-141)/28)*.55f);
        if (y<horizon) pine(a,x,y,h,.14f*h,c,c,r.integer(1,98507));
    }
}
void viaduct(Art& a) {
    a.layer(.38f);
    Color far=a.tone(0x57417b,0x7f425f,0x5a6972);
    Color edge=a.tone(0xa873a1,0xc46e6b,0xe9ba84);
    float y=147;
    for(int x=86;x<=207;x+=16) {
        a.box(x,y,3,21,far);
        for(int i=0;i<14;++i) {
            float d=(i-6.5f)/6.5f;
            a.box(x+3+i,y+1,1,8.f-7.f*sqrt(max(0.f,1-d*d)),far);
        }
        a.box(x+1,y-2,1,3,far);
        a.dot(x+1,y-3,rgb(0xffcf8d));
    }
    a.box(86,y,130,2,far);
    a.box(86,y-1,130,1,edge);
}
void citadel(Art& a) {
    a.layer(.405f);
    auto wall=a.tone(0x393369,0x602e56,0x47627b);
    auto side=a.tone(0x835893,0xb7646b,0x879193);
    auto roof=a.tone(0x292958,0x38214b,0x34445b);
    auto gold=a.tone(0xffda91,0xffbe63,0xffe8b4);
    Random rng(995);
    auto tower=[&](float x,float y,float w,float h) {
        a.box(x-w*.5f,y,w,h,wall);
        a.box(x+w*.14f,y,w*.36f,h,side);
        a.box(x-w*.56f,y+1,w*1.12f,2,roof);
        a.tri(x-w*.79f,y+1,x,y-w*1.7f,x+w*.79f,y+1,roof);
        a.line(x,y-w*1.7f,x+w*.69f,y,side);
        a.line(x,y-w*2.f,x,y,roof);
        if(w>6) {
            a.dot(x,y-w*2-1,gold);
            a.tri(x,y-w*2,x+5,y-w*2+2,x,y-w*2+3,rgb(0xc55e73));
        }
        for(float yy=y+4;yy<y+h-2;yy+=4)
            for(float xx=x-w*.38f;xx<x+w*.44f;xx+=3)
                if(rng.chance(.61f)) a.box(xx,yy,1,1.65f,fade(gold,rng.range(.4f,1)));
    };
    tower(53,133,6,20);
    tower(61,124,7,27);
    tower(77,122,8,29);
    tower(68,114,9,37);
    tower(86,136,5,18);
    for(int i=0;i<18;i++) {
        float x=rng.range(26,98);
        float y=136+abs(x-68)*.34f+rng.range(-3,4);
        tower(x,y,rng.range(3,6),157-y);
    }
    a.light(68,128,21,gold,.13f);
    for(int j=0;j<2;++j) {
        for(float x=-12;x<125;x+=1) {
            float y=151+max(0.f,x-78)*.33f+(noise(x*.14f,0,882+j)-.52f)*6+7*j;
            Color c=j?roof:wall;
            a.box(x,y,1.4f,horizon-y,c);
            if (rng.chance(.43f)) pine(a,x,y+1,rng.range(3,13),2,c,c,rng.integer(1,939));
            if (rng.chance(.21f)) a.dot(x,y+1,fade(gold,rng.range(.55f,.9f)));
        }
    }
}
void shore(Art& a) {
    a.layer(.55f);
    Random r(412);
    auto deep=a.tone(0x1e2149,0x382341,0x1b4854);
    auto mid=a.tone(0x2d3562,0x542a50,0x25616b);
    for (float x=-210;x<900;x+=r.range(1.32f,3.65f)) {
        float w=clamp((abs(x-139)-76)/108);
        if (w<.03f) continue;
        float h=(w*.77f+.23f)*r.range(7,33)*(noise(x*.03f,1,33)+.73f);
        float y=170-w*5;
        a.box(x-1,y,4,172-y,deep);
        pine(a,x,y+1,h,h*.19f,deep,mix(deep,mid,.64f),r.integer(0,8893));
        if (r.chance(.31f)) a.dot(x,y-1,rgb(0xffc576));
    }
    a.box(-220,horizon-1,1140,1,fade(a.tone(0xffb5bc,0xffc97a,0xffefa4),.48f));
}
} // namespace
void distance(Art& a,Scenery& cache,bool reflect) {
    for(int i=0;i<2;++i)
        cache.ridges[i].draw(a,i==0?.16f:.225f,69,169,[i](Art& b){ mountainRange(b,i); });
    auto forest=[&](int i){
        cache.forest[i].draw(a,.29f+.075f*i,103,169,[i](Art& b){ woods(b,i); });
    };
    forest(0);
    forest(1);
    viaduct(a);
    forest(2);
    citadel(a);
    shore(a);
    a.layer(.045f);
    if (reflect && a.Y(horizon)>0 && a.Y(horizon)<a.c.height())
        a.f.reflect(a.customWater?*a.customWater:Water{a.Y(horizon),a.tone(0x173565,0x64305d,0x166b83),.39f,.96f,float(a.X(139)),
                     a.tone(0xffca91,0xffb251,0xfff0a8)});
}
} // namespace lake
