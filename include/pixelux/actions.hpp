#pragma once
#include <pixelux/devices.hpp>
#include <pixelux/time.hpp>
#include <map>
#include <optional>

namespace px {
struct Binding {
    enum class Kind { Keyboard, Mouse, Pad, Axis, Wheel };
    Kind kind;
    int code;
    float scale=1;
    int player=0;
    float deadZone=0;
    int modifier=-1;
    Binding with(Key k) const {auto b=*this;b.modifier=int(k);return b;}
    static Binding key(Key k,float scale=1) { return {Kind::Keyboard,int(k),scale}; }
    static Binding mouse(int button,float scale=1) { return {Kind::Mouse,button,scale}; }
    static Binding button(PadButton b,int player=0,float scale=1) { return {Kind::Pad,int(b),scale,player}; }
    static Binding axis(PadAxis a,int player=0,float scale=1,float deadZone=.16f) {
        return {Kind::Axis,int(a),scale,player,deadZone};
    }
    static Binding wheel(float scale=1) { return {Kind::Wheel,0,scale}; }
};
struct Action {
    float value=0;
    bool down=false,pressed=false,released=false;
    bool operator==(const Action&) const =default;
};
// Pick a newly engaged control, ignoring stick drift and held axes.
std::optional<Binding> captureBinding(const Input& current,const Input& previous={},float threshold=.65f);
Vec2 radialStick(Vec2 value,float deadZone=.16f,float exponent=1);
class ActionMap {
    friend class ActionTape;
    struct Entry {
        std::vector<Binding> bindings;
        Action action;
        float threshold;
    };
    std::map<std::string,Entry,std::less<>> entries_;
public:
    // Inputs add, then clamp to [-1,1]. Negative and positive bindings can
    // share an action for movement. A tap between two ticks still presses.
    void bind(std::string name,std::vector<Binding> bindings,float threshold=.5f);
    void unbind(std::string_view name);
    void update(const Input& input);
    Action operator[](std::string_view name) const;
    Vec2 vector(std::string_view x,std::string_view y) const;
    std::span<const Binding> bindings(std::string_view name) const;
    void save(const std::filesystem::path& file) const;
    void load(const std::filesystem::path& file);
};
class PressBuffer {
public:
    void update(Action action,float dt,float window=.12f);
    bool consume();
    bool repeat(float delay=.38f,float interval=.08f) const;
private:
    float held_=0,prior_=0,remaining_=0;
    bool pressed_=false,down_=false;
};

// Fixed-tick gameplay actions only. No device state, text or clipboard data.
class ActionTape {
public:
    explicit ActionTape(uint32_t seed=0,float step=defaultFixedDelta);
    void record(const ActionMap&);
    void record(const ActionMap&,float updateStep);
    void apply(size_t tick,ActionMap&) const;
    // Sample on a different clock. Held states persist, pressed/released edges
    // fire only on the target tick containing them. False at end of tape.
    bool applyAtTick(uint64_t tick,unsigned tickRate,ActionMap&) const;
    double duration() const;
    size_t size() const {return runs_.empty()?0:runs_.back().end;}
    uint32_t seed() const {return seed_;}
    float step() const {return step_;}
    void save(const std::filesystem::path&) const;
    static ActionTape load(const std::filesystem::path&);
private:
    struct Run {size_t end;std::vector<Action> actions;};
    std::vector<std::string> names_;
    std::vector<Run> runs_;
    uint32_t seed_;
    float step_;
};
} // namespace px
