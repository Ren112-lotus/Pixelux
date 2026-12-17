#include <pixelux/performance.hpp>

namespace px {
namespace {
struct Metric {
    std::vector<double> values;
    double total=0,peak=0;
    void add(double ms) {
        if(ms<0 || !std::isfinite(ms)) return;
        values.push_back(ms);
        total+=ms;
        peak=std::max(peak,ms);
    }
    double mean() const {return values.empty()?0:total/values.size();}
    Json stats() {
        if(values.empty()) return nullptr;
        const size_t i=values.size()-1-values.size()/20;
        std::nth_element(values.begin(),values.begin()+i,values.end());
        return {{"meanMs",mean()},{"p95Ms",values[i]},{"maxMs",peak},{"samples",values.size()}};
    }
};
}
Json performanceReport(const std::deque<FrameStats>& frames,double budget) {
    if(!std::isfinite(budget) || budget<=0) throw std::invalid_argument("Invalid frame budget");
    Metric cpu,gpu;
    std::map<std::string,Metric> zones;
    uint64_t peak=0,uploads=0,slow=0,worst=0;
    double longest=0;
    for(const auto& f:frames) {
        const auto total=f.updateMs+f.drawMs+f.recordMs;
        cpu.add(total);
        gpu.add(f.gpuMs);
        zones["update"].add(f.updateMs);
        zones["draw"].add(f.drawMs);
        zones["record"].add(f.recordMs);
        zones["gpu.secondary"].add(f.gpu.secondary);
        zones["gpu.sprites"].add(f.gpu.sprites);
        zones["gpu.lighting"].add(f.gpu.lighting);
        zones["gpu.indirect"].add(f.gpu.indirect);
        zones["gpu.post"].add(f.gpu.post);
        zones["gpu.present"].add(f.gpu.present);
        peak=std::max(peak,f.allocatedBytes);
        uploads=std::max(uploads,f.uploadedBytes);
        if(std::max(total,f.gpuMs)>budget) ++slow;
        if(std::max(total,f.gpuMs)>longest) {longest=std::max(total,f.gpuMs);worst=f.tick;}
    }
    Json ranked=Json::array();
    for(auto& [name,value]:zones) if(value.peak>0) {
        auto row=value.stats();
        row["stage"]=name;
        ranked.push_back(std::move(row));
    }
    std::stable_sort(ranked.begin(),ranked.end(),[](const Json& a,const Json& b) {
        return a.at("meanMs")>b.at("meanMs");
    });
    Json report={{"samples",frames.size()},{"budgetMs",budget},{"overBudget",slow},
                 {"cpu",cpu.stats()},{"gpu",gpu.stats()},{"stages",std::move(ranked)},
                 {"peakAllocatedBytes",peak},{"peakUploadedBytes",uploads}};
    if(!frames.empty()) {
        report["worstTick"]=worst;
        report["droppedSeconds"]=frames.back().droppedSeconds;
        report["limitingSide"]=gpu.values.empty()?"cpu-only":cpu.mean()>=gpu.mean()?"cpu":"gpu";
    }
    return report;
}
} // namespace px
