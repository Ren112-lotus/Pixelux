#pragma once
#include <pixelux/composite.hpp>
#include <pixelux/effects.hpp>
#include <pixelux/batch.hpp>
#include <pixelux/graph.hpp>
#include <map>

namespace px {
struct EmitterInstance {
    uint64_t id;
    GpuEmitter settings;
};

class Frame {
public:
    Canvas canvas;
    Effects fx;
    SpriteBatch sprites;
    std::shared_ptr<const RenderPlan> graph;
    size_t backgroundSprites() const {return backSprites_;}
    void begin(Size size, float time);
    // Layers are composited over canvas in ascending order before reflect() or presentation.
    Layer& layer(int order);
    void flushLayers();
    // Transparent high-resolution overlay. Composited after all post processing.
    Canvas& overlay(Size size);
    const Canvas* overlayImage() const { return overlayActive_?&overlay_:nullptr; }
    // One independent Vulkan render target, drawn into a rectangle of the
    // final output. A partial reveal clips its right edge without scaling.
    // The child owns its own lighting, grade, history and optional overlay.
    Frame& view(Size resolution, Rect area, float reveal=1, Color divider=0);
    const Frame* viewImage() const { return viewActive_?view_.get():nullptr; }
    Rect viewArea() const { return viewArea_; }
    int viewWidth() const { return viewWidth_; }
    Color viewDivider() const { return viewDivider_; }
    Size outputSize() const { return overlayActive_?overlay_.size():canvas.size(); }
    // Optional viewport inside the overlay. A zero size covers the whole target.
    Rect destination{};
    bool filterBase=false;
    SurfaceMap& surface();
    // Share an immutable snapshot across frames. Calling surface() afterwards
    // detaches a writable copy. Replace the snapshot to change static geometry.
    void useSurface(std::shared_ptr<const SurfaceMap> snapshot);
    const std::shared_ptr<const SurfaceMap>& retainedSurface() const {return retained_;}
    const SurfaceMap* materials() const { return retained_?retained_.get():materialsActive_?&surface_:nullptr; }
    // Capture the current canvas. Further drawing appears in front of the water.
    void reflect(Water water);
    void reflectRegions(std::span<const WaterRegion> areas);
    void reflectRegions(std::initializer_list<WaterRegion> areas) {reflectRegions(std::span(areas));}
    std::span<const WaterRegion> waterRegions() const {return regions_;}
    void light(Light source);
    // Re-submit active emitters each frame. A stable nonzero ID preserves
    // particles regardless of submission order. ID 0 belongs to fx.particles.
    void emit(uint64_t id,GpuEmitter emitter);
    std::span<const EmitterInstance> emitters() const {return emitters_;}
    uint32_t particleCount() const;
    // Regions are in final overlay pixels. The last matching region wins.
    void overlayEffect(OverlayFX panel);
    std::span<const OverlayFX> overlayEffects() const {return panels_;}
    void ripple(Ripple wave);
    void waves(const WaveField& field);
    std::span<const Ripple> ripples() const { return ripples_; }
    std::span<const float> waveSamples() const { return waves_; }
    Size waveSize() const { return waveSize_; }
    const Canvas& background() const { return back_; }
    Water water() const { return water_; }
    std::span<const Light> lights() const { return lights_; }
    bool hasWater() const { return water_.y > 0; }
    static constexpr int maxEmitters=16;  // plus fx.particles
    static constexpr uint32_t maxParticles=65536;
    static constexpr int maxOverlayEffects=16; // plus fx.overlay
    static constexpr int maxLights = 96;
    static constexpr int maxRipples = 16;
    static constexpr int maxWaterRegions = 16;
private:
    friend class AdaptiveQuality;
    std::vector<EmitterInstance> emitters_;
    std::vector<OverlayFX> panels_;
    size_t backSprites_=0;
    Canvas back_;
    Canvas overlay_;
    std::shared_ptr<Frame> view_;
    bool viewActive_=false;
    Rect viewArea_{};
    int viewWidth_=0;
    Color viewDivider_=0;
    std::map<int,Layer> layers_;
    SurfaceMap surface_;
    std::shared_ptr<const SurfaceMap> retained_;
    bool materialsActive_=false, overlayActive_=false;
    Size waveSize_{};
    std::vector<float> waves_;
    std::vector<Ripple> ripples_;
    Water water_;
    std::vector<WaterRegion> regions_;
    std::vector<Light> lights_;
};
} // namespace px
