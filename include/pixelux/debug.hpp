#pragma once
#include <pixelux/ecs.hpp>
#include <pixelux/stats.hpp>
#include <pixelux/assets.hpp>
#include <pixelux/ui.hpp>
#include <deque>
namespace px {
struct FrameSummary {
    size_t samples=0;
    double cpuMean=0,cpuP95=0,gpuMean=-1,gpuP95=-1;
    uint64_t peakBytes=0;
};
// Main-thread counters. Route Config::profile to record(). CPU zones finish
// before record(), including repeated invocations in a single rendered frame.
class Profiler {
public:
    explicit Profiler(size_t capacity=240);
    class Scope {
        friend class Profiler;
        double* sum_;
        std::chrono::steady_clock::time_point start_;
        explicit Scope(double& sum):sum_(&sum),start_(std::chrono::steady_clock::now()) {}
    public:
        Scope(const Scope&)=delete;
        ~Scope();
    };
    [[nodiscard]] Scope zone(std::string label);
    void record(const FrameStats&);
    FrameSummary summary() const;
    const std::deque<FrameStats>& history() const {return history_;}
    const std::map<std::string,double>& zones() const {return previous_;}
    void saveCsv(const std::filesystem::path&) const;
private:
    size_t capacity_;
    std::deque<FrameStats> history_;
    std::map<std::string,double> pending_,previous_;
};
// Developer-only text commands. No shell or arbitrary evaluation.
// Submit with Enter. Draw after the game UI; suppress game input while visible.
class DebugOverlay {
public:
    using Command=std::function<std::string(std::string_view)>;
    explicit DebugOverlay(Font font);
    Profiler profiler;
    bool visible=false;
    Entity selected{};
    void command(std::string name,Command);
    std::string execute(std::string_view command,World* world=nullptr,Assets* assets=nullptr);
    void log(std::string line);
    void draw(Canvas&,const Input&,World* world=nullptr,Assets* assets=nullptr,float dt=1.f/60);
private:
    UI ui_;
    std::map<std::string,Command,std::less<>> commands_;
    std::deque<std::string> lines_,history_;
    size_t recall_=0;
    std::string line_;
};
} // namespace px
