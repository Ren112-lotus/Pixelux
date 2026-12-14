#pragma once
#include <pixelux/canvas.hpp>
#include <coroutine>
#include <exception>
#include <functional>
#include <list>
#include <utility>

namespace px {
enum class Ease { Linear, Smooth, InQuad, OutQuad, InOutCubic, OutBack, OutElastic };
float ease(Ease curve,float t);
struct Wait { float seconds=0; }; // zero means next update
class Routine {
public:
    struct promise_type {
        float wait=0;
        std::exception_ptr error;
        Routine get_return_object();
        std::suspend_always initial_suspend() noexcept {return {};}
        std::suspend_always final_suspend() noexcept {return {};}
        std::suspend_always yield_value(Wait duration);
        void return_void() noexcept {}
        void unhandled_exception() noexcept { error=std::current_exception(); }
    };
    using Handle=std::coroutine_handle<promise_type>;
    Routine()=default;
    explicit Routine(Handle h):handle_(h){}
    Routine(const Routine&)=delete;
    Routine(Routine&& other) noexcept:handle_(std::exchange(other.handle_,{})),started_(other.started_) {}
    ~Routine(){ if(handle_) handle_.destroy(); }
    explicit operator bool() const {return bool(handle_);}
    bool advance(float dt); // true when finished
private:
    Handle handle_{};
    bool started_=false;
};
class Timeline {
public:
    using Id=uint64_t;
    Id start(Routine routine);
    Id tween(float duration,std::function<void(float)> sample,Ease curve=Ease::Linear,
             float delay=0,std::function<void()> done={});
    Id after(float delay,std::function<void()> callback);
    bool cancel(Id id);
    void clear();
    bool active(Id id) const;
    void update(float dt);
private:
    struct Entry {
        Id id;
        Routine task;
        std::function<void(float)> sample;
        std::function<void()> done;
        float time=0,duration=0;
        Ease curve=Ease::Linear;
        bool removed=false;
    };
    std::list<Entry> items_;
    Id next_=1;
    bool advancing_=false;
};
} // namespace px
