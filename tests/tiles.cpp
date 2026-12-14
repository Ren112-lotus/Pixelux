#include "check.hpp"
#include <pixelux/tiles.hpp>
#include <fstream>

using namespace px;
namespace {
void sparse() {
    TileGrid grid;
    grid.set(-32,-33,{1});
    CHECK(TileGrid::chunk(-32,-33)==ChunkKey{-1,-2});
    CHECK(grid.at(-32,-33).index==1 && grid.at(-31,-33).index==-1);
    for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j) grid.set(i,j,Tile{.terrain=2});
    CHECK(grid.neighbors(0,0)==255);
    grid.set(0,-1,{});
    CHECK(grid.neighbors(0,0)==110);
    std::array<int,16> variants{};
    variants[14]=88;
    grid.autotile({0,0,1,1},variants);
    CHECK(grid.at(0,0).index==88);
    int count=0;
    grid.visit({-100,-100,200,200},[&](int,int,Tile){++count;});
    CHECK(count==9);
    Jobs jobs(2);
    ChunkStream stream(jobs,[](ChunkKey key) {
        TileChunk chunk;
        chunk.at(0,0)={4,0,0,key.x};
        return chunk;
    },2);
    int evicted=0;
    stream.onEvict=[&](ChunkKey key,const TileChunk& c){CHECK(c.at(0,0).terrain==key.x);++evicted;};
    stream.focus({2024,-500},2);
    stream.focus({-2,3},1);
    stream.wait();
    CHECK(stream.grid.resident()==9 && stream.grid.at(-64,96).terrain==-2 && !stream.busy());
    stream.focus({-1,3},1);
    stream.wait();
    CHECK(evicted==3 && stream.grid.resident()==9);
}
void maps() {
    test::Sandbox tmp("maps");
    const auto root=tmp.path;
    Color r=rgb(0xff0000),b=rgb(0x0000ff),g=rgb(0x00ff00);
    Sprite atlas{4,2,{r,b,g,r,g,r,b,g}};
    atlas.save(root/"tiles.png");
    std::ofstream(root/"tiles.tsj")<<R"({"tilewidth":2,"tileheight":2,"columns":2,"image":"tiles.png",
        "tiles":[{"id":0,"properties":[{"name":"solid","value":true}]}]})";
    std::ofstream(root/"scene.tmj")<<R"({
     "tilewidth":2,"tileheight":2,"tilesets":[{"firstgid":1,"source":"tiles.tsj"}],
     "layers":[{"type":"group","offsetx":2,"layers":[
         {"type":"tilelayer","name":"map","compression":"zlib","encoding":"base64",
           "chunks":[{"x":-1,"y":0,"width":2,"height":2,"data":"eJxjZGBoYGJgUGBgYGBgZGBgAAAH3ACl"}]},
         {"type":"objectgroup","objects":[{"id":2,"name":"door","x":10,"y":15,"class":"portal",
           "properties":[{"name":"exit","value":"lake"}]}]}]}]})";
    auto m=TileWorld::tiled(root/"scene.tmj");
    CHECK(m.atlases.at(0).properties.at(0).at("solid")==true);
    CHECK(m.objects[0].position.x==12 && m.objects[0].properties.at("exit")=="lake");
    CHECK(m.layers[0].tiles.at(-1,0).flags==Tile::FlipX && m.layers[0].tiles.at(0,0).flags==Tile::Diagonal);
    Canvas view({4,4});
    m.loadImages();
    m.draw(view);
    CHECK(view.get(0,0)==b && view.get(1,0)==r && view.get(2,0)==g && view.get(3,0)==b);
    CHECK(view.get(2,1)==r && view.get(0,2)==0 && view.get(2,2)==r);
    int count=0;
    m.visit({2,2},Camera{{2,2}},[&](auto&,Rect,Affine,Color){++count;});
    CHECK(count==1);
    std::ofstream(root/"world.ldtk")<<R"({"defs":{"tilesets":[
        {"uid":42,"relPath":"tiles.png","tileGridSize":2,"__cWid":2}]},
        "levels":[{"identifier":"A","worldX":20,"worldY":-90,"externalRelPath":"A.ldtkl"}]})";
    std::ofstream(root/"A.ldtkl")<<R"({"layerInstances":[
        {"__identifier":"Actors","__type":"Entities","__gridSize":2,"entityInstances":[
          {"__identifier":"Dog","iid":"12","px":[3,4],"fieldInstances":[{"__identifier":"age","__value":6}]}]},
        {"__identifier":"ground","__type":"IntGrid","__gridSize":2,"__cWid":2,"__cHei":2,
        "__tilesetDefUid":42,"intGridCsv":[3,0,0,1],
        "autoLayerTiles":[{"t":1,"px":[0,0],"f":0},{"t":0,"px":[2,2],"f":2}],
        "gridTiles":[{"t":0,"px":[0,0],"f":0}]}]})";
    auto l=TileWorld::ldtk(root/"world.ldtk");
    CHECK(l.layers.size()==1 && l.layers[0].tiles.at(0,0).terrain==3);
    CHECK(l.objects[0].position.y==-86 && l.objects[0].properties.at("age")==6);
    l.loadImages();
    view.clear();
    l.draw(view,Camera{{20,-90}});
    CHECK(view.get(0,0)==r && view.get(2,2)==g && view.get(0,2)==0);
}
}
int main(){return test::run([]{sparse();maps();});}
