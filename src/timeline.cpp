#include <pixelux/timeline.hpp>
#include <stdexcept>

namespace px {
namespace {
void validate(float time) {
    if(!(time>=0 && std::isfinite(time))) throw std::invalid_argument("Invalid duration");
}
}
float ease(Ease curve,float t) {
    t=std::clamp(t,0.f,1.f);
    float u=1-t;
    switch(curve) {
    case Ease::Smooth: return t*t*(3-2*t);
    case Ease::InQuad: return t*t;
    case Ease::OutQuad: return 1-u*u;
    case Ease::InOutCubic: return t<.5f?4*t*t*t:1-4*u*u*u;
    case Ease::OutBack: return 1-u*u*(2.70158f*u-1.70158f);
    case Ease::OutElastic: return t==0 || t==1?t:1+std::exp2(-10*t)*std::sin((10*t-.75f)*2.0943951f);
    default: return t;
    }
}
Routine Routine::promise_type::get_return_object(){return Routine{Handle::from_promise(*this)};}
std::suspend_always Routine::promise_type::yield_value(Wait duration) {
    validate(duration.seconds);
    wait=duration.seconds;
    return {};
}
bool Routine::advance(float dt) {
    validate(dt);
    if(!handle_ || handle_.done()) return true;
    auto& state=handle_.promise();
    if(started_) {
        state.wait-=dt;
        if(state.wait>0) return false;
    }
    started_=true;
    handle_.resume();
    if(state.error) std::rethrow_exception(state.error);
    return handle_.done();
}
Timeline::Id Timeline::start(Routine routine) {
    if(!routine) throw std::invalid_argument("Empty routine");
    items_.push_back({next_++,std::move(routine)});
    return items_.back().id;
}
Timeline::Id Timeline::tween(float duration,std::function<void(float)> sample,Ease curve,
                             float delay,std::function<void()> done) {
    validate(delay); validate(duration);
    if(!sample && !done) throw std::invalid_argument("Missing tween callbacks");
    items_.push_back({next_++,{},std::move(sample),std::move(done),-delay,duration,curve});
    return items_.back().id;
}
Timeline::Id Timeline::after(float delay,std::function<void()> cb) {
    return tween(0,{},Ease::Linear,delay,std::move(cb));
}
bool Timeline::cancel(Id id) {
    for(auto& e:items_) if(e.id==id && !e.removed) {e.removed=true;return true;}
    return false;
}
void Timeline::clear() {
    if(!advancing_) items_.clear();
    else for(auto& e:items_) e.removed=true;
}
bool Timeline::active(Id id) const {
    for(auto& e:items_) if(e.id==id) return !e.removed;
    return false;
}
void Timeline::update(float dt) {
    validate(dt);
    if(advancing_) throw std::logic_error("Timeline cannot update recursively");
    struct Guard {bool& flag;~Guard(){flag=false;}} guard{advancing_};
    advancing_=true;
    auto end=next_;
    for(auto& e:items_) {
        if(e.id>=end) break; // additions from callbacks wait for the next tick
        if(e.removed) continue;
        try {
            if(e.task) {
                if(e.task.advance(dt)) e.removed=true;
                continue;
            }
            e.time+=dt;
            if(e.time<0) continue;
            float t=e.duration>0?e.time/e.duration:1;
            if(e.sample) e.sample(ease(e.curve,t));
            if(t>=1 && !e.removed) {
                e.removed=true;
                if(e.done) e.done();
            }
        } catch(...) {e.removed=true;throw;}
    }
    items_.remove_if([](auto& e){return e.removed;});
}
} // namespace px
