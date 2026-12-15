#include <pixelux/frame.hpp>
#include <stdexcept>

namespace px {
void Frame::begin(Size size, float time) {
    canvas.resize(size);
    canvas.clear(rgb(0));
    lights_.clear();
    emitters_.clear();
    panels_.clear();
    sprites.clear();
    graph.reset();
    backSprites_=0;
    layers_.clear();
    overlayActive_=materialsActive_=viewActive_=false;
    retained_.reset();
    destination={};
    filterBase=false;
    ripples_.clear();
    waves_.clear();
    waveSize_={};
    water_={};
    regions_.clear();
    fx={time};
}
uint32_t Frame::particleCount() const {
    uint64_t total=fx.particles.count;
    for(const auto& e:emitters_) total+=e.settings.count;
    if(total>maxParticles) throw std::length_error("GPU particle budget exceeded (65536 per view)");
    return uint32_t(total);
}
void Frame::emit(uint64_t id,GpuEmitter emitter) {
    if(!id) throw std::invalid_argument("Emitter ID zero belongs to fx.particles");
    if(emitters_.size()>=maxEmitters) throw std::length_error("At most 16 additional GPU emitters per view");
    for(const auto& e:emitters_) if(e.id==id)
        throw std::invalid_argument("Duplicate GPU emitter ID in one view");
    if(emitter.count>maxParticles-particleCount()) throw std::length_error("GPU particle budget exceeded");
    emitters_.push_back({id,emitter});
}
void Frame::overlayEffect(OverlayFX panel) {
    if(panels_.size()>=maxOverlayEffects) throw std::length_error("At most 16 overlay effect regions per view");
    if(panel.region.w<=0 || panel.region.h<=0)
        throw std::invalid_argument("Overlay effect region needs positive dimensions");
    panels_.push_back(panel);
}
void Frame::reflect(Water w) {
    if (w.y < 1 || w.y >= canvas.height() || hasWater())
        throw std::invalid_argument("Invalid waterline or a second capture. Use reflectRegions for several surfaces.");
    flushLayers();
    water_=w;
    backSprites_=sprites.size();
    back_.resize(canvas.size());
    std::swap(back_,canvas);
    canvas.clear();
}
void Frame::reflectRegions(std::span<const WaterRegion> areas) {
    if(areas.empty() || areas.size()>maxWaterRegions)
        throw std::invalid_argument("Expected 1-16 reflection regions");
    std::vector<WaterRegion> regions(areas.begin(),areas.end());
    for(auto& r:regions) {
        if(!r.water.y) r.water.y=r.bounds.y;
        if(r.water.y<=0 || r.water.y>=canvas.height() || r.bounds.w<=0 || r.bounds.h<=0 ||
           int64_t(r.bounds.y)+r.bounds.h<=r.water.y)
            throw std::invalid_argument("Invalid water region or horizon");
        if(r.mask && (!validResolution({r.mask->w,r.mask->h}) ||
           r.mask->pixels.size()!=size_t(r.mask->w)*r.mask->h))
            throw std::invalid_argument("Invalid water alpha mask");
    }
    reflect(regions.front().water);
    regions_=std::move(regions);
}
void Frame::light(Light l) {
    if ((l.radius > 0 || l.kind==LightKind::Directional) && lights_.size()<maxLights)
        lights_.push_back(std::move(l));
}
Layer& Frame::layer(int order) {
    auto [it,created]=layers_.try_emplace(order);
    if(created) it->second.image.resize(canvas.size());
    return it->second;
}
void Frame::flushLayers() {
    for(auto& [order,l]:layers_) if(l.visible) composite(canvas,l.image,l.position,l.style);
    layers_.clear();
    if(viewActive_) view_->flushLayers();
}
Frame& Frame::view(Size resolution,Rect area,float reveal,Color divider) {
    if(viewActive_) throw std::logic_error("At most one offscreen view per frame");
    if(area.w<=0 || area.h<=0 || !std::isfinite(reveal))
        throw std::invalid_argument("Invalid view area or reveal");
    if(!view_ || view_.use_count()!=1) view_=std::make_shared<Frame>();
    view_->begin(resolution,fx.time);
    viewArea_=area;
    viewWidth_=int(std::lround(double(area.w)*std::clamp(reveal,0.f,1.f)));
    viewDivider_=divider;
    viewActive_=true;
    return *view_;
}
Canvas& Frame::overlay(Size size) {
    if(!overlayActive_ || overlay_.size()!=size) {
        overlay_.resize(size);
        overlay_.clear();
    }
    overlayActive_=true;
    return overlay_;
}
void Frame::useSurface(std::shared_ptr<const SurfaceMap> snapshot) {
    if(!snapshot || snapshot->size()!=canvas.size()) throw std::invalid_argument("Static surface size mismatch");
    retained_=std::move(snapshot);
    materialsActive_=false;
}
SurfaceMap& Frame::surface() {
    if(retained_) {surface_=*retained_;retained_.reset();}
    else if(!materialsActive_) surface_.reset(canvas.size());
    materialsActive_=true;
    return surface_;
}
void Frame::ripple(Ripple wave) {
    if (ripples_.size()<maxRipples && wave.width>0 && wave.wavelength>0) ripples_.push_back(wave);
}
void Frame::waves(const WaveField& field) {
    waveSize_=field.size();
    waves_.assign(field.samples().begin(),field.samples().end());
}
} // namespace px
