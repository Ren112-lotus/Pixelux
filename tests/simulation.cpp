#include "check.hpp"
#include <pixelux/terrain.hpp>
#include <pixelux/matter.hpp>
#include <pixelux/fluid.hpp>
#include <pixelux/procedural.hpp>
using namespace px;
using test::near;
namespace {
void terrain() {
    Terrain t({96,64},rgb(0xffffee));
    CHECK(t.rebuildCollision()==6 && t.rebuildCollision()==0);
    CHECK(t.rectangles(0).size()==1 && t.rectangles(0).front().w==32);
    auto version=t.revision(0);
    CHECK(t.eraseCircle({48,16},7)>130 && !t.solid(48,16));
    CHECK(t.rebuildCollision()==1 && t.revision(0)==version);
    auto ray=t.ray({48,16},{48,63});
    CHECK(ray && near(ray->point.y,23) && ray->normal.y==-1);
    CHECK(!t.ray({47,15},{49,17}));
    auto outside=t.ray({-100,2},{120,2});
    CHECK(outside && near(outside->point.x,0));
    for(int y=0;y<64;++y) for(int x=0;x<96;++x) {
        int count=0;
        for(auto r:t.rectangles(y/32*3+x/32)) count+=(x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h);
        CHECK(count==int(t.solid(x,y)));
    }
#ifdef PIXELUX_WITH_PHYSICS
    Physics2D physics;
    {
        TerrainCollider colliders(physics);
        CHECK(colliders.sync(t)==6 && physics.count()==6);
        CHECK(colliders.sync(t)==0);
        auto hit=physics.ray({48,16},{48,63});
        CHECK(hit && near(hit->point.y,23,.05f));
        t.eraseCircle({48,16},10);
        CHECK(colliders.sync(t)==1 && physics.count()==6);
        hit=physics.ray({48,16},{48,63});
        CHECK(hit && near(hit->point.y,26,.05f));
    }
    CHECK(physics.count()==0);
#endif
}
void matter() {
    MatterGrid grid({32,24});
    grid.define(1,{Phase::Solid,rgb(0x666666)});
    grid.define(2,{Phase::Powder,rgb(0xcc7733),2});
    grid.define(3,{Phase::Liquid,rgb(0x3377cc),1,1,0,0,0,true});
    grid.define(4,{Phase::Solid,rgb(0xaaff55),1,1,1,3});
    for(int i=0;i<32;++i) grid.set(i,22,1);
    for(int i=0;i<6;++i) for(int j=0;j<4;++j) {
        grid.set(10+i,10+j,3);grid.set(10+i,1+j,2);
    }
    for(int i=0;i<64;++i) grid.tick();
    CHECK(grid.count(2)==24 && grid.count(3)==24 && grid.count(1)==32);
    for(int x=0;x<32;++x) CHECK(grid.get(x,23).type==0);
    CHECK(grid.get(12,21).type==2);
    for(int x=0;x<6;++x) grid.set(x,0,4);
    CHECK(grid.ignite(0,0));
    grid.tick();
    CHECK(grid.get(1,0).burning==3 && !grid.get(2,0).burning);
    Frame frame;frame.begin(grid.size(),0);
    grid.draw(frame);
    CHECK(frame.surface().get(1,0).radiance>0);
    for(int i=0;i<9;++i) grid.tick();
    CHECK(grid.count(4)==0);
}
void fluid() {
    FluidGrid grid({40,24});
    for(int j=0;j<24;++j) grid.solid(20,j,true);
    grid.inject({13,12},5,{24,1},1,1);
    auto before=grid.divergence();
    grid.project(60);
    CHECK(before>0 && grid.divergence()<.1f*before);
    grid.settings.buoyancy=12;
    for(int k=0;k<60;++k) grid.advance(1.f/60);
    float mass=0,leak=0;
    for(int j=0;j<24;++j) for(int i=0;i<40;++i) {
        float d=grid.density({i+.5f,j+.5f});
        CHECK(std::isfinite(d) && d>=0);
        mass+=d;
        if(i>=20) leak+=d;
    }
    CHECK(mass>1 && leak==0);
    CHECK(grid.flowMap(10).pixels.size()==960);
    CHECK(grid.temperature({13,12})<1);
    Canvas c({80,48});grid.draw(c,{0,0,80,48},rgb(0x123456));
    CHECK(std::any_of(c.data().begin(),c.data().end(),[](Color v){return v!=0;}));
    grid.clear();
    CHECK(grid.divergence()==0 && grid.blocked(20,0));
}
void procedural() {
    Generator g(43);
    auto select=[](int,int,float h){return Tile{int(h*12)};};
    auto a=g.tiles({-1,0},{},select);
    CHECK(a.at(31,5).index==int(g.fractal(-1,5)*12));
    CHECK(a.cells==g.tiles({-1,0},{},select).cells);
    CHECK(a.cells!=Generator(44).tiles({-1,0},{},select).cells);
    auto left=g.scatter({-60,-60,60,120},8);
    auto right=g.scatter({0,-60,60,120},8);
    left.insert(left.end(),right.begin(),right.end());
    CHECK(left.size()>20 && left.size()==g.scatter({-60,-60,120,120},8).size());
    for(size_t i=0;i<left.size();++i) for(size_t j=0;j<i;++j) CHECK(length(left[i]-left[j])>=8);
}
}
int main(){ return test::run([]{terrain();matter();fluid();procedural();}); }
