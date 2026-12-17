#pragma once
#include <compare>
#include <cstdint>
#include <string_view>

#ifndef PIXELUX_VERSION
#define PIXELUX_VERSION "1.1.0"
#endif

namespace px {
struct Version {
    uint16_t major=0,minor=0,patch=0;
    constexpr auto operator<=>(const Version&) const =default;
};
inline constexpr Version version{1,1,0};
inline constexpr Version minimumSourceVersion{1,0,0};
inline constexpr std::string_view versionString=PIXELUX_VERSION;
static_assert(versionString=="1.1.0","Pixelux headers and CMake target version disagree");

// Source compatibility applies after recompiling C++ code with this SDK.
// This is not a binary ABI check or a saved-data format number.
constexpr bool supportsSource(Version requested) noexcept {
    // Before 1.0 the development builds used a separate numbering sequence.
    return (minimumSourceVersion<=requested && requested<=version) ||
           (Version{12,0,0}<=requested && requested<=Version{15,0,0});
}
enum class Feature : uint32_t { Vulkan=1, Audio=2, Physics=4, Lua=8 };
struct BuildInfo {
    Version version;
    uint32_t features;
    constexpr bool has(Feature feature) const {return (features & uint32_t(feature))!=0;}
};
// Supplied by Pixelux::Pixelux. Queries the linked facade, not the local GPU.
[[nodiscard]] BuildInfo buildInfo() noexcept;
} // namespace px
