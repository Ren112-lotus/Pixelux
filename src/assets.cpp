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
bool detail::Resource::changed() {
    std::error_code ec;
    auto stamp=std::filesystem::last_write_time(path,ec);
    uintmax_t bytes=ec?0:std::filesystem::file_size(path,ec);
    bool exists=!ec;
    bool different=exists!=existed || (exists && (stamp!=observed || size!=bytes));
    existed=exists;
    observed=stamp;
    size=bytes;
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
size_t Assets::pump(bool checkFiles) {
    size_t updates=0;
    for(auto& [_,bucket]:items_) for(auto& [path,state]:bucket) {
        updates+=state->pump(false);
        if(checkFiles && !state->loading && state->changed()) state->reload(jobs_);
    }
    return updates;
}
size_t Assets::collect() {
    size_t count=0;
    for(auto& [_,bucket]:items_) count+=std::erase_if(bucket,[](auto& kv){
        return !kv.second->loading && kv.second.use_count()==1;
    });
    return count;
}
} // namespace px
