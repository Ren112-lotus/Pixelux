#include <pixelux/gameplay.hpp>
#include <iostream>
#include <stdexcept>
using namespace px;
void expect(bool test, const char* name) {
    if (!test) throw std::runtime_error(name);
}
int main() {
    Canvas c({12,10});
    c.clear();
    c.rect(-5,-2,7,3,rgb(0xFF0000));
    expect(c.get(1,0)==rgb(0xFF0000) && !c.get(2,0) && !c.get(-1,0),"clip");
    c.pixel(1,0,rgb(0x0000ff,128));
    expect(c.get(1,0)==rgb(0x7f0080),"alpha");
    c.line(6,1,1,6,rgb(0xaabbcc));
    expect(c.get(3,4)==rgb(0xaabbcc),"line");
    c.polygon({{1,2},{5,2},{5,7},{1,7}},rgb(0x123456));
    expect(c.get(4,6)==rgb(0x123456) && c.get(5,6)==0,"polygon");
    Sprite s{2,1,{rgb(0xff0000),rgb(0x00ff00)}};
    c.sprite(s,2,2,2,true);
    expect(c.get(2,3)==s.pixels[1] && c.get(4,3)==s.pixels[0],"sprite");
    s.save("test-io.png");
    auto loaded=Sprite::load("test-io.png");
    expect(loaded.w==2 && loaded.h==1 && loaded.pixels==s.pixels,"png");
    std::filesystem::remove("test-io.png");
    Tilemap map{3,1,{0,1,-1,1,0,1}};
    map.draw(c,s,{-2,5},2);
    expect(map.at(3,1)==-1 && map.at(2,1)==1 && c.get(0,6)==s.pixels[1],"tilemap");
    auto v=viewport({1340,860},{480,270},true);
    expect(v.w==960 && v.h==540 && v.x==190 && v.y==160,"integer scale");
    expect(viewport({100,200},{480,270},true).w==100,"downscale");
    Frame f;
    f.begin({320,180},0);
    f.canvas.clear(rgb(0x123456)); f.reflect({100});
    expect(f.background().get(0,0)==rgb(0x123456) && !f.canvas.get(0,0),"reflection");
    f.begin({640,360},1);
    expect(f.canvas.size()==Size{640,360} && !f.hasWater(),"resize");
    Animation walk{8,8,3,1,4,10};
    expect(walk.source(.3f).x==8 && walk.source(.3f).y==8 && walk.source(.4f).x==8,"animation");
    Tilemap walls{4,8,{-1,-1,-1,0, -1,-1,-1,0, 0,0,0,0}};
    Body b{{2,0},{6,7},{300,400}};
    auto contact=moveAndSlide(b,walls,.5f);
    expect(contact.right && contact.below && b.position.x==18 && b.position.y==9,"fast sweep");
    b.velocity={-30,-15};
    contact=moveAndSlide(b,walls,.2f);
    expect(!contact.right && !contact.below && b.position.x==12 && b.position.y==6,"depart wall");
    b.velocity={100,0};
    contact=moveAndSlide(b,walls,.2f,[](int tile){return tile==2;});
    expect(!contact.right && b.position.x==32,"non-solid layer");
    std::cout<<"Canvas and gameplay tests passed\n";
}
