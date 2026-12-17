#include <pixelux/assets.hpp>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>

namespace px {
struct Jobs::State {
    std::vector<std::thread> workers;
    std::deque<std::function<void()>> tasks;
    std::mutex mutex;
    std::condition_variable changed;
    bool stopping=false;
    ~State() {
        {
            std::lock_guard lock(mutex);
            stopping=true;
        }
        changed.notify_all();
        for(auto& worker:workers) worker.join();
    }
    void loop() {
        for(;;) {
            std::function<void()> job;
            {
                std::unique_lock lock(mutex);
                changed.wait(lock,[&]{return stopping || !tasks.empty();});
                if(tasks.empty()) return;
                job=std::move(tasks.front());
                tasks.pop_front();
            }
            job();
        }
    }
};
Jobs::Jobs(unsigned count):state_(std::make_unique<State>()) {
    if(!count) count=std::clamp(std::thread::hardware_concurrency()/2,1u,8u);
    if(count>128) throw std::invalid_argument("Too many workers");
    for(unsigned i=0;i<count;++i) state_->workers.emplace_back([s=state_.get()]{s->loop();});
}
Jobs::~Jobs()=default;
unsigned Jobs::workers() const { return unsigned(state_->workers.size()); }
void Jobs::enqueue(std::function<void()> task) {
    {
        std::lock_guard lock(state_->mutex);
        if(state_->stopping) throw std::logic_error("Jobs are shutting down");
        state_->tasks.push_back(std::move(task));
    }
    state_->changed.notify_one();
}
bool detail::FileWatch::changed() {
    std::error_code ec;
    auto time=std::filesystem::last_write_time(path,ec);
    uintmax_t length=ec?0:std::filesystem::file_size(path,ec);
    bool different=exists!=!ec || (!ec && (stamp!=time || bytes!=length));
    exists=!ec;stamp=time;bytes=length;
    return different;
}
bool detail::Resource::changed() {
    bool different=primary.changed();
    for(auto& d:dependencies) different|=d.changed();
    return different;
}
Asset<std::string> Assets::text(const std::filesystem::path& file) {
    return load<std::string>(file,[](auto& path) {
        std::ifstream input(path,std::ios::binary);
        if(!input) throw std::runtime_error("Cannot open text asset");
        std::string text((std::istreambuf_iterator<char>(input)),{});
        if(input.bad()) throw std::runtime_error("Cannot read text asset");
        return text;
    });
}
size_t Assets::pump(bool checkFiles,bool wait) {
    size_t updates=0;
    for(auto& [_,bucket]:items_) for(auto& [path,state]:bucket) {
        updates+=state->pump(wait);
        if(checkFiles && !state->loading && state->changed()) state->reload(jobs_);
    }
    if(budget_!=std::numeric_limits<size_t>::max()) trim(budget_);
    return updates;
}
std::vector<AssetInfo> Assets::inspect() const {
    std::vector<AssetInfo> result;
    for(auto& [type,bucket]:items_) for(auto& [file,r]:bucket) {
        auto& info=result.emplace_back(AssetInfo{file,r->memory(),r->revision,r.use_count()>1,r->loading,r->error});
        for(auto& dep:r->dependencies) info.dependencies.push_back(dep.path);
    }
    std::sort(result.begin(),result.end(),[](auto& a,auto& b){return a.file<b.file;});
    return result;
}
size_t Assets::memoryBytes() const {
    size_t bytes=0;
    for(auto& [type,bucket]:items_) for(auto& [file,r]:bucket) bytes+=r->memory();
    return bytes;
}
size_t Assets::trim(size_t maxBytes) {
    size_t total=memoryBytes(),removed=0;
    if(total<=maxBytes) return 0;
    struct Entry {Bucket* bucket;detail::Resource* state;};
    std::vector<Entry> unused;
    for(auto& [type,bucket]:items_) for(auto& [file,r]:bucket)
        if(!r->loading && r.use_count()==1) unused.push_back({&bucket,r.get()});
    std::sort(unused.begin(),unused.end(),[](auto a,auto b){return a.state->used<b.state->used;});
    for(auto [bucket,state]:unused) {
        if(total<=maxBytes) break;
        total-=state->memory();
        auto name=state->path;
        removed+=bucket->erase(name);
    }
    return removed;
}
size_t Assets::collect() {
    size_t count=0;
    for(auto& [_,bucket]:items_) count+=std::erase_if(bucket,[](auto& kv){
        return !kv.second->loading && kv.second.use_count()==1;
    });
    return count;
}
} // namespace px
