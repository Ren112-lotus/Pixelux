#include <pixelux/application.hpp>
#ifdef PIXELUX_WITH_VULKAN
#error "Core should not depend on the Vulkan runtime"
#endif
int main() {
    px::FixedClock clock;
    clock.prime();
    px::Context ctx{};
    ctx.setResolution(48,27);
    px::Canvas c(ctx.resolution);
    c.clear(px::rgb(0x102030));
    auto image=c.snapshot();
    c.subpixel(image,{.2f,.3f});
    return clock.consume() && image.w==48?0:1;
}
