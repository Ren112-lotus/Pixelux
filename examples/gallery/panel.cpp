#include "controls.hpp"
#include "artifacts.hpp"
#include "type.hpp"

namespace gallery {
namespace {
using namespace px;
using namespace ui;
using enum Face;
using enum Align;
constexpr Color page=rgb(0x0c1019), side=rgb(0x121824), line=rgb(0x293342);
constexpr Color raised=rgb(0x1c2534), hover=rgb(0x222f40), selected=rgb(0x173838);
constexpr Color ink=rgb(0xf1f5f8), label=rgb(0xc2cddd), muted=rgb(0x8b9db4);
constexpr Color mint=rgb(0x67e7ca),gold=rgb(0xffcb74),cool=rgb(0x456374);
std::string pad(int value,int n=3) {
    auto s=std::to_string(value);
    return std::string(std::max(0,n-int(s.size())),'0')+s;
}
void round(Canvas& c,Rect box,Color color,int r=7) {
    auto [x,y,w,h]=box;
    r=std::min({r,w/2,h/2});
    c.rect(x,y+r,w,h-r*2,color);
    for(int i=0;i<r;++i) {
        int offset=r-int(std::round(std::sqrt(float(r*r)-(r-i-.5f)*(r-i-.5f))));
        c.rect(x+offset,y+i,w-2*offset,1,color);
        c.rect(x+offset,y+h-i-1,w-2*offset,1,color);
    }
}
void star(Canvas& c,int x,int y,Color color) {
    c.polygon({{x,y-8},{x+2,y-3},{x+8,y-2},{x+4,y+2},{x+5,y+8},
               {x,y+5},{x-5,y+8},{x-4,y+2},{x-8,y-2},{x-2,y-3}},color);
}
void chevron(Canvas& c,int x,int y,int dir,Color color) {
    for(int j=-1;j<=1;++j) {
        c.line(x+j-dir*3,y-6,x+j+dir*3,y,color);
        c.line(x+j+dir*3,y,x+j-dir*3,y+6,color);
    }
}
void arrow(Canvas& c,Rect r,int dir,Color color) {
    int x=r.x+r.w/2,y=r.y+r.h/2;
    c.rect(x-8,y-1,17,2,color);
    chevron(c,x+5*dir,y-1,dir,color);
}

void list(Canvas& c,const Controls& s) {
    auto& o=s.options;
    auto& focus=item(o.feature);
    bool filtered=o.starred;
    c.rect(0,0,392,810,side);
    c.rect(391,0,1,810,line);
    auto& icon=moth();
    c.blit(icon,{0,0,icon.w,icon.h},{22,18,65,51});
    text(c,96,42,"Pixelux",32,ink,Bold);
    c.rect(220,32,1,24,cool);
    text(c,239,45,"EFFECT GALLERY",17,mint,Code,Left,136);

    round(c,{21,91,349,42},line,9);
    round(c,{22,92,347,40},page,8);
    auto chosen=filtered?starsOnly:all;
    round(c,{chosen.x+2,chosen.y+2,chosen.w-4,chosen.h-4},selected,6);
    if((filtered && s.hover==All) || (!filtered && s.hover==Stars)) {
        auto hot=filtered?all:starsOnly;
        round(c,{hot.x+2,hot.y+2,hot.w-4,hot.h-4},raised,6);
    }
    text(c,86,111,localized("すべて","All"),17,filtered?label:mint,Bold,Center);
    text(c,144,113,pad(count),17,filtered?muted:mint,Code,Center);
    star(c,219,111,gold);
    text(c,258,111,localized("優先","Stars"),17,filtered?mint:label,Bold,Center);
    text(c,301,113,std::to_string(stars),17,filtered?mint:muted,Code,Center);
    round(c,{332,101,22,22},filtered?cool:line,4);
    text(c,343,113,"F",15,filtered?ink:label,Code,Center);

    if(s.hover==PrevGroup) round(c,prevGroup,hover);
    if(s.hover==NextGroup) round(c,nextGroup,hover);
    if(s.hover==Menu) round(c,groupMenu,hover);
    chevron(c,39,170,-1,label);
    chevron(c,350,170,1,label);
    int group=focus.group;
    auto title=s.menu?localized("カテゴリを選択","Categories"):localized("カテゴリ移動","Go to category");
    text(c,191,169,title,18,ink,Bold,Center,210);
    int k=s.menu?-1:1;
    for(int j=0;j<2;++j) {
        c.line(305,169-2*k+j,310,169+3*k+j,muted);
        c.line(310,169+3*k+j,315,169-2*k+j,muted);
    }
    c.rect(22,194,347,1,line);
    if(!s.menu) {
        for(int n=0;n<rowCount && n+s.first<int(s.list.size());++n) {
            auto& entry=item(s.list[s.first+n]);
            int number=int(entry.id);
            bool active=entry.id==focus.id;
            auto r=row(n);
            int mid=r.y+r.h/2;
            if(active || s.hover==number) round(c,r,active?selected:hover,6);
            if(active) round(c,{r.x,mid-11,3,23},mint,1);
            text(c,33,mid+1,pad(number),16,active?mint:muted,active?Code:Mono);
            text(c,80,mid,localized(entry.japanese,entry.name),18,active?ink:label,active?Bold:Body,Left,258);
            if(entry.star) star(c,352,mid,gold);
        }
        int rail=rows.h*rowCount-1;
        int grip=std::max(26,rail*rowCount/int(s.list.size()));
        int position=(rail-grip)*s.first/std::max(1,int(s.list.size())-rowCount);
        round(c,{381,rows.y,3,rail},raised,1);
        round(c,{381,rows.y+position,3,grip},cool,1);
    } else {
        for(int n=0;n<groupCount;++n) {
            auto r=row(n);
            int y=r.y+r.h/2;
            bool enabled=s.hasGroup(n);
            if(n==group || s.hover==groupBase+n) round(c,r,n==group?selected:hover);
            text(c,33,y+1,pad(n+1,2),16,enabled?mint:cool,Mono);
            text(c,80,y,localized(groups[n].japanese,groups[n].name),18,enabled?ink:cool,Bold);
            if(enabled) chevron(c,351,y,1,muted);
        }
        text(c,193,663,localized("Page Up / Down でカテゴリ移動","Page Up / Down"),16,muted,Body,Center,325);
    }

    c.rect(22,733,347,1,line);
    auto input=jumpBox;
    bool invalid=s.jumping && !s.digits.empty() && !valid(std::stoi(s.digits));
    round(c,input,invalid?rgb(0xf08982):s.jumping?mint:s.hover==Jump?cool:line);
    round(c,{input.x+1,input.y+1,input.w-2,input.h-2},page,6);
    text(c,38,768,"#",21,s.jumping?mint:muted,Code);
    if(s.jumping) text(c,65,768,s.digits+"_",20,ink,Code);
    else text(c,65,767,localized("番号で移動   001 - 154","Jump to ID   001 - 154"),16,muted);
    text(c,350,768,"ENTER",15,s.jumping?mint:muted,Code,Right);
}

void heading(Canvas& c,const Controls& s) {
    auto& entry=item(s.options.feature);
    auto group=groups[entry.group];
    text(c,436,28,pad(int(entry.id)),19,mint,Code);
    text(c,478,28,"/ 154",17,muted,Mono);
    c.rect(550,20,1,17,cool);
    int x=571;
    x+=text(c,x,26,localized(group.japanese,group.name),17,label,Bold);
    chevron(c,x+19,27,1,cool);
    x+=38;
    x+=text(c,x,26,localized(entry.japanese,entry.name),17,label,Body,Left,422);
    if(entry.star) star(c,x+20,27,gold);
    text(c,434,69,entry.name,39,ink,Bold,Left,581);
    text(c,436,112,localized(entry.tip,""),17,label,Body,Left,594);
    auto tint=s.options.tour?mint:label;
    round(c,autoAdvance,s.options.tour?selected:s.hover==Tour?hover:raised,9);
    text(c,1081,79,localized("自動送り","Tour"),16,tint,Bold,Center,72);
    text(c,1130,81,"T",16,tint,Code,Center);
    bool play=!s.options.paused;
    round(c,pause,s.hover==Pause?hover:raised,9);
    if(play) {
        c.rect(1175,71,5,18,label);
        c.rect(1186,71,5,18,label);
    } else c.polygon({{1177,70},{1192,80},{1177,90}},mint);
    bool active=s.on();
    round(c,toggle,s.hover==Toggle?(active?rgb(0x23514a):hover):(active?selected:raised),9);
    text(c,1247,81,active?"ON":"OFF",19,active?mint:label,Code,Center);
    round(c,{1274,68,47,24},active?mint:cool,12);
    c.ellipse(active?1309:1286,80,8,8,active?page:ink);
    round(c,expand,s.hover==Expand?hover:raised,9);
    for(int i:{-1,1}) for(int j:{-1,1}) {
        int x0=1371+10*i,y0=80+9*j;
        c.rect(x0-(i>0?6:1),y0-1,8,2,label);
        c.rect(x0-1,y0-(j>0?6:1),2,8,label);
    }
    c.rect(preview.x-1,preview.y-1,preview.w+2,preview.h+2,line);
    // Panel cache copies only the opaque margins into Frame::overlay.
    c.rect(preview.x,preview.y,preview.w,preview.h,page);
}

void footer(Canvas& c,const Controls& s) {
    auto& e=item(s.options.feature);
    bool integer=e.id==Id::IntegerScaling;
    chevron(c,440,711,-1,mint);
    chevron(c,462,711,1,mint);
    c.line(454,703,448,719,mint);
    c.line(455,703,449,719,mint);
    text(c,483,712,e.api,19,label,Mono,Left,414);
    bool split=s.options.split;
    round(c,compareMode,split?selected:s.hover==Split?hover:raised);
    Color tint=split?mint:label;
    c.rect(928,704,8,15,tint);
    c.rect(939,704,7,15,tint);
    c.rect(939,705,6,13,split?selected:s.hover==Split?hover:raised);
    text(c,999,711,split && s.on()?"OFF  |  ON":localized("左右比較","Split"),16,tint,Bold,Center,95);
    text(c,1074,712,"C",17,tint,Code,Center);
    text(c,1264,712,integer?(s.on()?"384 x 216   2x":"384 x 216   2.5x"):"480 x 270   2x",16,muted,Mono,Right);
    c.rect(1286,704,1,15,cool);
    c.ellipse(1312,711,3,3,s.options.paused?gold:mint);
    text(c,1396,712,s.options.paused?"PAUSED":"VULKAN",16,s.options.paused?gold:mint,Code,Right);

    c.rect(436,736,960,1,line);
    round(c,prev,s.hover==Prev?hover:raised,6);
    round(c,next,s.hover==Next?hover:raised,6);
    arrow(c,prev,-1,label);
    arrow(c,next,1,label);
    text(c,535,766,localized("選択","Select"),16,label);
    auto key=[&](int x,int w,std::string_view a,std::string_view b,int maxWidth) {
        round(c,{x,752,w,31},raised,5);
        text(c,x+w/2,768,a,16,ink,Code,Center,w-4);
        text(c,x+w+10,766,b,16,label,Body,Left,maxWidth);
    };
    key(612,66,"SPACE",localized("切替","On/off"),60);
    key(766,32,"B",localized("長押しで比較","Hold to compare"),125);
    key(958,32,"P",s.options.paused?localized("再生","Play"):localized("一時停止","Pause"),79);
    key(1106,50,"TAB",localized("パネル","Panel"),75);
    key(1260,50,"F12",localized("画像保存","Save PNG"),81);
}
} // namespace

void drawPanel(px::Canvas& c,const Controls& state) {
    c.clear(page);
    list(c,state);
    heading(c,state);
    footer(c,state);
}
} // namespace gallery
