#pragma once
#include <pixelux/assets.hpp>
#include <pixelux/ecs.hpp>
#include <pixelux/pixelux.hpp>
#include <deque>

namespace px {
class Director;
class Scene {
public:
    World world;
    Systems systems;
    // If true, draw the paused scenes below this scene as well.
    bool transparent=false;
    virtual ~Scene()=default;
    virtual void enter(Director&) {}
    virtual void suspend(Director&) noexcept {}
    virtual void resume(Director&) noexcept {}
    virtual void leave(Director&) noexcept {}
    virtual void update(Director&,Context&,float) {}
    virtual void draw(Frame&,const Context&) {}
};

// Requests take effect at the next update boundary. A scene is never deleted
// during one of its callbacks. The old scene keeps updating during loading.
class Director final : public Game {
public:
    using Factory=std::function<std::unique_ptr<Scene>()>;
    explicit Director(std::filesystem::path root=".",unsigned workers=0);
    ~Director() override;
    Jobs jobs;
    Assets assets;
    World persistent;
    bool hotReload=false;
    void push(std::unique_ptr<Scene> scene);
    void replace(std::unique_ptr<Scene> scene);
    void pop();
    void load(Factory prepare,bool replaceTop=true);
    bool loading() const;
    size_t depth() const { return stack_.size(); }
    Scene* current() { return stack_.empty()?nullptr:stack_.back().get(); }
    const std::string& loadError() const { return error_; }
    void update(Context&,float) override;
    void draw(Frame&,const Context&) override;
private:
    struct Change {
        enum Kind { Push, Replace, Pop } kind;
        std::unique_ptr<Scene> ready;
        std::future<std::unique_ptr<Scene>> future;
    };
    std::vector<std::unique_ptr<Scene>> stack_;
    std::deque<Change> queued_;
    float poll_=0;
    bool reset_=true,closing_=false;
    std::string error_;
    void transition(Context&);
};
} // namespace px
