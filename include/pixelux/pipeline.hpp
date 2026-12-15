#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace px {
class Frame;
// Stable, backend-independent order identifiers. A stage can issue multiple
// compute dispatches (e.g. radiance cascades) or none (a cached field).
enum class RenderStage : uint8_t {
    Upload, Sprites, Particles, DistanceField, Lighting, Indirect, Radiance,
    Exposure, Gaussian, Lens, Warp, Sort, Custom, Grade, History, Composite, Present, Count
};
inline constexpr unsigned renderStageCount=unsigned(RenderStage::Count);
inline constexpr unsigned renderStageStride=32; // fixed high half for the secondary view
std::string_view stageName(RenderStage stage) noexcept;

struct RenderStep {
    RenderStage stage{};
    bool secondary=false;
    uint64_t dependencies=0;
    constexpr uint64_t bit() const {
        if(stage>=RenderStage::Count) return 0;
        return uint64_t(1)<<(unsigned(stage)+(secondary?renderStageStride:0));
    }
};
// A value snapshot. The renderer runs this same schedule on each frame.
// Inspect it in headless tools without creating a Vulkan device or window.
class FramePipeline {
public:
    static FramePipeline compile(const Frame&);
    std::span<const RenderStep> steps() const {return {steps_.data(),size_};}
    bool contains(RenderStage stage,bool secondary=false) const {
        return stage<RenderStage::Count && (mask_ & RenderStep{stage,secondary}.bit());
    }
private:
    static_assert(renderStageCount<=renderStageStride);
    std::array<RenderStep,2*renderStageCount> steps_{};
    unsigned size_=0;
    uint64_t mask_=0;
};
} // namespace px
