#pragma once
#include <pixelux/canvas.hpp>
#include <functional>
#include <memory>
#include <string_view>

namespace px {
// Values cover common GLFW-compatible keys and buttons without requiring its headers.
enum class Key : int {
    Space = 32, Minus = 45, Plus = 61, Num0 = 48, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Escape = 256, Enter, Tab, Backspace, Insert, Delete, Right = 262, Left, Down, Up, PageUp, PageDown, Home, End,
    F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, Shift = 340, Control, Alt, Super, RightShift, RightControl, RightAlt, RightSuper
};
enum class PadButton { A,B,X,Y,LB,RB,Back,Start,Guide,LeftStick,RightStick,Up,Right,Down,Left };
enum class PadAxis { LeftX,LeftY,RightX,RightY,LeftTrigger,RightTrigger };
// Names as spelled in the enumerations above, compared without case:
// "F", "Space", "F5", "Num1", "RightShift"; mouse "Left", "Right", "Middle";
// pad "A", "LB", "Start". Returns -1 for an unknown name.
int keyCode(std::string_view name);
int mouseCode(std::string_view name);
int padCode(std::string_view name);
// Empty for a code without a name.
std::string_view keyName(int code);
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
} // namespace px
