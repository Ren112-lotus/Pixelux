#include <pixelux/frame.hpp>
#include <pixelux/version.hpp>
#include <iostream>

int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--help-json") {
        std::cout<<R"({"tool":"Inspect","version":")" PIXELUX_VERSION
                   R"(","usage":"Inspect","options":["--help","--help-json"]})"<<'\n';
        return 0;
    }
    if(argc>1) {
        std::cout<<"Inspect [--help | --help-json]\nPrint the render stages for a sample frame.\n";
        return argc==2 && std::string_view(argv[1])=="--help"?0:1;
    }
    px::Frame frame;
    frame.begin({480,270},0);
    frame.emit(1,{256});
    frame.fx.lighting.sdfShadows=true;
    frame.overlay({960,540}).clear();
    auto pipeline=px::FramePipeline::compile(frame);
    for(auto step:pipeline.steps()) std::cout<<px::stageName(step.stage)<<'\n';
    return pipeline.contains(px::RenderStage::Particles)?0:1;
}
