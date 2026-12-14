#pragma once
#include "exhibits.hpp"
#include <string>

namespace gallery {
namespace ui {
inline constexpr px::Rect all{22,92,172,40}, starsOnly{194,92,175,40};
inline constexpr px::Rect prevGroup{22,151,36,37}, groupMenu{61,151,269,37}, nextGroup{333,151,36,37};
inline constexpr px::Rect rows{16,203,358,40}, jumpBox{22,746,347,43};
inline constexpr int rowCount=13;
inline constexpr px::Rect pause{1159,56,48,48}, toggle{1217,56,119,48}, expand{1346,56,50,48};
inline constexpr px::Rect compareMode{912,692,182,39};
inline constexpr px::Rect autoAdvance{1037,56,112,48};
inline constexpr px::Rect prev{436,750,41,35}, next{482,750,41,35};
inline constexpr int groupBase=200;
enum Button { Nothing=0, All=-1, Stars=-2, PrevGroup=-3, NextGroup=-4, Menu=-5, Jump=-6,
              Pause=-7, Toggle=-8, Expand=-9, Prev=-10, Next=-11, Image=-12, Split=-13, Tour=-14 };
inline constexpr px::Rect row(int i) { return {rows.x,rows.y+rows.h*i,rows.w,rows.h-1}; }
inline bool contains(px::Rect r,px::Point p) {
    return p.x>=r.x && p.x<r.x+r.w && p.y>=r.y && p.y<r.y+r.h;
}
} // namespace ui

// All pointer / keyboard selection paths share this model, including embedded mode.
class Controls {
public:
    explicit Controls(Options start);
    Options options;
    std::vector<Id> list;
    int first=0,hover=0;
    bool menu=false,jumping=false,compare=false;
    std::string digits;
    bool on() const { return options.enabled && !compare; }
    int selected() const;
    int hit(px::Point p) const;
    bool hasGroup(int group) const;
    void filter(bool starred);
    void choose(Id id,bool center=false);
    void step(int delta);
    void category(int delta);
    // Returns true only when the user asks to leave the gallery.
    bool update(const px::Input& input,float dt);
private:
    float repeat_=0, wheel_=0, tourTime_=0;
    bool atStart_=true;
    bool dragging_=false;
    void rebuild();
    void goToGroup(int group);
    void click(int target);
    void cancel();
    void enterNumber();
    void reveal(bool center);
};

void drawPanel(px::Canvas& canvas,const Controls& state);

} // namespace gallery
