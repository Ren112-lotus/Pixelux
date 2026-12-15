#include "gpu_emitters.hpp"
#include <stdexcept>

namespace px::gpu {
namespace {
vec4 rgbf(Color c,float a) {return {(c&255)/255.f,((c>>8)&255)/255.f,((c>>16)&255)/255.f,a};}
void pack(EmitterBlock& u,const GpuEmitter& e,bool restart,double time,float dt) {
    u.emitter={e.origin.x,e.origin.y,e.spread.x,e.spread.y};
    u.velocity={e.velocity.x,e.velocity.y,e.variation.x,e.variation.y};
    u.force={e.acceleration.x,e.acceleration.y,e.turbulence,std::max(.016f,e.lifetime)};
    u.sprite={std::clamp(e.size,1.f,8.f),std::clamp(e.glow,0.f,8.f),e.floor,e.bounce};
    u.particleStart=rgbf(e.start,float(e.start>>24)/255.f);
    u.particleEnd=rgbf(e.end,float(e.end>>24)/255.f);
    u.population={e.count,e.seed,uint32_t(e.collide),uint32_t(restart)};
    u.well={e.attractor.x,e.attractor.y,e.attraction,e.swirl};
    u.trails={std::max(0.f,e.drag),std::clamp(e.trail,0.f,2.f),
              e.endSize<0?u.sprite.x:std::clamp(e.endSize,0.f,8.f),std::clamp(e.twinkle,0.f,1.f)};
    u.clock={float(time),dt,0,0};
}
} // namespace
void EmitterBank::prepare(const Frame& frame,float dt,bool reset) {
    frame.particleCount(); // also checks the legacy field, even if set after emit()
    std::array<const GpuEmitter*,capacity> inputs{};
    std::array<uint64_t,capacity> ids{};
    unsigned count=0;
    auto add=[&](uint64_t id,const GpuEmitter& e) {
        if(!e.count) return;
        if(!(e.timeScale>=0 && e.timeScale<=4))
            throw std::invalid_argument("GPU emitter timeScale must be in [0,4]");
        inputs[count]=&e;
        ids[count++]=id;
    };
    add(0,frame.fx.particles);
    for(auto& group:frame.emitters()) add(group.id,group.settings);

    // Reserve every matching slot before assigning a new ID. Removal and
    // insertion in the same frame must never steal another emitter's state.
    std::array<State,capacity> next{};
    slots_.fill(capacity);
    for(unsigned i=0;i<count;++i) {
        for(unsigned j=0;j<capacity;++j) {
            if(state_[j].count && state_[j].id==ids[i]) {
                slots_[i]=j;
                next[j]=state_[j];
                break;
            }
        }
    }
    unsigned free=0;
    for(unsigned i=0;i<count;++i) {
        if(slots_[i]==capacity) {
            while(next[free].count) ++free;
            slots_[i]=free++;
        }
        const auto& e=*inputs[i];
        auto& dst=next[slots_[i]];
        bool restart=reset || e.restart || e.seed!=dst.seed || e.count!=dst.count;
        float step=restart?0:dt*e.timeScale;
        double time=restart?frame.fx.time:dst.elapsed+step;
        dst={ids[i],e.count,e.seed,time};
        pack(blocks_[i],e,restart,time,step);
    }
    state_=next;
    count_=count;
}
} // namespace px::gpu
