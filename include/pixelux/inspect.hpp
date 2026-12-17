#pragma once
#include <pixelux/canvas.hpp>
#include <pixelux/data.hpp>
#include <span>
#include <string>
#include <vector>

namespace px {
// Pictures for development: shapes over a capture, comparisons and sheets.
// None of this may feed back into the simulation.

// Outlines in capture pixels, x to the right and y down. A whole number is
// the left or top edge of that pixel. Shapes keep their order.
class DebugDraw {
public:
    enum class Kind {Box,Line,Arrow,Point};
    struct Shape {
        Kind kind;
        std::string layer,label;
        Vec2 a,b; // box corners, line ends, or the point in a
        Color color;
    };
    void box(std::string_view layer,Vec2 min,Vec2 max,Color color,std::string_view label={});
    void line(std::string_view layer,Vec2 from,Vec2 to,Color color,std::string_view label={});
    void arrow(std::string_view layer,Vec2 from,Vec2 to,Color color,std::string_view label={});
    void point(std::string_view layer,Vec2 at,Color color,std::string_view label={});
    const std::vector<Shape>& shapes() const {return shapes_;}
    bool empty() const {return shapes_.empty();}
    // In order of first use.
    std::vector<std::string> layers() const;
    // [{"layer","kind","a":[x,y],"b":[x,y],"label","color":"#rrggbb"}]. An empty list selects every layer.
    Json json(const std::vector<std::string>& only={}) const;
    // Lines over a copy enlarged `scale` times without filtering. They stay
    // thinner than one enlarged pixel, so the drawing underneath stays
    // readable. The legend names each layer.
    Sprite render(const Sprite& base,int scale=1,const std::vector<std::string>& only={},bool legend=true) const;
    // The same shapes at 1:1, for example into Frame::overlay in a window.
    void paint(Canvas& target,const std::vector<std::string>& only={},bool legend=true) const;
private:
    std::vector<Shape> shapes_;
    void add(Kind,std::string_view layer,Vec2 a,Vec2 b,Color,std::string_view label);
};

// A to Z, 0 to 9 and - . _ : / + in a 3x5 cell, upper case only.
// Returns the width in pixels. A dark backing keeps it readable.
int tinyText(Sprite& target,Point at,std::string_view text,Color color,int scale=1,bool backing=true);

struct ImageDiff {
    Size a{},b{};
    // Pixels, with both pictures placed at the top left. total is the area
    // that either covers. A pixel that only one covers counts as different,
    // whatever the tolerance.
    size_t different=0,total=0;
    Rect box{};                 // bounds of the pixels that differ
    int maxDelta=0;             // largest difference in one channel
    bool same() const {return a==b && !different;}
};
// Channels that differ by `tolerance` or less count as equal.
ImageDiff compareImages(const Sprite& a,const Sprite& b,int tolerance=0);
void to_json(Json&,const ImageDiff&);
// The second image dimmed to grey, with each differing pixel in magenta.
// With panels the first and second image are placed to its left. Where
// neither image reaches, every panel stays dark.
Sprite diffImage(const Sprite& a,const Sprite& b,int tolerance=0,bool panels=true);
// The size of the sheet below. Throws std::length_error past 2^27 pixels,
// so a caller can refuse before it makes the cells.
Size contactSheetSize(Size cell,int count,int columns=0);
// Equal cells in reading order, each with its caption in the top left corner.
Sprite contactSheet(std::span<const Sprite> cells,std::span<const std::string> captions={},int columns=0);
} // namespace px
