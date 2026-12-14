#pragma once
#include <pixelux/canvas.hpp>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <utility>

namespace px {
// A fixed worker pool. Its owner must outlive enqueue callers. Destruction
// drains the queue. Jobs should not block on a sibling in the same pool.
class Jobs {
public:
    explicit Jobs(unsigned workers=0);
    ~Jobs();
    Jobs(const Jobs&)=delete;
    Jobs& operator=(const Jobs&)=delete;
    unsigned workers() const;
    template<class F> auto submit(F&& f) {
        using Result=std::invoke_result_t<std::decay_t<F>&>;
        auto task=std::make_shared<std::packaged_task<Result()>>(std::forward<F>(f));
        auto result=task->get_future();
        enqueue([task]{(*task)();});
        return result;
    }
private:
    void enqueue(std::function<void()> task);
    struct State;
    std::unique_ptr<State> state_;
};

namespace detail {
struct Resource {
    explicit Resource(std::filesystem::path source):path(std::move(source)) {}
    virtual ~Resource()=default;
    std::filesystem::path path;
    std::filesystem::file_time_type observed{};
    uintmax_t size=0;
    uint64_t revision=0;
    std::string error;
    bool loading=false,existed=false;
    bool changed();
    virtual void reload(Jobs&)=0;
    virtual bool pump(bool wait)=0;
};
template<class T> struct TypedResource final : Resource {
    using Resource::Resource;
    std::function<T(const std::filesystem::path&)> loader;
    std::future<std::shared_ptr<const T>> work;
    std::shared_ptr<const T> value;
    void reload(Jobs& jobs) override {
        if(loading) return;
        changed();
        work=jobs.submit([fn=loader,file=path]() -> std::shared_ptr<const T> {
            return std::make_shared<T>(fn(file));
        });
        loading=true;
    }
    bool pump(bool wait) override {
        if(!loading || (!wait && work.wait_for(std::chrono::seconds(0))!=std::future_status::ready))
            return false;
        loading=false;
        try {
            value=work.get();
            ++revision;
            error.clear();
            return true;
        } catch(const std::exception& e) { error=e.what(); }
          catch(...) { error="Resource loader failed"; }
        return false;
    }
};
} // namespace detail

// Handles and cache are for the main thread. get() returns an immutable
// snapshot that is safe to retain through a hot reload, including in workers.
template<class T> class Asset {
    friend class Assets;
    std::shared_ptr<detail::TypedResource<T>> state_;
    explicit Asset(std::shared_ptr<detail::TypedResource<T>> s):state_(std::move(s)) {}
public:
    Asset()=default;
    bool loading() const { return state_ && state_->loading; }
    bool ready() const { return state_ && state_->value; }
    uint64_t revision() const { return state_?state_->revision:0; }
    std::string error() const { return state_?state_->error:"Empty asset"; }
    std::shared_ptr<const T> get() const { return state_?state_->value:nullptr; }
    std::shared_ptr<const T> wait() const {
        if(!state_) throw std::logic_error("Empty asset");
        state_->pump(true);
        if(!state_->error.empty()) throw std::runtime_error(state_->error);
        return state_->value;
    }
};
class Assets {
    Jobs& jobs_;
    std::filesystem::path root_;
    using Bucket=std::unordered_map<std::filesystem::path,std::shared_ptr<detail::Resource>>;
    std::unordered_map<std::type_index,Bucket> items_;
public:
    explicit Assets(Jobs& jobs,std::filesystem::path root="."):
        jobs_(jobs),root_(std::filesystem::absolute(root).lexically_normal()) {}
    Assets(const Assets&)=delete;
    Assets& operator=(const Assets&)=delete;
    template<class T,class F> Asset<T> load(const std::filesystem::path& path,F&& decode) {
        auto file=(root_/path).lexically_normal();
        auto& bucket=items_[typeid(T)];
        using Slot=detail::TypedResource<T>;
        auto it=bucket.find(file);
        if(it!=bucket.end()) return Asset<T>(std::static_pointer_cast<Slot>(it->second));
        auto state=std::make_shared<Slot>(file);
        state->loader=std::forward<F>(decode);
        state->reload(jobs_);
        bucket.emplace(file,state);
        return Asset<T>(state);
    }
    Asset<Sprite> sprite(const std::filesystem::path& path) { return load<Sprite>(path,Sprite::load); }
    Asset<std::string> text(const std::filesystem::path& path);
    template<class T> void reload(const Asset<T>& asset) {
        if(!asset.state_) throw std::logic_error("Empty asset");
        asset.state_->reload(jobs_);
    }
    size_t pump(bool checkFiles=false);
    size_t collect();
};
} // namespace px
