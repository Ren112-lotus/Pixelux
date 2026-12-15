#include <pixelux/version.hpp>

namespace px {
BuildInfo buildInfo() noexcept {
    uint32_t features=0;
#ifdef PIXELUX_WITH_VULKAN
    features|=uint32_t(Feature::Vulkan);
#endif
#ifdef PIXELUX_WITH_AUDIO
    features|=uint32_t(Feature::Audio);
#endif
#ifdef PIXELUX_WITH_PHYSICS
    features|=uint32_t(Feature::Physics);
#endif
#ifdef PIXELUX_WITH_LUA
    features|=uint32_t(Feature::Lua);
#endif
    return {version,features};
}
} // namespace px
