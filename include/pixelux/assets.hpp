#pragma once
#include <pixelux/canvas.hpp>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <limits>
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
struct FileWatch {
    std::filesystem::path path;
    std::filesystem::file_time_type stamp{};
    uintmax_t bytes=0;
    bool exists=false;
    bool changed();
};
struct Resource {
    explicit Resource(std::filesystem::path source):path(std::move(source)) {}
    virtual ~Resource()=default;
    std::filesystem::path path;
    FileWatch primary{path};
    std::vector<FileWatch> dependencies;
    std::chrono::steady_clock::time_point used=std::chrono::steady_clock::now();
    uint64_t revision=0;
    std::string error;
    bool loading=false;
    virtual size_t memory() const=0;
    bool changed();
    virtual void reload(Jobs&)=0;
    virtual bool pump(bool wait)=0;
};
template<class T> struct TypedResource final : Resource {
    using Resource::Resource;
    std::function<T(const std::filesystem::path&)> loader;
    std::future<std::shared_ptr<const T>> work;
    std::shared_ptr<const T> value;
    size_t memory() const override {
        if(!value) return 0;
        if constexpr(std::is_same_v<T,Sprite>) return value->pixels.size()*sizeof(Color);
        else if constexpr(std::is_same_v<T,std::string>) return value->size();
        else if constexpr(requires {size_t(value->memoryBytes());}) return size_t(value->memoryBytes());
        else return sizeof(T);
    }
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
    std::shared_ptr<const T> get() const {
        if(!state_) return {};
        state_->used=std::chrono::steady_clock::now();
        return state_->value;
    }
    std::shared_ptr<const T> wait() const {
        if(!state_) throw std::logic_error("Empty asset");
        state_->pump(true);
        if(!state_->error.empty()) throw std::runtime_error(state_->error);
        return get();
    }
};
struct AssetInfo {
    std::filesystem::path file;
    size_t bytes=0;
    uint64_t revision=0;
    bool pinned=false,loading=false;
    std::string error;
    std::vector<std::filesystem::path> dependencies;
};
class Assets {
    Jobs& jobs_;
    std::filesystem::path root_;
    using Bucket=std::unordered_map<std::filesystem::path,std::shared_ptr<detail::Resource>>;
    std::unordered_map<std::type_index,Bucket> items_;
    size_t budget_=std::numeric_limits<size_t>::max();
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
        if(it!=bucket.end()) {
            it->second->used=std::chrono::steady_clock::now();
            return Asset<T>(std::static_pointer_cast<Slot>(it->second));
        }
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
    size_t pump(bool checkFiles=false,bool wait=false);
    size_t collect();
    template<class T> void watch(const Asset<T>& asset,const std::filesystem::path& dependency) {
        if(!asset.state_) throw std::logic_error("Empty asset");
        auto file=(root_/dependency).lexically_normal();
        auto& files=asset.state_->dependencies;
        for(auto& d:files) if(d.path==file) return;
        files.push_back({file});
        files.back().changed();
    }
    std::vector<AssetInfo> inspect() const;
    size_t memoryBytes() const;
    size_t trim(size_t maxBytes);
    void budget(size_t bytes) {budget_=bytes;trim(bytes);}
};
} // namespace px
