#include "art.hpp"
#include "lake.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace lake {
namespace {
struct Wish { float x,y,age,phase; };
struct Traveler {
    float x=211, y=ground, vx=0, vy=0, stride=0;
    int facing=-1;
    void update(const Input& in,float dt) {
        int axis=int(in.down(Key::D)||in.down(Key::Right))-int(in.down(Key::A)||in.down(Key::Left));
        float desired=axis*(in.down(Key::Shift)?103.f:59.f);
        vx+=std::clamp(desired-vx,-640*dt,640*dt);
        if (axis) facing=axis;
        x=std::clamp(x+vx*dt,183.f,870.f);
        stride+=abs(vx)*dt*.21f;
        if (y>=ground && (in.pressed(Key::Space)||in.pressed(Key::Up)||in.pressed(Key::W))) vy=-134;
        vy+=339*dt; y+=vy*dt;
        if (y>=ground) { y=ground; vy=0; }
    }
    void draw(Art& a) const {
        a.layer(1);
        bool air=y<ground,walking=abs(vx)>1 && !air;
        float step=walking?sin(stride):air?.88f:0;
        float bob=walking?abs(cos(stride))*1.56f:.46f*sin(a.time*3);
        float px=float(ir(x)),py=float(ir(y-bob));
        auto ink=rgb(0x130f26),red=rgb(0xd53048),gold=rgb(0xffb54e);
        a.oval(px,ground,9,1,rgb(0x130e22,140));
        // Boots and feet.
        for(int i:{-1,1}) {
            float xx=px+i*(2+step*2.4f),yy=y-(i*step>0?abs(step)*2.f:0);
            a.beam(px+i*2,py-7,xx,yy-2,3,ink);
            a.box(xx-2,yy-3,4,3,ink); a.box(xx-1,yy-3,2,1,rgb(0xad5d45));
        }
        // Two loose scarf tails streamed by the breeze.
        for(int j=0;j<2;j++) {
            for(int i=0;i<15-j*4;i++) {
                float wave=sin(i*.31f-a.time*4+j*2)*2+sin(i*.63f-a.time*6)*.7f;
                float xx=px-facing*(4+i);
                float yy=py-14+j*2+wave+i*.17f;
                a.box(xx,yy,1.15f,3,rgb(0x6e1836));
                a.box(xx,yy,1.15f,1.7f,j?rgb(0xe6443c):red);
                if(i%4==0) a.dot(xx,yy,gold);
            }
        }
        // A small hand-authored sprite. West is the unmirrored pose.
        constexpr std::string_view rows[]={
            ".....kkkkk.....",
            "....khhhrrk....",
            "...khhrrrddk...",
            "..khrrrrrrddk..",
            "..khrrrdddrrdk.",
            ".khrrddddddrdk.",
            ".krrkkkkkkdddk.",
            ".krkbbbbbkkddk.",
            ".kkbwbbwbkkddk.",
            ".kkbybbybkkddk.",
            "..kbbbbbbkkdk..",
            "..khhrhrrrrkk..",
            "...krrrdddkk...",
            "...kgghggrbk...",
            "...kgtgtgbbk...",
            "..ktttgttbkbk..",
            "..ktltgtbbkbk..",
            "..kltgggbbkk...",
            ".kltgtgtbbbk...",
            ".kgghggggggk...",
            ".kkkkkkkkkkk..."};
        auto color=[&](char ch)->Color {
            switch(ch) {
            case 'k':return ink;
            case 'h':return rgb(0xff8952);
            case 'r':return red;
            case 'd':return rgb(0x8d1e42);
            case 'b':return rgb(0x20203a);
            case 'w':return rgb(0xfff4a3);
            case 'y':return gold;
            case 'g':return rgb(0xe89a4e);
            case 'l':return rgb(0x65e1bf);
            case 't':return rgb(0x277780);
            default:return 0;
            }
        };
        for(int j=0;j<21;j++) for(int i=0;i<15;i++) {
            Color c=color(rows[j][i]);
            if(c) a.box(px-facing*(i-7),py-25+j,1,1,c);
        }
        float lx=px+facing*10,ly=py-7+sin(a.time*3)*.65f;
        a.line(px+facing*4,py-10,lx,ly-5,ink);
        a.line(lx,ly-5,lx,ly,ink);
        lantern(a,lx,ly,.72f,8);
        a.light(px,py-17,18,rgb(0xff9a5c),.24f);
    }
};
void motes(Art& a) {
    a.layer(.95f);
    Random r(116);
    for(int i=0;i<180;++i) {
        float x=r.range(-35,1120)+sin(a.time*.75f+i)*8;
        float y=r.range(125,257)+sin(a.time*1.1f+i)*5;
        float bright=.5f+.5f*sin(a.time*r.range(.85f,2.4f)+i);
        if (x<a.left() || x>a.right() || bright<.33f) continue;
        Color c=i%4?rgb(0xffe477):rgb(0x92ffda);
        a.dot(x,y,fade(c,bright));
        if (bright>.81f) a.light(x,y,7,c,bright*.59f);
    }
    for(int i=0;i<99;++i) {
        float seed=r.range(0,1140),speed=r.range(.037f,.085f);
        float t=fract(a.time*speed+r.next());
        float x=seed-t*133+sin(i+a.time*1.4f)*9;
        float y=t*286-6+sin(a.time*1.5f+i)*4;
        if(x<a.left() || x>a.right() || x<63) continue;
        a.box(x,y,1.6f+cos(a.time*3+i),1,fade(rgb(0xff8598),.85f));
        a.dot(x+1,y-sin(i+a.time*2),rgb(0xffc7a0,181));
    }
}
void rain(Art& a) {
    Random r(424);
    for(int i=0;i<642;++i) {
        float x=r.range(-25,525),speed=r.range(.44f,.98f);
        float y=fract(r.next()+a.time*speed)*289;
        x-=y*.14f;
        a.line(x,y,x-1,y+speed*9,fade(rgb(0xb2d8ff),speed*.37f));
    }
    a.layer(.0f);
    for(int i=0;i<96;i++) {
        float x=r.range(2,277),y=r.range(173,267);
        float u=fract(r.next()+a.time*2);
        if ((x>174 && y>191 && y<239) || x<(y-180)*1.32f) continue;
        a.box(x-u*4,y,1+u*8,.8f,fade(rgb(0xa6c6ff),.46f*(1-u)));
    }
}
} // namespace

