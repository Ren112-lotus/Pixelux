#pragma once
#include <pixelux/application.hpp>

namespace px {
// No window, device polling, GPU or frame pacing. The caller owns the game
// and any tapes and may run independent instances on different threads.
class Headless {
public:
    explicit Headless(Game&,Config={});
    Headless(const Headless&)=delete;
    Headless& operator=(const Headless&)=delete;
    const Context& context() const {return context_;}
    bool finished() const;
    // Each call supplies a complete device snapshot. Edges, clicks, wheel
    // and text are consumed on the first tick only. Returns ticks performed.
    uint64_t step(uint64_t ticks=1,const Input& input={});
    // On demand only. CPU canvas/layers, background and overlay, before
    // Vulkan sprite batches, reflections, lighting and post-processing.
    Sprite capture() const;
private:
    Game& game_;
    Config config_;
    Context context_{};
};
// Uses the same initial tick and virtual frames as run(). Requires a tick
// or frame limit, or a replay with quitAfterReplay. Does not initialize Vulkan.
int runHeadless(Game&,const Config&);
} // namespace px
