#pragma once
#include <pixelux/pixelux.hpp>

namespace px {
struct Binding {
    enum class Kind { Keyboard, Mouse, Pad, Axis, Wheel };
    Kind kind;
    int code;
    float scale=1;
    int player=0;
    float deadZone=0;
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
};
class ActionMap {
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
} // namespace px
