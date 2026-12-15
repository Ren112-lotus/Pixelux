#pragma once
#include <pixelux/pixelux.hpp>

namespace px {
enum class Quality { Low, Balanced, High, Ultra };
struct FrameBudget {
    double milliseconds=16.667;
    Quality minimum=Quality::Low,maximum=Quality::Ultra;
    unsigned reduceAfter=12,raiseAfter=100,cooldown=45;
    double lowerRatio=1.08,raiseRatio=.68;
};
// Observe after presentation, then apply once to a new frame's authored effects.
// The logical canvas, high-resolution UI and game tick are never resized.
class AdaptiveQuality {
public:
    explicit AdaptiveQuality(FrameBudget budget={});
    bool observe(const FrameStats&);
    void reset(Quality level=Quality::Ultra);
    void apply(Effects&) const;
    void apply(Frame&) const; // includes all emitters in the current view
    Quality level() const {return quality_;}
    double costMs() const {return cost_;}
private:
    FrameBudget budget_;
    Quality quality_;
    double cost_=-1;
    unsigned high_=0,low_=0,cooldown_=0;
};
} // namespace px
