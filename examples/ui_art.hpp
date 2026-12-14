#pragma once
#include <pixelux/ui.hpp>

// A small in-memory atlas for the UI example. Sprites can also come from PNG.
namespace satchel {
using namespace px;
using Image=std::shared_ptr<const Sprite>;
enum Icon { Crystal, Potion, Leaf, Berry, Book, Star, Feather, Compass, Fungus, Flower,
            KeyItem, Shell, Bag, Coin, Gear, Count };
constexpr Color gold=rgb(0xf5ce86),paper=rgb(0xfff2d1),ice=rgb(0x88f3db);
constexpr Color muted=rgb(0xa6bac6),night=rgb(0x101929);
inline void star(Canvas& a,int x,int y,int n,Color c) {
    a.rect(x-n,y,n*2+1,1,c);a.rect(x,y-n,1,n*2+1,c);
    if(n>2) a.rect(x-1,y-1,3,3,c);
}
inline Image makeIcon(int item) {
    Canvas a({24,24});
    auto dark=rgb(0x17162c),white=rgb(0xfffadb),amber=rgb(0xd58237),brass=rgb(0x984332);
    auto pine=rgb(0x14635a),mint=rgb(0x4fd697),lime=rgb(0xc9f575);
    auto red=rgb(0xdc365e),light=rgb(0xff845d),wine=rgb(0x8a244f);
    auto blue=rgb(0x235580),cyan=rgb(0x30b9cf),jade=rgb(0x57f6e8);
    auto oval=[&](int x,int y,int rx,int ry,Color c){a.ellipse(x,y,rx,ry,c);};
    auto box=[&](int x,int y,int w,int h,Color c){a.rect(x,y,w,h,c);};
    auto line=[&](int x,int y,int x2,int y2,Color c){a.line(x,y,x2,y2,c);};
    auto poly=[&](std::initializer_list<Point> p,Color c){a.polygon(p,c);};
    switch(item) {
    case Crystal:
        poly({{2,11},{9,13},{12,21},{6,19}},blue);
        poly({{2,11},{7,14},{8,19}},jade);
        poly({{12,20},{16,11},{21,9},{19,17}},cyan);
        poly({{16,13},{21,9},{17,16}},white);
        poly({{7,8},{13,1},{17,6},{14,19},{10,22},{7,16}},rgb(0x3779ae));
        poly({{7,8},{13,1},{10,10},{10,21},{7,16}},rgb(0x75ffdb));
        poly({{10,10},{17,6},{14,17},{10,21}},rgb(0x21d6c9));
        poly({{10,10},{13,1},{17,6}},rgb(0xcafff6));
        line(7,8,12,2,white);line(10,10,15,7,white);line(10,10,10,15,ice);
        star(a,5,5,2,white);star(a,19,4,1,gold);
        break;
    case Potion:
        oval(11,14,7,7,blue);oval(11,14,6,6,ice);oval(11,14,5,5,wine);
        box(7,9,9,4,blue);oval(11,15,5,3,red);oval(11,13,5,1,light);
        box(8,5,7,5,cyan);box(9,5,2,5,white);box(7,5,9,2,ice);
        box(9,2,5,3,brass);box(9,2,4,2,gold);
        box(7,8,9,1,amber);box(8,8,4,1,gold);
        box(6,12,2,3,white);box(8,11,1,1,white);box(13,16,2,2,light);
        star(a,19,8,2,gold);break;
    case Leaf:
        for(int i=0;i<3;++i) {
            int x=6+i*5,y=i==1?6:i==0?10:12;
            oval(x,y,3,5,pine);oval(x-1,y-1,2,4,mint);
            line(x-2,y-3,x-1,y,lime);line(x,y,x==6?11:10,18,lime);
        }
        line(9,21,12,5,ice);box(8,17,6,2,amber);box(8,17,4,1,gold);
        break;
    case Berry:
        oval(10,6,5,2,pine);oval(7,5,4,2,mint);line(3,4,9,6,lime);
        line(10,11,15,3,amber);line(11,8,17,10,gold);
        for(Point p: {Point{8,12},Point{16,13},Point{11,17}}) {
            oval(p.x,p.y,4,4,wine);oval(p.x-1,p.y-1,3,3,red);
            box(p.x-2,p.y-3,2,2,light);a.pixel(p.x-2,p.y-2,white);
        }
        break;
    case Book:
        box(4,4,15,17,brass);box(5,14,14,6,gold);box(6,16,13,3,white);
        box(4,3,15,14,rgb(0x663b82));box(6,3,13,12,rgb(0x9358ab));
        box(8,4,10,10,rgb(0x462e6a));box(5,3,2,13,rgb(0xdb6b80));
        for(int y:{4,13}) box(4,y,4,2,gold);
        star(a,13,9,3,gold);a.pixel(13,9,white);
        box(12,17,3,5,red);box(12,17,1,4,light);break;
    case Star:
        poly({{12,1},{15,8},{23,9},{17,14},{18,22},{12,18},{5,21},{7,14},{1,8},{9,8}},amber);
        poly({{12,1},{15,8},{22,9},{15,13},{18,20},{12,16},{5,20},{8,12},{1,8},{9,8}},gold);
        poly({{12,3},{12,13},{3,9},{10,9}},white);
        star(a,12,12,3,rgb(0xffdc57));star(a,12,12,1,white);break;
    case Feather:
        poly({{4,18},{6,10},{12,4},{21,2},{18,12},{13,17}},blue);
        poly({{4,18},{6,10},{12,4},{21,2},{13,12}},ice);
        poly({{4,18},{18,6},{16,12},{10,16}},cyan);
        line(3,21,18,5,white);line(4,21,11,14,gold);
        line(6,9,9,10,night);line(14,13,19,12,night);break;
    case Compass:
        oval(12,4,3,3,gold);oval(12,4,1,1,dark);
        oval(12,13,8,8,brass);oval(12,12,8,8,amber);oval(12,12,7,7,gold);
        oval(12,12,6,6,blue);oval(12,12,5,5,dark);
        for(Point p:{Point{7,12},Point{17,12},Point{12,7},Point{12,17}}) a.pixel(p.x,p.y,white);
        line(8,16,16,8,white);poly({{10,11},{17,7},{13,14}},light);
        poly({{10,11},{13,14},{7,17}},ice);a.pixel(12,12,gold);break;
    case Fungus:
        oval(12,16,4,5,amber);oval(11,16,3,4,gold);box(10,15,2,5,white);
        oval(11,11,9,4,wine);oval(11,9,8,6,red);oval(11,7,6,4,light);
        box(4,10,15,2,red);oval(8,7,2,2,white);oval(15,9,1,1,white);box(12,4,2,1,white);
        break;
    case Flower:
        line(10,21,13,7,pine);line(10,20,13,7,mint);
        oval(7,16,3,1,mint);line(4,15,10,18,lime);oval(15,15,3,1,pine);
        for(Point p:{Point{12,4},Point{8,7},Point{9,11},Point{15,11},Point{16,7}}) {
            oval(p.x,p.y,3,3,rgb(0xb35087));oval(p.x,p.y-1,2,2,rgb(0xffafbe));
            box(p.x-1,p.y-2,2,1,white);
        }
        oval(12,8,2,2,amber);star(a,12,7,1,gold);break;
    case KeyItem:
        line(4,18,16,6,amber);line(4,19,16,7,gold);line(5,19,17,7,brass);
        line(5,19,7,21,gold);line(8,16,10,18,gold);oval(15,7,5,5,amber);
        oval(15,6,4,4,gold);oval(15,6,3,3,brass);oval(15,6,2,2,cyan);star(a,15,6,1,ice);
        line(9,10,13,14,gold);star(a,19,4,2,white);break;
    case Shell:
        oval(12,11,9,7,rgb(0x9f589d));oval(12,10,8,6,rgb(0xf593a7));
        for(int x=4;x<=20;x+=4) {
            int y=5+std::abs(x-12)/2;
            oval(x,y,2,2,rgb(0xffc493));line(x,y,12,18,white);
            line(x+1,y+1,13,18,rgb(0xd9739c));
        }
        box(8,18,9,2,gold);box(10,17,5,2,white);break;
    case Bag:
        box(8,1,8,5,amber);box(10,3,4,2,dark);box(3,9,18,11,brass);
        box(5,5,14,17,amber);box(6,6,12,15,brass);box(4,5,16,7,gold);
        box(4,7,16,5,amber);box(6,11,12,2,brass);
        for(int x:{6,16}) {box(x,7,2,13,rgb(0x632b33));box(x-1,11,4,3,gold);box(x,12,2,1,brass);}
        box(9,15,6,5,amber);box(9,15,6,1,gold);star(a,12,9,2,white);break;
    case Coin:
        oval(12,12,9,9,brass);oval(12,11,9,9,gold);oval(12,11,7,7,amber);
        oval(12,12,6,6,rgb(0xf7b23e));star(a,12,11,4,white);break;
    case Gear:
        for(int i=0;i<8;++i) box(10+int(std::round(8*std::cos(.7854*i))),
                                  10+int(std::round(8*std::sin(.7854*i))),4,4,gold);
        oval(12,12,8,8,gold);oval(12,12,5,5,night);oval(12,12,3,3,amber);break;
    }
    auto s=a.snapshot();
    for(int y=0;y<24;++y) for(int x=0;x<24;++x)
        if(!a.get(x,y)&&(a.get(x-1,y)||a.get(x+1,y)||a.get(x,y-1)||a.get(x,y+1)))
            s.pixels[y*24+x]=dark;
    return std::make_shared<Sprite>(std::move(s));
}
// A 15 px frame with beveled corners. Only its center pixel needs to stretch.
inline NineSlice frame(Color body,Color edge,Color shine,int scale=1) {
    Canvas a({15,15});
    auto rect=[&](int margin,int cut,Color c) {
        int n=15-margin*2;
        a.rect(margin+cut,margin,n-cut*2,n,c);
        a.rect(margin,margin+cut,n,n-cut*2,c);
        if(cut>=2) a.rect(margin+1,margin+1,n-2,n-2,c);
    };
    rect(0,3,rgb(0x090e20));rect(1,3,edge);rect(2,2,body);
    a.rect(4,2,7,1,shine);
    for(int x:{3,11}) for(int y:{3,11}) {a.pixel(x,y,edge);a.pixel(x+(x<7?1:-1),y,shine);}
    return {std::make_shared<Sprite>(a.snapshot()),{7,7,7,7},{},false,scale};
}
} // namespace satchel
