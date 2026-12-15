#pragma once
#include "gpu_settings.hpp"

namespace px::gpu {
// Packed std430 data on binding 3, one entry per active dispatch. Binding 0
// refers to a persistent, separately sized population buffer for this ID.
struct EmitterBlock {
    vec4 emitter,velocity,force,sprite,particleStart,particleEnd;
    uvec4 population;
    vec4 well,trails,clock;
};
static_assert(sizeof(EmitterBlock)==160 && offsetof(EmitterBlock,clock)==144);
class EmitterBank {
    struct State {
        uint64_t id=0;
        uint32_t count=0,seed=0;
        double elapsed=0;
    };
    static constexpr int capacity=Frame::maxEmitters+1;
    std::array<State,capacity> state_{};
    std::array<EmitterBlock,capacity> blocks_{};
    std::array<unsigned,capacity> slots_{};
    unsigned count_=0;
public:
    void prepare(const Frame&,float dt,bool reset);
    std::span<const EmitterBlock> active() const {return {blocks_.data(),count_};}
    unsigned slot(unsigned i) const {return slots_.at(i);}
    bool occupied(unsigned slot) const {return state_.at(slot).count!=0;}
};
} // namespace px::gpu
