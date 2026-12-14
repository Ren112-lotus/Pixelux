#pragma once
#include <pixelux/ui_design.hpp>
#include <limits>
#include <string_view>

namespace px {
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

enum class TextEffect { None, Wave, Shake, Pulse };
struct Ink {
    std::optional<Color> color;
    TextEffect effect=TextEffect::None;
    float amplitude=2, speed=5;
};
struct GlyphPose {
    Point offset{};
    Color color=rgb(0xffffff);
};
// Rich text is data. Build it once, then change time/reveal during draw.
class RichText {
public:
    struct Span {
        std::string text;
        std::shared_ptr<const Sprite> icon;
        Size size{};
        Ink ink;
    };
    RichText& text(std::string_view utf8,Ink ink={});
    RichText& icon(std::shared_ptr<const Sprite>,Size size={},Ink ink={});
    std::span<const Span> spans() const {return spans_;}
    std::function<void(size_t index,float seconds,GlyphPose&)> animate;
    using IconResolver=std::function<std::shared_ptr<const Sprite>(std::string_view)>;
    // [color=#RRGGBB], [wave], [shake], [pulse], [icon=name], [br] and [[.
    static RichText parse(std::string_view markup,const IconResolver& resolve={});
private:
    std::vector<Span> spans_;
};

class Font {
    struct Impl;
    std::shared_ptr<Impl> p_;
    std::vector<std::shared_ptr<Impl>> fallback_;
public:
    // Trusted TTF/OTF/TTC assets only. The glyph cache belongs to the rendering thread.
    explicit Font(const std::filesystem::path& path,int face=0);
    static Font system(); // tries Japanese then Latin fonts, throws if unavailable
    bool supports(char32_t codepoint) const;
    void fallback(const Font& face);
    TextMetrics measure(std::string_view text,TextStyle style={}) const;
    // Top-left pixel of the layout box. A zero clip extent means the entire canvas.
    TextMetrics draw(Canvas&,Point top,std::string_view text,TextStyle style={},Rect clip={}) const;
    TextMetrics ruby(Canvas&,Point top,std::string_view base,std::string_view reading,
                     TextStyle style={},Rect clip={}) const;
    TextMetrics measureRich(const RichText&,TextStyle={}) const;
    TextMetrics drawRich(Canvas&,Point,const RichText&,TextStyle={},float seconds=0,Rect clip={}) const;
    // Single line caret positions for a UTF-8 field, including the end.
    std::vector<int> carets(std::string_view text,int size) const;
    void clearCache();
};

} // namespace px
