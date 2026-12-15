#include <pixelux/time.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace px {
void Timing::validate() const {
    if(!tickRate || tickRate>1000 || !captureRate || captureRate>1000 ||
       !(maxFrameDelta>0 && maxFrameDelta<=10))
        throw std::invalid_argument("Expected 1..1000 Hz and a positive maximum frame delta up to 10 s");
}
FixedClock::FixedClock(Timing timing,double start):settings_(timing),origin_(start) {
    timing.validate();
    if(!std::isfinite(start)) throw std::invalid_argument("Invalid clock origin");
}
void FixedClock::prime() {
    if(tick_ || pending_) throw std::logic_error("Cannot prime a running clock");
    add(1./settings_.tickRate);
}
void FixedClock::add(double seconds) {
    elapsed_=seconds;
    pending_+=seconds*settings_.tickRate;
    // Snap roundoff near an exact boundary, not legitimate fractional time.
    double boundary=std::round(pending_);
    if(std::abs(pending_-boundary)<1.e-10) pending_=boundary;
}
void FixedClock::advance(double seconds) {
    if(!(std::isfinite(seconds) && seconds>=0)) throw std::invalid_argument("Invalid frame delta");
    double accepted=std::min(seconds,settings_.maxFrameDelta);
    dropped_+=seconds-accepted;
    add(accepted);
}
void FixedClock::advanceCapture() {add(1./settings_.captureRate);}
bool FixedClock::consume() {
    if(!ready()) return false;
    ++tick_;
    pending_-=1.;
    return true;
}
float FixedClock::interpolation() const {
    if(ready()) return 1.f;
    return std::clamp(float(pending_),0.f,std::nextafter(1.f,0.f));
}
} // namespace px
