#pragma once
#include <pixelux/canvas.hpp>
#include <string_view>
namespace gallery::ui {
enum class Face { Body, Bold, Mono, Code };
enum class Align { Left, Center, Right };
std::string_view localized(std::string_view japanese,std::string_view english);
// The game itself is always rendered by Pixelux. Native text is rasterized to a
// transparent sprite once per UI change and composited in the high-res layer.
int text(px::Canvas&,int x,int centerY,std::string_view label,int size,px::Color tint,
         Face face=Face::Body,Align align=Align::Left,int maxWidth=1440);
} // namespace gallery::ui
