#include "cli_help.hpp"
#include "starter_game.hpp"
#include <iostream>
#include <string_view>
using namespace px;

using starter::Starter;

int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "PixeluxStarter [--capture file.png]\n";
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    Starter game;
    Config config;
    config.title="Pixelux Starter";
    config.resolution={320,180};
    config.window={1280,720};
    if((argc==2 && !std::string_view(argv[1]).starts_with("--")) ||
       (argc==3 && std::string_view(argv[1])=="--capture")) {
        config.hidden=true;
        config.limitFrames=90;
        config.capture=argv[argc-1];
    } else if(argc!=1) {
        std::cerr<<usage;
        return 2;
    }
    return run(game,config);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n'; return 1;
}
