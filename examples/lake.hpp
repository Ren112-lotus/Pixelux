#pragma once
#include <pixelux/pixelux.hpp>
#include <memory>
namespace lake {
std::unique_ptr<px::Game> makeLake(float time=0,float at=211,int mode=0,bool rain=false,bool controls=false);
}
