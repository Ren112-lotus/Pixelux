#pragma once
#include "../gpu_settings.hpp"
#include <volk.h>
#include <stdexcept>

namespace px::vk {
inline void check(VkResult result, const char* op) {
    if (result!=VK_SUCCESS)
        throw std::runtime_error(std::string(op)+" (VkResult "+std::to_string(result)+")");
}
#define VK_TRY(expr) check((expr), #expr)
using gpu::Params;
enum Pass { ScenePass, Cull, Raster, SurfaceRaster, Sparks, Bounce=Sparks+Frame::maxEmitters+1, Meter, GaussianX, GaussianY, Lens, Warp, Sort, Grade, CompositeUI,
            FieldFirst, CascadeFirst=FieldFirst+16, GraphFirst=CascadeFirst+7,
            DisplayPass=GraphFirst+RenderPlan::capacity, PassCount };
enum Role { Empty, Controls, Layers, Materials, WorldData, Table, EmitterData, State, Accum=State+Frame::maxEmitters+1, HdrA, HdrB,
            History, Ldr, HighDpi, Final, Instances, Residents, Bins, Atlas, RasterImage, BinStats,
            LitMaterials, SceneField, SeedA, SeedB, RadA, RadB, Transient, BufferCount=Transient+RenderPlan::capacity };
constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
constexpr uint32_t queryCount=7;
struct Owner {
    Owner()=default;
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
};
} // namespace px::vk
