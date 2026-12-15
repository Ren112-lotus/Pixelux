#include "gpu_batch.hpp"

namespace px::gpu {
bool BatchUpload::prepare(const Frame& frame,Settings& u) {
    const auto& sprites=frame.sprites;
    items.clear();
    hasSurfaces=false;
    // Registration alone must not mark a new atlas as uploaded. Preserve
    // the resident atlas until a non-empty batch actually submits it.
    if(!sprites.size()) return false;
    auto source=sprites.images();
    auto maps=sprites.materials();
    bool changed=!std::equal(textures.begin(),textures.end(),source.begin(),source.end()) ||
                 !std::equal(materials.begin(),materials.end(),maps.begin(),maps.end());
    if(changed) {
        texels=0;
        origins.clear();
        for(auto& image:source) {
            origins.push_back(uint32_t(texels));
            texels+=image->pixels.size()*(maps[origins.size()-1]?6:1);
            if(texels>UINT32_MAX/sizeof(Color)) throw std::length_error("Combined sprite atlas exceeds 4 GiB");
        }
        textures.assign(source.begin(),source.end());
        materials.assign(maps.begin(),maps.end());
    }
    items.reserve(sprites.size());
    for(auto& item:sprites.instances()) {
        auto& m=item.pose;
        auto r=item.source;
        uint32_t width=uint32_t(textures[item.texture]->w);
        bool mapped=bool(materials[item.texture]);
        if(mapped && (materials[item.texture]->base.material || materials[item.texture]->material)) u.diagnostics.y=1;
        hasSurfaces|=mapped;
        uint32_t start=origins[item.texture]+(r.x+uint32_t(r.y)*width)*(mapped?6u:1u);
        bool top=frame.hasWater() && items.size()>=frame.backgroundSprites();
        items.push_back({{m.x.x,m.x.y,m.y.x,m.y.y},
                         {m.origin.x,m.origin.y,float(r.w),float(r.h)},
                         {start,width,item.tint,uint32_t(item.blend)|(top?256u:0u)|(mapped?512u:0u)}});
    }
    uint32_t n=uint32_t(items.size()),groups=(n+31)/32,high=(groups+31)/32;
    u.binning={1+high+groups,high,u.scene.x,0};
    if(hasSurfaces) u.scene.x=1;
    // Bitsets are exact, with no overlap limit per tile. Larger scenes
    // trade coarser culling for a fixed 64 MiB scratch budget.
    for(uint32_t edge=16;;edge*=2) {
        auto w=(frame.canvas.width()+edge-1)/edge,h=(frame.canvas.height()+edge-1)/edge;
        u.batch={n,edge,w,h};
        binWords=4+size_t(w)*h*(1+u.binning.x);
        if(binWords<=16*1024*1024) break;
    }
    return changed;
}
void BatchUpload::copyAtlas(Color* dst) const {
    SurfaceMap map;
    for(size_t i=0;i<textures.size();++i) {
        auto& sprite=*textures[i];
        if(!materials[i]) {
            dst=std::copy(sprite.pixels.begin(),sprite.pixels.end(),dst);
            continue;
        }
        auto& material=*materials[i];
        map.reset({sprite.w,sprite.h});
        material.stamp(map,{0,0,sprite.w,sprite.h});
        auto mask=material.mask.get();
        for(size_t n=0;n<sprite.pixels.size();++n) {
            *dst++=sprite.pixels[n];
            auto& packed=map.pixels()[n];
            dst=std::copy(packed.begin(),packed.end(),dst);
            size_t x=n%sprite.w,y=n/sprite.w;
            uint32_t coverage=mask?mask->pixels[(y*mask->h/sprite.h)*mask->w+x*mask->w/sprite.w]>>24:255u;
            *dst++=coverage|(map.materialID(n)<<8);
        }
    }
}
} // namespace px::gpu
