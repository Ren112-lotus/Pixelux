#pragma once
#include <pixelux/devices.hpp>
#include <pixelux/stats.hpp>
#include <pixelux/time.hpp>

namespace px {
class Frame;
// Pixels are valid only for the duration of the callback. Readback is opt-in.
using Readback=std::function<void(Size,std::span<const Color>)>;
struct DeviceInfo {
    std::string name;
    uint32_t vendor=0,device=0,vulkanVersion=0,driverVersion=0;
    uint64_t deviceLocalBytes=0,storageBufferLimit=0;
    bool timestamps=false,discrete=false;
};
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
    std::function<void(const DeviceInfo&)> deviceReady;
    Timing timing{};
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
    uint64_t tick=0;                        // completed ticks at callback entry
    float fixedDelta=defaultFixedDelta;
    double frameDelta=0,droppedSeconds=0;
    float interpolation=0;                 // leftover fraction, for draw()
};
class Game {
public:
    virtual ~Game() = default;
    virtual void update(Context&, float dt) = 0;
    virtual void draw(Frame& frame, const Context&) = 0;
};
int run(Game& game, const Config& config = {});
} // namespace px
