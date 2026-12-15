#pragma once
#include <pixelux/gameplay.hpp>
#include <pixelux/input.hpp>

namespace px {
enum class PlatformKind { Solid, OneWay, Ascending, Descending };
struct Platform {
    uint32_t id=0;                    // stable, unique and nonzero
    Vec2 position{},size{};           // top-left at start of fixed tick, extents
    PlatformKind kind=PlatformKind::Solid;
    Vec2 delta{};                     // displacement over this tick
    float top(float worldX,float fraction=0) const;
    Vec2 normal() const;
};
struct PlatformInput {
    float move=0;
    bool jump=false,held=false,drop=false;
    static PlatformInput actions(const ActionMap& map);
};
struct Movement {
    float speed=110,acceleration=950,braking=1250,airAcceleration=570;
    float gravity=580,terminal=390,jumpSpeed=220,jumpCut=.44f;
    float coyote=.09f,jumpBuffer=.12f,dropTime=.2f,groundSnap=1.5f;
    uint8_t airJumps=0;
};
struct PlatformState {
    Contacts contact;
    Vec2 normal{0,-1};
    uint32_t ground=0;
    bool landed=false,jumped=false,dropped=false,crushed=false;
};
// Call once per fixed tick. When several actors share platforms, advance
// their positions by delta only after all actors have been stepped.
class PlatformController {
public:
    Body body{{},{10,18},{}};
    Movement tuning;
    const PlatformState& step(float dt,PlatformInput,std::span<const Platform> platforms);
    const PlatformState& state() const {return state_;}
    void teleport(Vec2 topLeft);
    void debug(Canvas&,std::span<const Platform>,Camera camera={}) const;
private:
    PlatformState state_{};
    float grace_=0,queue_=0,drop_=0;
    uint32_t ignore_=0;
    uint8_t air_=0;
    bool rising_=false;
};
} // namespace px
