#pragma once
#include <pixelux/timeline.hpp>
#include <memory>
#include <optional>

namespace px {
enum class Align { Start, Center, End };
struct Insets { int left=0, top=0, right=0, bottom=0; };
Rect inset(Rect area,Insets padding);
// Place a fixed size relative to a point on the parent. (0,0) and (1,1)
// are its top-left and bottom-right. The pivot is relative to the child.
Rect anchor(Rect parent,Size size,Vec2 point,Vec2 pivot={0,0},Point offset={});
// A responsive area bounded by two normalized points on the parent.
Rect stretch(Rect parent,Vec2 from={0,0},Vec2 to={1,1},Insets padding={});

struct Track {
    int minimum=0;
    float weight=1;
    int maximum=10000000;
    static Track fixed(int pixels) {return {pixels,0,pixels};}
};
class Layout {
public:
    enum class Axis { Row, Column };
    explicit Layout(Rect area,Axis flow=Axis::Column,int gap=4);
    Rect next(int extent);
    Rect remaining() const { return area_; }
    // Divide the remaining area without consuming it. Oversubscribed minima
    // shrink proportionally. A maximum stops growth and redistributes excess.
    std::vector<Rect> split(std::span<const Track> tracks) const;
    std::vector<Rect> split(std::initializer_list<Track> tracks) const {
        return split(std::span(tracks));
    }
private:
    Rect area_;
    Axis axis_;
    int gap_;
};
class Grid {
public:
    Grid(Rect area,int columns,int rows,Size gap={});
    static Grid responsive(Rect area,int items,int minCellWidth,Size gap={},int maxColumns=1024);
    Rect cell(int index,int spanX=1,int spanY=1) const;
    int columns() const { return columns_; }
    int rows() const { return rows_; }
private:
    Rect area_;
    int columns_,rows_;
    Size gap_;
};

// Source defaults to the entire image. Borders are measured in source pixels.
// Set tile to repeat the central strips instead of stretching them.
struct NineSlice {
    std::shared_ptr<const Sprite> image;
    Insets border{};
    Rect source{};
    bool tile=false;
    int scale=1;
    Color tint=rgb(0xffffff);
    explicit operator bool() const { return bool(image); }
    void draw(Canvas&,Rect dest,Rect clip={},float opacity=1) const;
};
struct UISkin {
    NineSlice normal,hover,pressed,focused,selected,disabled;
};
struct Theme {
    Color background=rgb(0x172031),hover=rgb(0x28465b),active=rgb(0x336d73);
    Color text=rgb(0xe7f6ff),accent=rgb(0x63e3bb),track=rgb(0x3c5368);
    int fontSize=15,padding=6;
    UISkin button;
    Color muted=rgb(0x8893a4),scrim=rgb(0x030616,160),tip=rgb(0x10162b,248);
    // Opt in to animated selection, press movement and a halo.
    float response=0,pulse=0;
    int lift=0,press=0,glow=0;
};
// Reversible time-based motion shared by opening and closing a UI group.
struct UIMotion {
    float duration=.2f;
    Vec2 offset{0,12};
    float scale=.96f;
    Ease curve=Ease::Smooth;
    float progress=0;
    void advance(bool visible,float dt);
    Rect bounds(Rect shown) const;
    float opacity() const;
    bool visible() const {return progress>0;}
};
enum class Transition { Fade, Slide, Wipe };
// Blend the previous screen onto the newly drawn canvas. Rescales on resize.
class ScreenTransition {
public:
    void start(const Canvas& previous,Transition type=Transition::Fade,float duration=.25f,
               Ease curve=Ease::Smooth);
    void advance(float dt);
    bool active() const { return !previous_.pixels.empty(); }
    void draw(Canvas& next) const;
    void finish() { previous_={}; }
private:
    Sprite previous_;
    Transition type_=Transition::Fade;
    Ease curve_=Ease::Smooth;
    float duration_=0,time_=0;
};
} // namespace px
