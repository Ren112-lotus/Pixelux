#include "lake.hpp"
#include "gallery/gallery.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

int main(int argc,char** argv) try {
    using namespace px;
#ifdef _WIN32
    // Keep the console for CLI launches, detach a private console on double click.
    DWORD pid;
    if (argc==1 && GetConsoleProcessList(&pid,1)==1) FreeConsole();
#endif
    if(argc>1 && std::string_view(argv[1])=="--gallery") return gallery::launch(argc-1,argv+1);
    Config c;
    c.title="Pixelux  /  Lumen Lake  /  F1 Help   F3 Effects";
    float time=0,at=211;
    int mode=0;
    bool rain=false,help=false;
    for (int i=1;i<argc;i++) {
        std::string arg=argv[i];
        auto next=[&]()->std::string{
            if(++i>=argc) throw std::runtime_error("Missing value for "+arg);
            return argv[i];
        };
        if (arg=="--capture") c.capture=next();
        else if(arg=="--frames") c.limitFrames=std::stoi(next());
        else if(arg=="--time") time=std::stof(next());
        else if(arg=="--at") at=std::clamp(std::stof(next()),183.f,870.f);
        else if(arg=="--rain") rain=true;
        else if(arg=="--controls") help=true;
        else if(arg=="--fit") c.integerScale=false;
        else if(arg=="--hidden") c.hidden=true;
        else if(arg=="--scene") {
            auto phase=next();
            if(phase=="night") mode=0;
            else if(phase=="sunset") mode=1;
            else if(phase=="dawn") mode=2;
            else throw std::runtime_error("Use night, sunset or dawn");
        } else if(arg=="--resolution" || arg=="--window") {
            auto text=next(); auto x=text.find('x');
            if(x==std::string::npos) throw std::runtime_error("Size must be WIDTHxHEIGHT");
            Size size{std::stoi(text.substr(0,x)),std::stoi(text.substr(x+1))};
            if(arg=="--window") c.window=size;
            else c.resolution=size;
        } else if(arg=="--help") {
            std::cout<<"LumenLake [--resolution WxH] [--window WxH] [--fit] [--scene night|sunset|dawn]\n"
                        "          [--rain] [--at X] [--time SECONDS] [--controls] [--capture file.png]\n"
                        "          [--hidden] [--frames N]\n"
                        "LumenLake --gallery [--help]  (or press F3 while playing)\n";
            return 0;
        } else throw std::runtime_error("Unknown argument "+arg);
    }
    if (!c.capture.empty()) { c.hidden=true; if (!c.limitFrames) c.limitFrames=1; }
    if (!validResolution(c.resolution) || c.resolution.w<120 || c.resolution.h<68 ||
        c.limitFrames<0 || c.window.w<1 || c.window.h<1 || (c.hidden && !c.limitFrames)
        || !std::isfinite(time) || !std::isfinite(at) || time<0 || time>86400)
        throw std::runtime_error("Invalid parameters. Use --help for options.");
    auto game=gallery::withGallery(lake::makeLake(time,at,mode,rain,help));
    return run(*game,c);
} catch (const std::exception& e) {
    std::cerr<<"Lumen Lake: "<<e.what()<<'\n';
#ifdef _WIN32
    if (argc==1) MessageBoxA(nullptr,e.what(),"Pixelux",MB_ICONERROR);
#endif
    return 1;
}
