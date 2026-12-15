#include <pixelux/frame.hpp>
#include <iostream>

int main() {
    px::Frame frame;
    frame.begin({480,270},0);
    frame.emit(1,{256});
    frame.fx.lighting.sdfShadows=true;
    frame.overlay({960,540}).clear();
    auto pipeline=px::FramePipeline::compile(frame);
    for(auto step:pipeline.steps()) std::cout<<px::stageName(step.stage)<<'\n';
    return pipeline.contains(px::RenderStage::Particles)?0:1;
}
