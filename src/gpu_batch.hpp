#pragma once
#include "gpu_settings.hpp"

namespace px::gpu {
struct GpuInstance {
    vec4 basis,rect;
    uvec4 tex;
};
static_assert(sizeof(GpuInstance)==48);

struct BatchUpload {
    std::vector<GpuInstance> items;
    std::vector<std::shared_ptr<const Sprite>> textures;
    std::vector<std::shared_ptr<const Material2D>> materials;
    bool hasSurfaces=false;
    std::vector<uint32_t> origins;
    size_t texels=0,binWords=0;
    bool prepare(const Frame&,Settings& settings); // returns true for an atlas change
    void copyAtlas(Color* dst) const;
};
} // namespace px::gpu
