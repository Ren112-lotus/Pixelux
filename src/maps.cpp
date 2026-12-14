#include <pixelux/tiles.hpp>
#include <lodepng.h>
#include <climits>
#include <numbers>

namespace px {
namespace {
using Path=std::filesystem::path;
Path relativeTo(const Path& file,const std::string& name) {
    return (file.parent_path()/Path(std::u8string(name.begin(),name.end()))).lexically_normal();
}
int positive(const Json& j) {
    int v=j.get<int>();
    if(v<1 || v>1048576) throw std::invalid_argument("Invalid map dimension");
    return v;
}
int coordinate(int origin,int delta) {
    int64_t result=int64_t(origin)+delta;
    if(result<INT_MIN || result>INT_MAX) throw std::out_of_range("Map coordinate overflow");
    return int(result);
}
Json properties(const Json& data,bool ldtk=false) {
    Json result=Json::object();
    auto key=ldtk?"fieldInstances":"properties";
    if(data.contains(key)) for(auto& p:data.at(key)) {
        auto name=p.at(ldtk?"__identifier":"name").get<std::string>();
        result[name]=p.at(ldtk?"__value":"value");
    }
    return result;
}
std::vector<uint8_t> base64(const std::string& s) {
    constexpr std::string_view alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t bits=0;
    int count=0;
    std::vector<uint8_t> out;
    for(unsigned char ch:s) {
        if(ch=='=') break;
        if(ch==' ' || ch=='\r' || ch=='\n' || ch=='\t') continue;
        auto val=alphabet.find(char(ch));
        if(val==std::string_view::npos) throw std::invalid_argument("Bad base64 tile data");
        bits=bits*64+uint32_t(val);
        count+=6;
        if(count>=8) {count-=8;out.push_back(uint8_t(bits>>count));}
    }
    return out;
}
std::vector<uint32_t> gids(const Json& data,const std::string& compression,size_t count) {
    if(count>16*1024*1024) throw std::length_error("Excessive tile count");
    if(data.is_array()) {
        if(data.size()!=count) throw std::invalid_argument("Wrong number of tile IDs");
        return data.get<std::vector<uint32_t>>();
    }
    auto bytes=base64(data.get_ref<const std::string&>());
    if(!compression.empty()) {
        if(compression!="zlib") throw std::invalid_argument("Choose array, base64 or zlib compression in Tiled");
        LodePNGDecompressSettings config;
        lodepng_decompress_settings_init(&config);
        config.max_output_size=count*4;
        unsigned char* raw=nullptr;
        size_t size=0;
        auto err=lodepng_zlib_decompress(&raw,&size,bytes.data(),bytes.size(),&config);
        std::unique_ptr<unsigned char,decltype(&std::free)> owner(raw,&std::free);
        if(err || size!=count*4) throw std::invalid_argument("Invalid zlib tile data");
        bytes.assign(raw,raw+size);
    }
    if(bytes.size()!=count*4) throw std::invalid_argument("Wrong tile data size");
    std::vector<uint32_t> out(count);
    for(size_t i=0;i<bytes.size();++i) out[i/4]|=uint32_t(bytes[i])<<((i%4)*8);
    return out;
}
struct LayerState {
    Vec2 offset{},parallax{1,1};
    float opacity=1;
    bool visible=true;
};
struct TiledReader {
    TileWorld map;
    Size cell;
    std::map<uint32_t,int> first;
    void tileset(const Path& origin,const Json& ref) {
        auto file=origin;
        Json data=ref;
        if(ref.contains("source")) {
            file=relativeTo(file,ref.at("source"));
            data=readJson(file);
        }
        TileAtlas a;
        a.image=relativeTo(file,data.at("image"));
        a.cell={positive(data.at("tilewidth")),positive(data.at("tileheight"))};
        a.columns=positive(data.at("columns"));
        a.margin=data.value("margin",0);
        a.spacing=data.value("spacing",0);
        if(data.contains("tiles")) for(auto& tile:data.at("tiles"))
            a.properties[tile.at("id").get<int>()]=properties(tile);
        uint32_t start=ref.at("firstgid");
        if(!start || !first.emplace(start,int(map.atlases.size())).second)
            throw std::invalid_argument("Invalid firstgid");
        map.atlases.push_back(std::move(a));
    }
    Tile tile(uint32_t raw) const {
        uint32_t id=raw&0x0fffffffu;
        if(!id) return {};
        auto it=first.upper_bound(id);
        if(it==first.begin()) throw std::invalid_argument("No tileset for tile ID");
        --it;
        return {int(id-it->first),it->second,((raw>>31)&1u)|((raw>>29)&2u)|((raw>>27)&4u)};
    }
    void layers(const Json& list,LayerState parent={}) {
        for(auto& data:list) {
            auto state=parent;
            state.offset.x+=data.value("offsetx",0.f)+data.value("x",0.f)*cell.w;
            state.offset.y+=data.value("offsety",0.f)+data.value("y",0.f)*cell.h;
            state.parallax.x*=data.value("parallaxx",1.f);
            state.parallax.y*=data.value("parallaxy",1.f);
            state.opacity*=data.value("opacity",1.f);
            state.visible&=data.value("visible",true);
            auto type=data.at("type").get<std::string>();
            auto name=data.value("name","");
            if(type=="group") {layers(data.at("layers"),state);continue;}
            if(type=="objectgroup") {
                for(auto& object:data.at("objects")) {
                    MapObject o;
                    o.layer=name;
                    o.id=std::to_string(object.at("id").get<uint32_t>());
                    o.name=object.value("name","");
                    o.type=object.value("class",object.value("type",""));
                    o.position=state.offset+Vec2{object.value("x",0.f),object.value("y",0.f)};
                    o.size={object.value("width",0.f),object.value("height",0.f)};
                    o.rotation=object.value("rotation",0.f)*std::numbers::pi_v<float>/180;
                    o.properties=properties(object);
                    for(auto key:{"polygon","polyline"}) if(object.contains(key))
                        for(auto& v:object.at(key)) o.points.push_back({v.at("x"),v.at("y")});
                    map.objects.push_back(std::move(o));
                }
            } else if(type=="tilelayer") {
                TileLayer layer;
                layer.name=name;
                layer.cell=cell;
                layer.offset=state.offset;
                layer.parallax=state.parallax;
                layer.opacity=state.opacity;
                layer.visible=state.visible;
                layer.properties=properties(data);
                auto read=[&](const Json& pack,int startX,int startY) {
                    int w=positive(pack.at("width")),h=positive(pack.at("height"));
                    auto ids=gids(pack.at("data"),data.value("compression",""),size_t(w)*h);
                    for(size_t i=0;i<ids.size();++i) if(ids[i])
                        layer.tiles.set(coordinate(startX,int(i%w)),coordinate(startY,int(i/w)),tile(ids[i]));
                };
                if(data.contains("chunks")) {
                    for(auto& chunk:data.at("chunks")) read(chunk,chunk.at("x"),chunk.at("y"));
                } else read(data,0,0);
                map.layers.push_back(std::move(layer));
            } else if(type=="imagelayer")
                throw std::invalid_argument("Tiled image layers require separate background sprites");
        }
    }
};
} // namespace
TileWorld TileWorld::tiled(const Path& file) {
    auto data=readJson(file);
    if(data.value("orientation","orthogonal")!="orthogonal")
        throw std::invalid_argument("Only orthogonal Tiled maps are supported");
    TiledReader reader;
    reader.cell={positive(data.at("tilewidth")),positive(data.at("tileheight"))};
    for(auto& set:data.at("tilesets")) reader.tileset(file,set);
    reader.layers(data.at("layers"));
    return std::move(reader.map);
}
TileWorld TileWorld::ldtk(const Path& file) {
    auto data=readJson(file);
    TileWorld map;
    std::map<int,int> sets;
    for(auto& tileset:data.at("defs").at("tilesets")) {
        if(tileset.at("relPath").is_null()) continue;
        TileAtlas atlas;
        atlas.image=relativeTo(file,tileset.at("relPath"));
        int size=positive(tileset.at("tileGridSize"));
        atlas.cell={size,size};
        atlas.margin=tileset.value("padding",0);
        atlas.spacing=tileset.value("spacing",0);
        atlas.columns=positive(tileset.at("__cWid"));
        if(tileset.contains("customData")) for(auto& custom:tileset.at("customData"))
            atlas.properties[custom.at("tileId").get<int>()]=custom.at("data");
        sets[tileset.at("uid").get<int>()]=int(map.atlases.size());
        map.atlases.push_back(std::move(atlas));
    }
    auto levels=[&](const Json& list) {
        for(auto& ref:list) {
            Json external;
            if(ref.contains("externalRelPath") && !ref.at("externalRelPath").is_null())
                external=readJson(relativeTo(file,ref.at("externalRelPath")));
            auto& level=external.is_null()?ref:external;
            auto& layers=level.at("layerInstances");
            if(!layers.is_array()) throw std::invalid_argument("Missing LDtk level data");
            Vec2 origin{ref.value("worldX",0.f),ref.value("worldY",0.f)};
            for(auto it=layers.rbegin();it!=layers.rend();++it) {
                auto& info=*it;
                TileLayer layer;
                layer.name=info.at("__identifier").get<std::string>();
                layer.level=ref.at("identifier").get<std::string>();
                layer.opacity=info.value("__opacity",1.f);
                layer.visible=info.value("visible",true);
                layer.offset=origin+Vec2{info.value("__pxTotalOffsetX",0.f),info.value("__pxTotalOffsetY",0.f)};
                int size=positive(info.at("__gridSize"));
                layer.cell={size,size};
                if(info.contains("entityInstances")) for(auto& entity:info.at("entityInstances")) {
                    MapObject o;
                    o.layer=layer.name; o.level=layer.level;
                    o.type=entity.at("__identifier").get<std::string>();
                    o.id=entity.value("iid","");
                    o.name=o.type;
                    o.position=layer.offset+entity.at("px").get<Vec2>();
                    o.size={entity.value("width",0.f),entity.value("height",0.f)};
                    o.properties=properties(entity,true);
                    map.objects.push_back(std::move(o));
                }
                if(info.value("__type","")=="Entities") continue;
                if(info.contains("intGridCsv") && !info.at("intGridCsv").empty()) {
                    int w=positive(info.at("__cWid"));
                    int h=positive(info.at("__cHei"));
                    auto& grid=info.at("intGridCsv");
                    if(grid.size()!=size_t(w)*h) throw std::invalid_argument("Invalid IntGrid size");
                    for(size_t i=0;i<grid.size();++i) if(int terrain=grid[i].get<int>())
                        layer.tiles.set(int(i%w),int(i/w),Tile{.terrain=terrain});
                }
                for(auto key:{"autoLayerTiles","gridTiles"}) if(info.contains(key)) {
                    for(auto& tile:info.at(key)) {
                        int uid=info.at("__tilesetDefUid");
                        if(!sets.contains(uid)) throw std::invalid_argument("Missing external LDtk atlas");
                        int px=tile.at("px").at(0),py=tile.at("px").at(1);
                        int cx=px/size,cy=py/size;
                        auto cell=layer.tiles.at(cx,cy);
                        bool stacked=cell.index>=0 || px%size || py%size;
                        Tile t{tile.at("t"),sets.at(uid),tile.value("f",0u),cell.terrain,tile.value("a",1.f)};
                        if(stacked) layer.extra.push_back({{px,py},t});
                        else layer.tiles.set(cx,cy,t);
                    }
                }
                map.layers.push_back(std::move(layer));
            }
        }
    };
    if(data.contains("levels")) levels(data.at("levels"));
    if(data.contains("worlds")) for(auto& world:data.at("worlds")) levels(world.at("levels"));
    return map;
}
} // namespace px
