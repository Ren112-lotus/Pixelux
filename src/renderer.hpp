#pragma once
#include <pixelux/pixelux.hpp>
#include <memory>
struct GLFWwindow;
namespace px {
class Renderer {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit Renderer(GLFWwindow* window);
    ~Renderer();
    bool present(const Frame&, bool integerScale, bool pixelPerfect, const std::filesystem::path& capture,
                 const Readback& readback,FrameStats* stats=nullptr);
    const char* gpu() const;
    DeviceInfo deviceInfo() const;
};
} // namespace px
