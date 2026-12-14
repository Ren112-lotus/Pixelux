#pragma once
#include <pixelux/pixelux.hpp>
#include <limits>
#include <string_view>

namespace px {
enum class Align { Start, Center, End };
struct TextStyle {
    int size=16;
    Color color=rgb(0xffffff);
    int outline=0;
    Color edge=rgb(0x0f1423);
    int wrap=0,leading=0,spacing=0;
    Align align=Align::Start;
    size_t reveal=std::numeric_limits<size_t>::max();
    bool crisp=false;
};
struct TextMetrics { int width=0,height=0;size_t characters=0; };
std::u32string decodeUtf8(std::string_view text);
std::string encodeUtf8(std::u32string_view text);

class Font {
    struct Impl;
    std::shared_ptr<Impl> p_;
public:
    // Trusted TTF/OTF/TTC assets only. The glyph cache belongs to the rendering thread.
    explicit Font(const std::filesystem::path& path,int face=0);
    static Font system(); // tries Japanese then Latin fonts, throws if unavailable
    bool supports(char32_t codepoint) const;
    TextMetrics measure(std::string_view text,TextStyle style={}) const;
    // Top-left pixel of the layout box. A zero clip extent means the entire canvas.
    TextMetrics draw(Canvas&,Point top,std::string_view text,TextStyle style={},Rect clip={}) const;
    TextMetrics ruby(Canvas&,Point top,std::string_view base,std::string_view reading,
                     TextStyle style={},Rect clip={}) const;
    void clearCache();
};

struct Theme {
    Color background=rgb(0x172031),hover=rgb(0x28465b),active=rgb(0x336d73);
    Color text=rgb(0xe7f6ff),accent=rgb(0x63e3bb),track=rgb(0x3c5368);
    int fontSize=15,padding=6;
};
class Layout {
public:
    enum class Axis { Row, Column };
    explicit Layout(Rect area,Axis flow=Axis::Column,int gap=4);
    Rect next(int extent);
    Rect remaining() const { return area_; }
private:
    Rect area_;
    Axis axis_;
    int gap_;
};

// Immediate-mode UI. Use stable, unique, nonzero IDs. Call begin()/end()
// per drawn frame with the input from the most recent update. begin() can
// use an explicit viewport for high-resolution or letterboxed HUDs.
class UI {
public:
    using Id=uint64_t;
    explicit UI(Font font):font_(std::move(font)) {}
    Theme theme;
    void begin(Canvas&,const Input&,Rect viewport={});
    void end();
    void panel(Rect,Color);
    void label(Rect,std::string_view,Align=Align::Start);
    bool button(Id,Rect,std::string_view);
    bool checkbox(Id,Rect,std::string_view,bool& value);
    bool slider(Id,Rect,float& value,float low=0,float high=1,float step=0);
    bool field(Id,Rect,std::string& utf8,size_t maxLength=128);
    // Returns the scrolled content rectangle and pushes a clip region.
    Rect scroll(Rect viewport,float& offset,int contentHeight);
    void popClip();
    void focus(Id id) { focus_=id; }
    Id focused() const {return focus_;}
    bool capturesMouse() const {return hot_ || active_;}
    bool editing() const {return editing_;}
private:
    Font font_;
    Canvas* dest_=nullptr;
    Point pointer_{};
    Input in_{};
    bool inside_=false,editing_=false;
    Id focus_=0,hot_=0,active_=0;
    std::vector<Id> order_;
    std::vector<Rect> clips_;
    Rect clip() const;
    bool hit(Rect) const;
    bool widget(Id,Rect);
    bool confirm(Id) const;
    void fill(Rect,Color);
    void box(Id,Rect);
};

} // namespace px
