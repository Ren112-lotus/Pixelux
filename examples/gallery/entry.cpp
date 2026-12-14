#include "exhibits.hpp"
#include <charconv>
#include <iostream>
#include <iomanip>
#include <stdexcept>

namespace gallery {
namespace {
int integer(std::string_view value) {
    int n=0;
    auto end=value.data()+value.size();
    auto [p,err]=std::from_chars(value.data(),end,n);
    if(p!=end || err!=std::errc()) throw std::invalid_argument("Expected an integer");
    return n;
}
float seconds(std::string_view value) {
    float t=0;
    auto end=value.data()+value.size();
    auto [p,err]=std::from_chars(value.data(),end,t);
    if(p!=end || err!=std::errc() || !std::isfinite(t) || t<0 || t>86400)
        throw std::invalid_argument("Time must be 0-86400 seconds");
    return t;
}
}
int launch(int argc,char** argv) {
    Options o;
    px::Config config;
    config.title="Pixelux  /  Effect Gallery  /  Space: On-Off   F: Stars   Tab: Panel";
    config.integerScale=false;
    config.resolution=stage;
    config.window=dashboard;
    bool list=false,idGiven=false;
    for(int i=1;i<argc;++i) {
        std::string arg=argv[i];
        auto next=[&]()->std::string_view {
            if(++i>=argc) throw std::invalid_argument("Missing value for "+arg);
            return argv[i];
        };
        if(arg=="--id") {
            int n=integer(next());
            if(!valid(n)) throw std::invalid_argument("Expected --id between 1 and 154");
            o.feature=Id(n);idGiven=true;
        } else if(arg=="--time") o.time=seconds(next());
        else if(arg=="--capture") config.capture=next();
        else if(arg=="--frames") {
            config.limitFrames=integer(next());
            if(config.limitFrames<=0) throw std::invalid_argument("Expected a positive frame count");
        } else if(arg=="--starred") o.starred=true;
        else if(arg=="--clean") o.panel=false;
        else if(arg=="--split") o.split=true;
        else if(arg=="--tour") o.tour=true;
        else if(arg=="--off") o.enabled=false;
        else if(arg=="--paused") o.paused=true;
        else if(arg=="--hidden") config.hidden=true;
        else if(arg=="--list") list=true;
        else if(arg=="--help") {
            std::cout<<"PixeluxGallery [--id 1..154] [--starred] [--off] [--clean] [--paused] [--tour]\n"
                         "               [--time seconds] [--capture file.png] [--frames N] [--hidden] [--list] [--split]\n"
                         "Arrows: select, PgUp/PgDn: group, F: starred, T: tour, 1-154+Enter: go to ID.\n"
                         "Space: on/off, B: hold for original, C: draggable split, P: pause, Tab: panel, F12: PNG.\n";
            return 0;
        } else throw std::invalid_argument("Unknown option "+arg);
    }
    if(list) {
        for(const auto& entry:catalog) if(!o.starred || entry.star)
            std::cout<<std::setw(3)<<std::setfill('0')<<int(entry.id)
                     <<(entry.star?" * ":"   ")<<entry.name<<"   "<<entry.api<<'\n';
        return 0;
    }
    if(o.starred && !idGiven) o.feature=Id::PixelPerfectRendering;
    if(o.starred && !item(o.feature).star) throw std::invalid_argument("--id is not in the starred list");
    if(!config.capture.empty()) {
        config.hidden=true;
        if(!config.limitFrames) {
            o.paused=true;
            config.limitFrames=historyFrames(o.feature);
        }
    }
    if(config.hidden && !config.limitFrames)
        throw std::invalid_argument("--hidden requires --frames or --capture");
    auto game=create(o);
    return px::run(*game,config);
}
} // namespace gallery
