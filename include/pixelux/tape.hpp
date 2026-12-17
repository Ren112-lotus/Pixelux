#pragma once
#include <pixelux/devices.hpp>
#include <pixelux/time.hpp>
#include <pixelux/version.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace px {
namespace detail {struct InputCodec;}
struct TapeInfo {
    std::string engine=PIXELUX_VERSION;
    std::string app;                 // free text, e.g. "Shiranagi 0.13.9"
    unsigned tickRate=defaultTickRate;
    uint32_t seed=0;                 // published as Context::seed
    Size resolution{};
    std::vector<std::string> args;   // whatever the game needs to rebuild its first tick
    bool operator==(const TapeInfo&) const=default;
};

// Device state for every fixed tick, exactly as Game::update receives it:
// keys, repeats, mouse, pads and typed text. IME preview text and the
// clipboard services are not recorded. A tape always starts at tick 0,
// so the game must begin from the same state on playback.
//
// The file is JSON Lines. The first line is the header, then one object
// per run of identical ticks. "n" is the run length and defaults to 1.
// Missing members are zero, false or empty.
class InputTape {
public:
    explicit InputTape(TapeInfo info={});
    void record(const Input&,Size resolution={});
    // Attach the async scene decision made inside the most recent update.
    void sceneLoad(SceneLoad);
    struct TickInfo {
        Size resolution{};
        SceneLoad sceneLoad=SceneLoad::None;
    };
    // Overwrites the recorded members for one tick and keeps the rest.
    // Returns false at and after the end, leaving the input untouched.
    bool apply(uint64_t tick,Input&,TickInfo* info=nullptr) const;
    uint64_t size() const {return runs_.empty()?0:runs_.back().end;}
    double duration() const {return double(size())/info_.tickRate;}
    const TapeInfo& info() const {return info_;}
    TapeInfo& info() {return info_;}
    void save(const std::filesystem::path&) const;
    static InputTape load(const std::filesystem::path&);
    bool operator==(const InputTape&) const;
private:
    friend struct detail::InputCodec;
    struct Pad {
        uint8_t slot=0;
        uint16_t held=0,edge=0;
        std::array<float,6> axes{};
    };
    struct State {
        TickInfo info;
        std::vector<uint16_t> held,edge,repeat;
        Point mouse{};
        Vec2 cursor{};
        float scroll=0;
        uint8_t buttons=0,clicks=0;
        bool mouseDown=false,clicked=false,inside=false,cancelled=false;
        std::vector<Pad> pads;
        std::u32string typed;
        bool same(const State&) const;
    };
    struct Run {uint64_t end;State state;};
    TapeInfo info_;
    Size previousResolution_{};
    std::vector<Run> runs_;
    void append(State&&,uint64_t count);
};
} // namespace px
