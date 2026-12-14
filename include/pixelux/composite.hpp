#pragma once
#include <pixelux/canvas.hpp>
#include <functional>

namespace px {
using RenderTexture=Canvas;
enum class Blend { Normal, Add, Subtract, Multiply, Screen, Overlay, Difference, Replace };
enum class Compare { Always, Equal, NotEqual, Less, Greater, Never };
enum class StencilOp { Keep, Replace, Increment, Decrement, Invert, Zero };

// CPU-side 8-bit stencil for the drawing canvas. Test and write masks are independent.
struct StencilState {
    uint8_t reference=1, readMask=255, writeMask=255;
    Compare compare=Compare::Equal;
    StencilOp pass=StencilOp::Keep, fail=StencilOp::Keep;
};
class Stencil {
public:
    explicit Stencil(Size size);
    void clear(uint8_t value=0);
    uint8_t at(int x,int y) const;
    bool test(int x,int y,const StencilState& state);
    void stamp(const Sprite& sprite,Point origin,uint8_t value,uint8_t threshold=1);
    void rect(Rect region,uint8_t value);
private:
    Size size_;
    std::vector<uint8_t> values_;
};
struct Composite {
    Blend blend=Blend::Normal;
    float opacity=1;
    const Sprite* mask=nullptr;
    Point maskOrigin{};
    Stencil* stencil=nullptr;
    StencilState state{};
    std::function<Color(Color source,Color dest)> custom; // returns the mixed RGB, source alpha is retained
};
struct Layer {
    RenderTexture image;
    Composite style;
    Point position{};
    bool visible=true;
};

void composite(Canvas& dest,const Canvas& source,Point at={},const Composite& options={});
void composite(Canvas& dest,const Sprite& source,Point at={},const Composite& options={});
void decal(Canvas& dest,const Sprite& source,Rect area,const Composite& options={});
Color blend(Color source, Color dest, Blend mode);
float noise(Vec2 point,uint32_t seed=0);

struct SpriteStyle {
    float time=0;
    float dissolve=0, edgeWidth=.055f;
    Color edgeColor=rgb(0xff9844);
    float hologram=0;
    Color hologramColor=rgb(0x6fefff);
    int outline=0;
    Color outlineColor=rgb(0x0c1029);
    float rim=0, innerGlow=0, outerGlow=0;
    Vec2 lightDirection{-.8f,-.5f};
    Color glowColor=rgb(0x95f6ff);
    int glowRadius=5;
    Vec2 uvVelocity{};                  // texture repeats per second
    const Sprite* flowMap=nullptr;      // RG encoded velocity
    float flow=0;
    Composite composite{};
};
void styledSprite(Canvas& dest,const Sprite& image,Rect area,const SpriteStyle& style);
} // namespace px
