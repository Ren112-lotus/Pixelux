#include <pixelux/pipeline.hpp>

namespace px {
std::string_view stageName(RenderStage stage) noexcept {
    static constexpr std::string_view names[]{"Upload","Sprites","Particles","DistanceField",
        "Lighting","Indirect","Radiance","Exposure","Gaussian","Lens","Warp","Sort",
        "Custom","Grade","History","Composite","Present"};
    static_assert(std::size(names)==renderStageCount);
    return stage<RenderStage::Count?names[unsigned(stage)]:"Unknown";
}
} // namespace px
