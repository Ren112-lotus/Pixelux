#pragma once
#include <cstdint>

namespace px {
inline constexpr unsigned defaultTickRate=120;
inline constexpr float defaultFixedDelta=1.f/defaultTickRate;
inline constexpr unsigned defaultCaptureRate=60;

// One result per tick for Director::load. A recorded Wait defers even a
// completed job, a recorded Commit waits for a slower worker on playback.
enum class SceneLoad : uint8_t { None, Wait, Commit };

struct Timing {
    unsigned tickRate=defaultTickRate;
    unsigned captureRate=defaultCaptureRate; // virtual frame rate with Config::limitFrames
    double maxFrameDelta=.1;                // clamp real time after a stall, in seconds
    float fixedDelta() const {return 1.f/tickRate;}
    void validate() const;
};

// Frame advances are consumed in full fixed ticks. Fractional time is carried
// into the next frame. The initial update in run() is explicit via prime().
class FixedClock {
public:
    explicit FixedClock(Timing settings={},double start=0);
    void prime();
    void advance(double elapsed);
    void advanceCapture();
    bool ready() const {return pending_>=1.;}
    bool consume();
    uint64_t tick() const {return tick_;}
    double time() const {return origin_+double(tick_)/settings_.tickRate;}
    float fixedDelta() const {return settings_.fixedDelta();}
    float interpolation() const;
    double frameDelta() const {return elapsed_;}
    double droppedSeconds() const {return dropped_;}
private:
    Timing settings_;
    uint64_t tick_=0;
    double origin_,pending_=0,elapsed_=0,dropped_=0;
    void add(double seconds);
};
} // namespace px
