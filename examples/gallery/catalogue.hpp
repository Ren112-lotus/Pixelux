#pragma once
#include <array>
#include <string_view>
namespace gallery {
enum class Id : int {
#define PX_EFFECT(symbol, number, group, star, english, japanese, api, tip) symbol=number,
#include "catalogue.inc"
#undef PX_EFFECT
};
struct Item {
    Id id;
    int group;
    bool star;
    std::string_view name, japanese, api, tip;
};
inline constexpr Item catalog[]={
#define PX_EFFECT(symbol, number, group, star, english, japanese, api, tip) {Id::symbol,group,star,english,japanese,api,tip},
#include "catalogue.inc"
#undef PX_EFFECT
};
struct Group { std::string_view name,japanese; };
inline constexpr Group groups[]={
    {"Rendering","基本レンダリング"},{"Lighting","光と影"},{"Atmosphere","空間・環境"},
    {"Materials","水面・素材"},{"Particles","粒子・VFX"},{"Optics","光学・レンズ"},
    {"Color","色彩・階調"},{"Pixel art","ピクセルアート"},{"Retro","レトロ表示"},{"Special","特殊効果"}
};
constexpr int count=int(std::size(catalog));
constexpr int groupCount=int(std::size(groups));
constexpr int stars=[] { int n=0; for(auto& item:catalog) n+=item.star;return n; }();
constexpr bool valid(int number) {return number>=1 && number<=count;}
constexpr const Item& item(Id id) {return catalog[int(id)-1];}
static_assert(count==154 && stars==19 && [] {
    for(int i=0;i<count;++i)
        if(int(catalog[i].id)!=i+1 || catalog[i].group<0 || catalog[i].group>=groupCount ||
           catalog[i].tip.empty() || catalog[i].api.empty()) return false;
    return true;
}());
} // namespace gallery
