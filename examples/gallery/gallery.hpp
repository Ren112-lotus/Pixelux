#pragma once
#include "catalogue.hpp"
#include <pixelux/pixelux.hpp>
#include <memory>

namespace gallery {
struct Options {
    Id feature=Id::WaterReflection;
    float time=.8f;
    bool enabled=true;
    bool panel=true;
    bool starred=false;
    bool paused=false;
    bool split=false;
    float divider=.5f;
    bool tour=false;
};
std::unique_ptr<px::Game> create(Options options={});
std::unique_ptr<px::Game> withGallery(std::unique_ptr<px::Game> original);
int launch(int argc,char** argv);
} // namespace gallery