void tableau(Art& a,Scenery& cache,bool framing) {
    sky(a,cache);
    distance(a,cache);
    if(!framing) return;
    hillside(a);
    cabin(a);
    garden(a);
    pier(a);
    Traveler hero;
    hero.x=std::min(870.f,211+a.cam);
    hero.draw(a);
    motes(a);
    foreground(a);
}

class Lake final:public Game {
    Traveler player;
    Scenery cache;
    std::vector<Wish> wishes;
    float time=0,cam=0,dusk=0,sun=0;
    int palette=0;
    bool help=false,paused=false,wet=false;
public:
    Lake(float start,float at,int mode,bool rainy,bool controls):
        time(start),cam(std::clamp(at-211.f,0.f,602.f)),dusk(mode==1),sun(mode==2),
        palette(mode),help(controls),wet(rainy) { player.x=at; }
    void update(Context& c,float dt) override {
        const Input& in=c.input;
        if(in.pressed(Key::Escape)) c.quit=true;
        if(in.pressed(Key::F1)) help=!help;
        if(in.pressed(Key::P)) paused=!paused;
        if(in.pressed(Key::F2)) wet=!wet;
        if(in.pressed(Key::T)) palette=(palette+1)%3;
        constexpr Size choices[]={{256,144},{320,180},{480,270},{640,360},{960,540},{1280,720}};
        for (int i=0;i<6;++i)
            if (in.pressed(Key(int(Key::Num1)+i))) c.setResolution(choices[i].w,choices[i].h);
        if (in.pressed(Key::R)) { player={}; cam=0; wishes.clear(); }
        if(paused) return;
        time+=dt;
        player.update(in,dt);
        float target=std::clamp(player.x-211.f,0.f,602.f);
        cam+=(target-cam)*(1-std::exp(-5.4f*dt));
        float k=1-std::exp(-2.8f*dt);
        dusk+=((palette==1?1.f:0.f)-dusk)*k;
        sun+=((palette==2?1.f:0.f)-sun)*k;
        if (abs(dusk-(palette==1))<.0003f) dusk=float(palette==1);
        if (abs(sun-(palette==2))<.0003f) sun=float(palette==2);
        if (in.pressed(Key::E) || (in.clicked && in.inside)) {
            float x=player.x+player.facing*15,y=player.y-26;
            if (in.clicked) {
                float s=c.resolution.h/270.f;
                x=cam+240+(in.mouse.x-.5f*c.resolution.w)/s;
                y=in.mouse.y/s;
            }
            if(wishes.size()>=28) wishes.erase(wishes.begin());
            wishes.push_back({x,y,0,time*3});
        }
        for(auto& w:wishes) {
            w.age+=dt; w.y-=dt*(14+min(w.age*3,18.f));
            w.x+=dt*(5*sin(w.age*1.4f+w.phase)-7);
        }
        std::erase_if(wishes,[](Wish w){return w.y< -12;});
    }
    void draw(Frame& frame,const Context&) override {
        Art a(frame,time,cam,dusk,sun);
        frame.fx={time,.34f,.32f,wet?.81f:1.f};
        sky(a,cache);
        distance(a,cache);
        hillside(a);
        cabin(a);
        garden(a);
        pier(a);
        player.draw(a);
        for(auto w:wishes) {
            float size=1.4f-.64f*clamp(w.age/8.f);
            lantern(a,w.x,w.y,size,w.phase);
            for(int j=1;j<=3;++j)
                a.dot(w.x+sin(j+w.age*2)*3,w.y+j*3+4,rgb(0xffcf85,147));
        }
        motes(a);
        foreground(a);
        a.layer(0);
        if(wet) rain(a);
        if(help) {
            a.box(10,10,159,117,rgb(0x10102a,230));
            a.box(10,10,159,1,rgb(0xf5bc74));
            signText(a,18,18,"LUMEN LAKE",rgb(0xffdb91));
            int y=31;
            for (auto line:{"A D    MOVE   SHIFT RUN","SPACE  JUMP","E      SKY LANTERN",
                            "T      TIME   F2 RAIN","1-6    RESOLUTION","I      INTEGER SCALE",
                            "F3     EFFECT GALLERY","F11    FULLSCREEN","F12    SAVE PNG","P      PAUSE  R RESET","F1     CLOSE HELP"}) {
                signText(a,18,float(y),line,rgb(0xffede0)); y+=8;
            }
        }
    }
};
} // namespace lake

std::unique_ptr<px::Game> lake::makeLake(float time,float at,int mode,bool rain,bool controls) {
    return std::make_unique<Lake>(time,at,mode,rain,controls);
}

namespace lake {
void signText(Art& a,float x,float y,std::string_view text,Color col) {
    constexpr std::string_view glyphs="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    // 3 by 5 pixel capitals encoded as five octal scanlines.
    constexpr unsigned font[]={
        025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,
        055655,044447,057755,057775,025552,065644,025573,065655,034216,072222,
        055557,055552,055775,055255,055222,071247,
        075557,026227,071747,071717,055711,074717,074757,071222,075757,075717,000700
    };
    for (char c:text) {
        size_t i=glyphs.find(c);
        if (i!=std::string_view::npos) {
            for (int j=0;j<15;++j)
                if (font[i] & (1u<<(14-j))) a.box(x+j%3,y+j/3,1,1,col);
        }
        x+=5;
    }
}
} // namespace lake
