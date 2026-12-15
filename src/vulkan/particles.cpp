#include "passes.hpp"

namespace px::vk {
void ParticlePass::prepare(PassContext& c,float dt,bool reset) {
    auto& bank=c.target.emitters;
    bank.prepare(c.frame,dt,reset);
    auto blocks=bank.active();
    for(unsigned slot=0;slot<=Frame::maxEmitters;++slot)
        if(!bank.occupied(slot)) c.buffers.release(Role(State+slot));
    if(blocks.empty()) return;
    c.copy(EmitterData,blocks.data(),blocks.size_bytes());
    for(unsigned i=0;i<blocks.size();++i) {
        const auto& e=blocks[i];
        c.buffers.storage(Role(State+bank.slot(i)),32*e.population.x);
        if(c.profile) {
            ++c.profile->activeEmitters;
            c.profile->activeParticles+=e.population.x;
            c.profile->restartedEmitters+=e.population.w;
        }
    }
    // One accumulation image per view. Only state buffers are per emitter.
    auto& accum=c.buffers.storage(Accum,c.bytes*4);
    vkCmdFillBuffer(c.cmd,accum.handle,0,c.bytes*4,0);
}
void ParticlePass::draw(PassContext& c) {
    const auto& bank=c.target.emitters;
    auto blocks=bank.active();
    for(unsigned i=0;i<blocks.size();++i) {
        c.select(int(i));
        c.dispatch(Pass(Sparks+i),Role(State+bank.slot(i)),c.materials,Accum,EmitterData,
                   (blocks[i].population.x+127)/128,1);
    }
    c.select(0);
}
} // namespace px::vk
