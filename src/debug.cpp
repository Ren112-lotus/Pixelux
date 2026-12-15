#include <pixelux/debug.hpp>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <locale>
#include <stdexcept>

namespace px {
Profiler::Profiler(size_t n):capacity_(n) {
    if(!n||n>1000000) throw std::invalid_argument("Invalid trace window");
}
Profiler::Scope::~Scope() {
    *sum_+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start_).count();
}
Profiler::Scope Profiler::zone(std::string label) {return Scope(pending_[std::move(label)]);}
void Profiler::record(const FrameStats& frame) {
    if(history_.size()==capacity_) history_.pop_front();
    history_.push_back(frame);
    for(auto& [name,sum]:pending_) {previous_[name]=sum;sum=0;}
}
FrameSummary Profiler::summary() const {
    FrameSummary s;
    s.samples=history_.size();
    std::vector<double> cpu,gpu;
    double total=0;
    for(auto& f:history_) {
        cpu.push_back(f.updateMs+f.drawMs+f.recordMs);
        s.cpuMean+=cpu.back();
        if(f.gpuMs>=0) {gpu.push_back(f.gpuMs);total+=f.gpuMs;}
        s.peakBytes=std::max(s.peakBytes,f.allocatedBytes);
    }
    auto p95=[](auto& samples){
        size_t k=(samples.size()*95+99)/100-1;
        std::nth_element(samples.begin(),samples.begin()+k,samples.end());
        return samples[k];
    };
    if(!cpu.empty()) {s.cpuMean/=cpu.size();s.cpuP95=p95(cpu);}
    if(!gpu.empty()) {s.gpuMean=total/gpu.size();s.gpuP95=p95(gpu);}
    return s;
}
void Profiler::saveCsv(const std::filesystem::path& path) const {
    std::ofstream out;out.exceptions(std::ios::badbit|std::ios::failbit);
    out.open(path);out.imbue(std::locale::classic());
    out<<"frame,update_ms,draw_ms,record_ms,gpu_ms,secondary_ms,sprites_ms,lighting_ms,indirect_ms,post_ms,present_ms,allocated_bytes,uploaded_bytes,submitted,visible,active_tiles,dispatches,reused_surfaces,reused_fields"
       <<",tick,update_steps,dropped_seconds,active_emitters,active_particles,restarted_emitters,overlay_regions,scheduled_stages";
    for(unsigned i=0;i<renderStageCount;++i) out<<",dispatch_"<<stageName(RenderStage(i));
    out<<'\n';
    for(auto& f:history_) {
        auto& g=f.gpu;
        out<<f.frame<<','<<f.updateMs<<','<<f.drawMs<<','<<f.recordMs<<','<<f.gpuMs<<','
           <<g.secondary<<','<<g.sprites<<','<<g.lighting<<','<<g.indirect<<','<<g.post<<','<<g.present<<','
           <<f.allocatedBytes<<','<<f.uploadedBytes<<','<<f.submitted<<','<<f.visible<<','<<f.activeTiles<<','<<f.dispatches<<','<<f.reusedSurfaces<<','<<f.reusedFields
           <<','<<f.tick<<','<<f.updateSteps<<','<<f.droppedSeconds<<','<<f.activeEmitters<<','<<f.activeParticles
           <<','<<f.restartedEmitters<<','<<f.overlayRegions<<','<<f.scheduledStages;
        for(auto count:f.stageDispatches) out<<','<<count;
        out<<'\n';
    }
    out.close();
}
namespace {
std::string ms(double value) {
    if(value<0) return "n/a";
    std::ostringstream s;s<<std::fixed<<std::setprecision(2)<<value;return s.str();
}
std::string usage(const FrameSummary& s) {
    return "CPU "+ms(s.cpuMean)+" / "+ms(s.cpuP95)+"   GPU "+ms(s.gpuMean)+" / "+ms(s.gpuP95)+" ms   "+
        std::to_string(s.peakBytes/1048576)+" MiB";
}
std::string inspect(World& world,Entity id) {
    auto& t=world.get<Transform>(id);
    auto pos=world.matrix(id).origin;
    return "#"+std::to_string(id.index)+" "+std::string(world.name(id))+
        "   XY "+std::to_string(pos.x)+", "+std::to_string(pos.y)+
        "   angle "+std::to_string(t.rotation)+"   children "+std::to_string(world.children(id).size());
}
}
DebugOverlay::DebugOverlay(Font font):ui_(std::move(font)) {log("help   /   Tab to focus the console");}
void DebugOverlay::log(std::string line) {
    lines_.push_back(std::move(line));
    if(lines_.size()>128) lines_.pop_front();
}
void DebugOverlay::command(std::string name,Command command) {
    if(!command||name.empty()||name.find_first_of(" \t\n")!=name.npos)
        throw std::invalid_argument("Invalid debug command");
    for(auto reserved:{"help","clear","stats","entities","select","move","assets"})
        if(name==reserved) throw std::invalid_argument("Reserved command");
    commands_[std::move(name)]=std::move(command);
}
std::string DebugOverlay::execute(std::string_view line,World* world,Assets* assets) {
    auto n=line.find(' ');
    auto op=line.substr(0,n),args=n==line.npos?std::string_view{}:line.substr(n+1);
    auto run=[&]() -> std::string {
        if(op=="help") {
            std::string result="stats [passes|effects|clock]  entities  select NAME  move X Y  assets  clear";
            for(auto& [name,fn]:commands_) result+="  "+name;
            return result;
        }
        if(op=="stats") {
            if(args.empty()) return usage(profiler.summary());
            if(profiler.history().empty()) return "No frame recorded";
            const auto& s=profiler.history().back();
            std::ostringstream line;
            if(args=="passes") {
                for(unsigned i=0;i<renderStageCount;++i) {
                    auto stage=RenderStage(i);
                    auto bits=RenderStep{stage}.bit()|RenderStep{stage,true}.bit();
                    if(!(bits&s.scheduledStages)) continue;
                    if(line.tellp()>52) {log(line.str());line.str("");}
                    line<<stageName(stage)<<' '<<s.stageDispatches[i]<<"  ";
                }
                log(line.str());
                return std::to_string(s.dispatches)+" compute dispatches across both views";
            }
            if(args=="effects") {
                line<<s.activeParticles<<" particles  "<<s.activeEmitters<<" emitters  "
                    <<s.restartedEmitters<<" restarted  "<<s.overlayRegions<<" UI regions";
                return line.str();
            }
            if(args=="clock") {
                line<<"Tick "<<s.tick<<"  steps "<<s.updateSteps<<"  dropped "<<ms(s.droppedSeconds*1000)<<" ms";
                return line.str();
            }
            return usage(profiler.summary());
        }
        if(op=="clear") {lines_.clear();return {};}
        if(op=="assets" && assets) {
            auto info=assets->inspect();
            for(auto& r:info) {
                auto path=r.file.filename().u8string();
                log(std::string(path.begin(),path.end())+"   "+std::to_string(r.bytes)+" B   rev "+
                    std::to_string(r.revision)+(r.pinned?"   pinned":"")+" "+r.error);
            }
            return std::to_string(info.size())+" resources   "+std::to_string(assets->memoryBytes())+" B";
        }
        if(world && op=="entities") {
            world->each<Transform>([&](Entity e,const auto&){log(inspect(*world,e));});
            return std::to_string(world->size())+" entities";
        }
        if(world && op=="select") {
            selected=world->named(args);
            return world->alive(selected)?inspect(*world,selected):"Entity not found";
        }
        if(world && op=="move") {
            if(!world->alive(selected)) return "Select an entity first";
            std::istringstream s{std::string(args)};Vec2 p;std::string trailing;
            if(!(s>>p.x>>p.y)||s>>trailing||!std::isfinite(p.x)||!std::isfinite(p.y)) return "move X Y";
            world->get<Transform>(selected).position=p;
            return inspect(*world,selected);
        }
        auto it=commands_.find(op);
        if(it!=commands_.end()) return it->second(args);
        return "Unknown or unavailable command";
    };
    std::string result;
    try {result=run();} catch(const std::exception& e) {result=e.what();}
    if(!result.empty()) log(result);
    return result;
}
void DebugOverlay::draw(Canvas& c,const Input& input,World* world,Assets* assets,float dt) {
    if(!visible) return;
    auto& ui=ui_;
    if(input.pressed(Key::Up) && recall_>0) line_=history_[--recall_];
    if(input.pressed(Key::Down) && recall_<history_.size())
        line_=++recall_<history_.size()?history_[recall_]:"";
    bool submit=input.pressed(Key::Enter) && input.preedit.empty();
    ui.begin(c,input,{},dt);
    Rect panel{0,0,std::min(c.width(),690),std::min(c.height(),336)};
    int width=panel.w;
    ui.panel(panel,rgb(0x081120,238));
    ui.theme.fontSize=17;
    int y=5;
    auto row=[&](std::string_view text,Color color=rgb(0xdce9ff)) {
        if(y+19>panel.h-36) return;
        ui.theme.text=color;ui.label({4,y,width-8,19},text);y+=19;
    };
    row("FRAME   mean / p95     "+usage(profiler.summary()),rgb(0x83ebda));
    if(panel.h>=175) {
        int x=10;
        auto& h=profiler.history();
        auto start=h.size()>size_t(std::max(width-20,0))?h.size()-(width-20):0;
        ui.panel({10,y+24,width-20,1},rgb(0x6d5363));
        for(size_t i=start;i<h.size();++i,++x) {
            auto dot=[&](double cost,Color color) {
                int height=int(std::clamp(cost*1.5,0.,48.));
                ui.panel({x,y+48-height,1,2},color);
            };
            dot(h[i].updateMs+h[i].drawMs+h[i].recordMs,rgb(0x75fce0));
            if(h[i].gpuMs>=0) dot(h[i].gpuMs,rgb(0xffc26d));
        }
        y+=54;
        if(!h.empty()) {
            auto& g=h.back().gpu;
            row("GPU   sprites "+ms(g.sprites)+"   light "+ms(g.lighting)+"   indirect "+ms(g.indirect)+
                "   post "+ms(g.post)+"   present "+ms(g.present),rgb(0xffc26d));
            const auto& s=h.back();
            row("DRAW   "+std::to_string(s.dispatches)+" dispatches    "+std::to_string(s.activeParticles)+
                " particles    "+std::to_string(s.activeEmitters)+" emitters    "+
                std::to_string(s.overlayRegions)+" UI regions",rgb(0xb5d5f4));
        }
        std::string cpu="CPU";
        for(auto& [name,cost]:profiler.zones()) cpu+="   "+name+" "+ms(cost);
        if(cpu.size()>3) row(cpu);
        if(world && world->alive(selected)) row(inspect(*world,selected),rgb(0xcda6ff));
    }
    int room=std::max(0,(panel.h-36-y)/19);
    for(int i=std::max(0,int(lines_.size())-room);i<int(lines_.size());++i) row(lines_[i]);
    ui.theme.text=rgb(0xffffff);
    ui.focus(1);
    ui.field(1,{8,panel.h-32,std::max(1,width-16),26},line_,512);
    ui.end();
    if(submit && !line_.empty()) {
        history_.push_back(line_);
        if(history_.size()>64) history_.pop_front();
        recall_=history_.size();
        execute(line_,world,assets);
        line_.clear();
    }
}
} // namespace px
