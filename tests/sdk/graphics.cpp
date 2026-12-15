#include <pixelux/frame.hpp>
#ifdef PIXELUX_WITH_VULKAN
#error "Graphics planning should not depend on the Vulkan runtime"
#endif
int main() {
    px::Frame frame;frame.begin({32,18},0);
    frame.emit(42,{100});
    auto pipeline=px::FramePipeline::compile(frame);
    return pipeline.contains(px::RenderStage::Particles)?0:1;
}
