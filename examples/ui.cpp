#include "cli_help.hpp"
#include "ui_sample.hpp"
#include <iostream>

int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "PixeluxUI [--capture image.png] [--settings | --confirm] [--compact]\n";
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    satchel::Satchel demo;
    px::Config config;
    config.title="Pixelux " PIXELUX_VERSION "  /  UI";
    config.window={1280,720};
    config.integerScale=false;
    for(int i=1;i<argc;++i) {
        std::string_view arg=argv[i];
        if(arg=="--capture" && i+1<argc) {
            config.capture=argv[++i];config.hidden=true;config.limitFrames=3;
            demo.entrance.progress=1;demo.time=4;demo.forcedWidth=960;
        } else if(arg=="--settings") demo.settings=true;
        else if(arg=="--confirm") {
            demo.pending=0;demo.ui.openPopup(satchel::confirmBox,px::Popup::Modal);
        } else if(arg=="--compact") config.window={800,450};
        else throw std::invalid_argument(std::string(usage));
    }
    if(config.window.w==800) demo.forcedWidth=800;
    return px::run(demo,config);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
