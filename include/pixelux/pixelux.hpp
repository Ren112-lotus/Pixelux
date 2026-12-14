#pragma once
#include <pixelux/composite.hpp>
#include <pixelux/effects.hpp>
#include <pixelux/batch.hpp>
#include <pixelux/graph.hpp>
#include <map>

namespace px {
class Frame {
public:
    Canvas canvas;
    Effects fx;
    SpriteBatch sprites;
    std::shared_ptr<const RenderPlan> graph;
    size_t backgroundSprites() const {return backSprites_;}
    void begin(Size size, float time);
    // Layers are composited over canvas in ascending order before reflect() or presentation.
    Layer& layer(int order);
    void flushLayers();
    // Transparent high-resolution overlay. Composited after all post processing.
    Canvas& overlay(Size size);
    const Canvas* overlayImage() const { return overlayActive_?&overlay_:nullptr; }
    // One independent Vulkan render target, drawn into a rectangle of the
    // final output. A partial reveal clips its right edge without scaling.
    // The child owns its own lighting, grade, history and optional overlay.
    Frame& view(Size resolution, Rect area, float reveal=1, Color divider=0);
    const Frame* viewImage() const { return viewActive_?view_.get():nullptr; }
    Rect viewArea() const { return viewArea_; }
    int viewWidth() const { return viewWidth_; }
    Color viewDivider() const { return viewDivider_; }
    Size outputSize() const { return overlayActive_?overlay_.size():canvas.size(); }
    // Optional viewport inside the overlay. A zero size covers the whole target.
    Rect destination{};
    bool filterBase=false;
    SurfaceMap& surface();
    const SurfaceMap* materials() const { return materialsActive_?&surface_:nullptr; }
    // Capture the current canvas. Further drawing appears in front of the water.
    void reflect(Water water);
    void reflectRegions(std::span<const WaterRegion> areas);
    void reflectRegions(std::initializer_list<WaterRegion> areas) {reflectRegions(std::span(areas));}
    std::span<const WaterRegion> waterRegions() const {return regions_;}
    void light(Light source);
    void ripple(Ripple wave);
    void waves(const WaveField& field);
    std::span<const Ripple> ripples() const { return ripples_; }
    std::span<const float> waveSamples() const { return waves_; }
    Size waveSize() const { return waveSize_; }
    const Canvas& background() const { return back_; }
    Water water() const { return water_; }
    std::span<const Light> lights() const { return lights_; }
    bool hasWater() const { return water_.y > 0; }
    static constexpr int maxLights = 96;
    static constexpr int maxRipples = 16;
    static constexpr int maxWaterRegions = 16;
private:
    size_t backSprites_=0;
    Canvas back_;
    Canvas overlay_;
    std::shared_ptr<Frame> view_;
    bool viewActive_=false;
    Rect viewArea_{};
    int viewWidth_=0;
    Color viewDivider_=0;
    std::map<int,Layer> layers_;
    SurfaceMap surface_;
    bool materialsActive_=false, overlayActive_=false;
    Size waveSize_{};
    std::vector<float> waves_;
    std::vector<Ripple> ripples_;
    Water water_;
    std::vector<WaterRegion> regions_;
    std::vector<Light> lights_;
};

// Values cover common GLFW-compatible keys and buttons without requiring its headers.
enum class Key : int {
    Space = 32, Minus = 45, Plus = 61, Num0 = 48, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Escape = 256, Enter, Tab, Backspace, Insert, Delete, Right = 262, Left, Down, Up, PageUp, PageDown, Home, End,
    F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, Shift = 340, Control, Alt, Super, RightShift, RightControl, RightAlt, RightSuper
};
enum class PadButton { A,B,X,Y,LB,RB,Back,Start,Guide,LeftStick,RightStick,Up,Right,Down,Left };
enum class PadAxis { LeftX,LeftY,RightX,RightY,LeftTrigger,RightTrigger };
struct Gamepad {
    bool connected=false;
    std::array<bool,15> held{},edge{};
    std::array<float,6> axes{}; // triggers are remapped to [0,1]
    float axis(PadAxis a) const {return axes.at(size_t(a));}
    bool down(PadButton b) const {return held.at(size_t(b));}
    bool pressed(PadButton b) const {return edge.at(size_t(b));}
};
struct TextServices {
    std::function<std::string()> readClipboard;
    std::function<void(std::string_view)> writeClipboard;
    // Position in normalized game viewport coordinates, at the caret baseline.
    std::function<void(Vec2)> placeIme;
};
struct Input {
    std::array<bool, 512> held{}, edge{};
    Point mouse{};
    Vec2 cursor{};                     // normalized within the game viewport
    float scroll=0;
    bool mouseDown = false, clicked = false, inside = false;
    std::array<bool,8> buttons{},clicks{};
    std::array<Gamepad,4> pads{};
    std::u32string typed;
    // Composition is preview text only. Committed characters arrive via typed.
    std::u32string preedit;
    bool cancelled=false;
    std::array<bool,512> repeat{};
    std::shared_ptr<const TextServices> textServices;
    bool editingKey(Key k) const {return pressed(k)||repeat.at(size_t(k));}
    bool down(Key key) const { return held.at(size_t(key)); }
    bool pressed(Key key) const { return edge.at(size_t(key)); }
};
// Pixels are valid only for the duration of the callback. Readback is opt-in.
using Readback=std::function<void(Size,std::span<const Color>)>;
struct Config {
    std::string title = "Pixelux";
    Size resolution{480,270};
    Size window{1440,810};
    bool integerScale = true;
    bool hidden = false;
    int limitFrames = 0;
    std::filesystem::path capture;
    double startTime = 0;
    bool pixelPerfect = true;          // false enables optional bilinear presentation
    Readback readback{};
    bool shortcuts=true; // F11, F12 and I
    // Opt-in counters. Reading GPU counters waits for the completed frame.
    std::function<void(const FrameStats&)> profile;
};
struct Context {
    Input input;
    Size resolution;
    double time = 0;
    bool integerScale = true, quit = false, fullscreen = false;
    bool pixelPerfect = true;
    std::filesystem::path capture;
    void setResolution(int w, int h);
    // Snapshot for draw-time UI. Edges are consumed once per rendered
    // frame even when a single present spans multiple fixed updates.
    Input frameInput;
    Size framebuffer{};
};
class Game {
public:
    virtual ~Game() = default;
    virtual void update(Context&, float dt) = 0;
    virtual void draw(Frame& frame, const Context&) = 0;
};
int run(Game& game, const Config& config = {});
} // namespace px
