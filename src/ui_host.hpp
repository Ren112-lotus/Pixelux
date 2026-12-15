#pragma once
#include <pixelux/application.hpp>
struct GLFWwindow;
namespace px {
// Owned by run(), destroyed before the window. Copies of Input can outlive it.
struct UIHost {
    GLFWwindow* window;
    Context& context;
    bool editing=false;
    ~UIHost();
};
std::shared_ptr<UIHost> connectUI(GLFWwindow*,Context&);
} // namespace px
