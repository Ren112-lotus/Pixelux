#include <pixelux/runtime.hpp>
int main() {
    auto build=px::buildInfo();
    if(build.version!=px::version) return 1;
#ifdef PIXELUX_WITH_VULKAN
    return build.has(px::Feature::Vulkan)?0:2;
#else
    return build.features==0?0:3;
#endif
}
