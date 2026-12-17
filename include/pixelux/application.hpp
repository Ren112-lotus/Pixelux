#pragma once
#include <pixelux/devices.hpp>
#include <pixelux/stats.hpp>
#include <pixelux/time.hpp>

namespace px {
class Frame;
class InputTape;
struct Context;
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
    // Device input per fixed tick (see tape.hpp). Recording appends what
    // Game::update receives. Playback replaces the devices from tick 0 until
    // the tape ends or the real Escape key is pressed, then hands control
    // back. F11 and F12 are ignored while a tape is playing.
    InputTape* record=nullptr;
    const InputTape* replay=nullptr;
    // Stop after the last recorded tick. That frame is still drawn, and
    // saved to `capture` when one is set.
    bool quitAfterReplay=false;
    // Advance 1/captureRate per frame instead of real time, as limitFrames does.
    bool virtualTime=false;
    // For hidden runs that only need the simulation: draw and present
    // only the frames that are captured or read back.
    bool drawOnDemand=false;
    // Simulation only. No desktop, graphics driver, audio device or wall clock.
    bool headless=false;
    uint64_t limitTicks=0; // optional exact ceiling, independent of frame rate
    uint32_t seed=0;       // replay/record tape seed takes precedence
    bool deterministic=false; // block for queued loads on the next update
    // Called after each update, with the zero-based tick and its original input.
    std::function<void(const Context&)> onTick;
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
    bool replaying=false;                  // input comes from Config::replay
    uint32_t seed=0;
    bool deterministic=false;              // suspend automatic file reloads
    bool recording=false;
    SceneLoad expectedLoad=SceneLoad::None,sceneLoad=SceneLoad::None;
};
class Game {
public:
    virtual ~Game() = default;
    virtual void update(Context&, float dt) = 0;
    virtual void draw(Frame& frame, const Context&) = 0;
};
int run(Game& game, const Config& config = {});
} // namespace px
