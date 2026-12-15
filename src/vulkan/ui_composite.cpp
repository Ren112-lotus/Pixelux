#include "passes.hpp"

namespace px::vk {
void UICompositePass::prepare(PassContext& c) {
    auto& target=c.target;
    target.output=c.frame.outputSize();
    target.screen=Ldr;
    if(auto* overlay=c.frame.overlayImage()) {
        c.copy(HighDpi,overlay->data().data(),overlay->data().size_bytes());
        if(c.profile) c.profile->overlayRegions+=uint32_t(c.frame.overlayEffects().size());
    }
    if(c.has(Stage::Composite)) {
        c.buffers.storage(Final,size_t(target.output.w)*target.output.h*sizeof(Color),true);
        target.screen=Final;
    }
}
void UICompositePass::draw(PassContext& c,const Target* inset) {
    const Buffer* image=inset?&inset->buffers[inset->screen]:nullptr;
    auto output=c.target.output;
    c.dispatch(CompositeUI,Ldr,c.frame.overlayImage()?HighDpi:Empty,Empty,Final,
               (output.w+7)/8,(output.h+7)/8,image);
}
} // namespace px::vk
