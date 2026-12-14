#pragma once
#include <pixelux/pixelux.hpp>
#include <functional>

namespace px {
enum class Phase : uint8_t { Solid, Powder, Liquid, Gas };
struct Substance {
    Phase phase=Phase::Solid;
    Color color=rgb(0xffffff);
    float density=1;
    float mobility=1;           // probability per fixed simulation tick
    float flammability=0;       // probability per contact with a hot neighbor
    uint16_t burnTicks=0;
    uint8_t residue=0;
    bool extinguishes=false;
};
struct Grain {
    uint8_t type=0;             // zero is empty space
    uint16_t burning=0;
    bool operator==(const Grain&) const=default;
};
class MatterGrid {
public:
    explicit MatterGrid(Size size,uint32_t seed=1);
    void define(uint8_t id,Substance definition);
    void set(int x,int y,uint8_t type);
    Grain get(int x,int y) const;
    bool ignite(int x,int y);
    void tick();                // advance exactly one cellular simulation step
    size_t count(uint8_t type) const;
    void draw(Frame&,Point origin={},bool emission=true) const;
    Size size() const { return size_; }
    std::span<const Grain> cells() const { return cells_; }
private:
    std::array<Substance,256> table_{};
    std::array<bool,256> known_{};
    Size size_;
    std::vector<Grain> cells_,reacted_;
    std::vector<uint8_t> moved_;
    uint32_t state_;
    bool reverse_=false;
    size_t index(int x,int y) const;
    float random();
};
} // namespace px
