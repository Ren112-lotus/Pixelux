#include <pixelux/ui_controls.hpp>
#ifdef PIXELUX_WITH_VULKAN
#error "UI should not depend on the Vulkan runtime"
#endif
int main() {
    px::Layout layout({0,0,240,100},px::Layout::Axis::Row,0);
    auto columns=layout.split({px::Track::fixed(40),px::Track{}});
    return columns.at(1).w==200?0:1;
}
