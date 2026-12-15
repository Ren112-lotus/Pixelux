#pragma once
#include <pixelux/pixelux.hpp>
#include <cstddef>

namespace px::gpu {
struct alignas(16) vec4 { float x,y,z,w; };
struct alignas(16) uvec4 { uint32_t x,y,z,w; };
struct GpuLight { vec4 position, tint, cone, shape; uvec4 options; };
struct GpuRipple { vec4 shape, wave; };
struct GpuWater { vec4 bounds,motion,params,values; uvec4 colors,grid; };
struct GpuPanel { vec4 panel,panelEffects,panelTint,panelGlow,panelShape; };
static_assert(sizeof(GpuPanel)==80 && Frame::maxOverlayEffects==16);
struct alignas(16) Settings {
#include "../shaders/layout.inc"
};
static_assert(sizeof(GpuLight)==80 && sizeof(GpuRipple)==32);
static_assert(sizeof(Settings)<=16384 && sizeof(Settings)%16==0);
static_assert(Frame::maxLights==96 && Frame::maxRipples==16);
static_assert(sizeof(GpuWater)==96 && Frame::maxWaterRegions==16);

struct Params {
    int32_t w,h,lights,water;
    float time,bloom,vignette,exposure;
    uint32_t tint,shine;
    float opacity,amplitude,shineX;
    int32_t pass,srgb,linear;
};
static_assert(sizeof(Params)==64 && offsetof(Params,srgb)==56);

struct SettingsUpload {
    Settings data{};
    std::vector<uint32_t> worldData, colorData;
    void prepare(const Frame& frame,float dt,bool reset,bool hasHistory);
};
} // namespace px::gpu
