#include "check.hpp"
#include <pixelux/stream.hpp>
#include <fstream>
#include <atomic>
using namespace px;
namespace {
void largeWorld() {
    TileView cam{{1000000000,-1000000000},{.25f,.5f},{16,10},2};
    auto v=cam.project({1000000001,-999999999});
    CHECK(v.x==31.5f && v.y==19);
    auto p=cam.pick(v);
    CHECK(p.x==1000000001 && p.y==-999999999);
    cam.move({-1,20.75f});
    CHECK(cam.origin.x==999999999 && cam.origin.y==-999999998);
    CHECK(cam.offset.x==15.25f && cam.offset.y==1.25f);
    cam.move({1,-20.75f});
    TileGrid g;
    g.set(1000000001,-999999999,{0,0,Tile::FlipY|Tile::Diagonal,3,.5f});
    g.set(1000000003,-999999999,{1});
    std::array<TileAtlas,1> atlases;
    atlases[0].cell={4,5};
    int n=0;
    cam.visit(g,{48,32},atlases,[&](auto&,Rect r,Affine pose,Color tint) {
        ++n;
        CHECK(r.w==4 && r.h==5 && tint==rgb(0xffffff,128));
        CHECK(pose.origin.x==31.5f && pose.origin.y==39);
        CHECK(pose.x.y==-5 && test::near(pose.y.x,6.4f));
    });
    CHECK(n==1);
    REJECTS(cam.move({1.e15f,0}));
    cam.zoom=0;
    REJECTS(cam.pick({13,20}));
}
void persist() {
    test::Sandbox tmp("stream");
    Jobs jobs(3);
    auto root=tmp.path/"history";
    std::atomic_int generated=0;
    auto fallback=[&](ChunkKey k){
        ++generated;
        TileChunk chunk;
        chunk.at(0,0)={14,0,0,k.x};
        return chunk;
    };
    {
        PersistentTiles m(jobs,root,fallback,2,2);
        m.focus({-1,-1},1);m.wait();
        CHECK(m.grid().resident()==9 && m.unsaved()==0 && generated==9);
        REJECTS(m.set(-65,0,{}));
        m.set(-32,-32,{14,0,0,-1});
        CHECK(!m.unsaved());
        REJECTS(m.edit({-1,-1},[](TileChunk& c){ c.at(0,0).opacity=-1; }));
        CHECK(m.grid().at(-32,-32).opacity==1 && !m.unsaved());
        m.set(-32,-32,{3,5,Tile::FlipY,7,.7f});
        for(int i=-2;i<=0;++i) m.set(i*32+5,4,{8,2,3,9,.375f});
        CHECK(m.unsaved()==4);
        m.focus({9999,0},0);
        m.focus({-1,-1},1);
        m.wait();
        CHECK(m.grid().resident()==9 && m.grid().at(-32,-32)==Tile{3,5,2,7,.7f});
        for(int i=-2;i<=0;++i) CHECK(m.grid().at(i*32+5,4)==Tile{8,2,3,9,.375f});
        m.edit({-1,-1},[](TileChunk& c){
            for(int i=0;i<1024;++i) c.cells[i]={i,i%4,unsigned(i%8),-i,i/1024.f};
        });
        m.checkpoint();
        CHECK(!m.unsaved() && !m.loading());
    }
    CHECK(std::distance(std::filesystem::directory_iterator(root),{})==4);
    {
        PersistentTiles m(jobs,root,{});
        m.focus({-1,-1},0);m.wait();
        for(int i=0;i<1024;++i) CHECK(m.grid().at(-32+i%32,-32+i/32)==Tile{i,i%4,unsigned(i%8),-i,i/1024.f});
    }
    auto path=root/"-1_-1.pxchunk";
    auto json=readJson(path);
    json.at("data")["x"]=1;
    writeJson(path,json);
    PersistentTiles damaged(jobs,root,fallback);
    generated=0;
    damaged.focus({-1,-1},0);
    REJECTS(damaged.wait());
    CHECK(!generated && damaged.grid().resident()==0);
    SaveFile{}.save(path,{{"x",-1},{"y",-1},{"runs",Json::array({Json::array({1025,0,0,0,0,1})})}});
    damaged.focus({-1,-1},0);
    REJECTS(damaged.wait());
}
void retry() {
    test::Sandbox temp("stream-write");
    Jobs jobs(1);
    auto dir=temp.path/"world";
    PersistentTiles tiles(jobs,dir,{});
    tiles.focus({1,-5},0);tiles.wait();
    tiles.set(32,-160,{1234});
    // A regular file in the expected directory deliberately blocks replacement.
    std::ofstream(dir)<<"test";
    REJECTS(tiles.checkpoint());
    CHECK(tiles.unsaved()==1);
    std::filesystem::rename(dir,temp.path/"obstacle.txt");
    tiles.checkpoint();
    CHECK(tiles.unsaved()==0);
    PersistentTiles reopened(jobs,dir,{});
    reopened.focus({1,-5},0);reopened.wait();
    CHECK(reopened.grid().at(32,-160).index==1234);
}
}
int main() {return test::run([]{largeWorld();persist();retry();});}
