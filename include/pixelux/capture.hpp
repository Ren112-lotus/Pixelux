#pragma once
#include <pixelux/application.hpp>

namespace px {
// Pixelux::Runtime. Creates its own hidden GLFW/Vulkan context on the first
// request. Use on the main thread in an Agent process, outside px::run.
std::function<Sprite(Game&,const Context&)> vulkanCapture();
} // namespace px
