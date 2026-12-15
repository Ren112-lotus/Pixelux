#pragma once
#include <pixelux/canvas.hpp>
#include <functional>
#include <memory>

namespace px {
// A render surface is a per-pixel description of the part visible to lighting.
// Heights use [0,1] (0 is the ground); depth uses [0,1] (0 is the viewer).
struct Surface {
    Vec2 normal{};                     // XY of a unit normal facing the viewer
    float specular=0, height=0;
    Color emission=rgb(0);
    float radiance=0;                  // 0..16
    Color transmission=rgb(0);         // shadow tint, black blocks all light
    float occlusion=0;                 // 0 = no shadow caster
    float depth=.5f;
    uint16_t lightMask=0xffff;
    uint8_t material=0;                // 1..15 index Effects::materials, 0 is the classic response
};
struct SurfaceImages {
    const Sprite* normals=nullptr;     // RG maps to [-1,1]
    const Sprite* emission=nullptr;
    const Sprite* specular=nullptr;    // red channel
    const Sprite* height=nullptr;      // red channel
    const Sprite* depth=nullptr;       // red channel
    const Sprite* mask=nullptr;        // alpha
    const Sprite* material=nullptr;    // red channel, IDs 0..15
};
class SurfaceMap {
public:
    using Packed=std::array<uint32_t,4>;
    void reset(Size size, Surface base={});
    void set(int x,int y,Surface material);
    void fill(Rect region, Surface material);
    void stamp(Rect region,const SurfaceImages& images,Surface base={});
    Surface get(int x,int y) const;
    std::span<const Packed> pixels() const { return {data_.data(),size_t(size_.w)*size_.h}; }
    // A trailing plane of four material IDs per slot is allocated on demand.
    std::span<const Packed> storage() const { return data_; }
    bool hasIDs() const { return data_.size()>size_t(size_.w)*size_.h; }
    uint32_t materialID(size_t index) const;
    Size size() const { return size_; }
private:
    Size size_{};
    std::vector<Packed> data_;
    void assignID(size_t index,uint8_t id);
};

enum class LightKind : uint32_t { Point, Spot, Directional, Area };
struct Light {
    float x=0, y=0, radius=64;
    Color color=rgb(0xffffff);
    float power=1;
    LightKind kind=LightKind::Point;
    Vec2 direction{0,1};                // direction in which light travels
    float angle=60, feather=12;         // spot full angle and soft rim, in degrees
    Vec2 extent{24,8};                  // full width/height of a rectangular emitter
    float elevation=.85f;
    bool shadows=false;
    float softness=0;                   // width of source for shadow rays, in pixels
    uint16_t mask=0xffff;
    float flicker=0, frequency=7, phase=0;
    std::shared_ptr<const Sprite> cookie; // RGBA light projection
};
struct RadianceCascades {
    float strength=0;      // disabled at zero
    int levels=4;          // 1-6, coarser grid doubles spacing and quadruples directions
    int spacing=2;         // first probe spacing in logical pixels
    float interval=4;      // first ray interval in logical pixels
    float falloff=96;      // exponential falloff distance
    float diffuse=.25f;    // bounce from illuminated, non-emitting occluders
    Vec3 sky{};            // incoming RGB when the ray escapes
    bool indirectOnly=false;
    float edgeGuard=0;                // reject probes across solid walls, 0..1
    float saturation=1;
};
struct Lighting {
    Vec3 ambient{1,1,1};
    float occlusion=0, contact=0, indirect=0;
    float occlusionRadius=6, bounceRadius=16;
    int shadowPixel=1;                 // width of a shadow sample, in logical pixels
    int shadowSteps=256;
    float heightScale=24;              // height 1 corresponds to this many logical pixels
    float diffuse=0;                   // 0 keeps hand-painted light response, 1 is Lambert
    bool sdfShadows=false;
    bool showDistance=false;
    RadianceCascades cascades;
    int bands=0;                       // quantize each light's diffuse intensity, 0 = smooth
    float wrap=0;                      // soften the terminator on rounded surfaces
};
struct Atmosphere {
    Color fogColor=rgb(0x95b4d3), sunColor=rgb(0xffdb97);
    Vec2 sun{.3f,.2f};                 // viewport UV
    float volumeLight=0, volumeFog=0, rays=0;
    float distanceFog=0, heightFog=0, fogLine=.62f;
    float scattering=0, cloudShadow=0;
    Vec2 wind{.04f,.01f};
    float scale=1;
    float clouds=0, coverage=.48f, cloudLine=.58f;
    float shafts=0, anisotropy=.42f;
    int samples=10;                   // screen-space cloud and sun integration, 2..32
};
struct Ripple {
    Vec2 center{};
    float radius=12, amplitude=3;
    float width=6, wavelength=7;
};
struct Water {
    int y=0;
    Color tint=rgb(0x154969);
    float opacity=.4f, amplitude=1, shimmerX=-1;
    Color shimmer=rgb(0xffdc98);
    float refraction=0;                // strength of the bend through the water (1 = normal)
    float caustics=0, fresnel=0, viewAngle=55;
    float speed=1, distortion=1, mirrorScale=1.36f;
    float transmission=-1;             // underwater visibility, -1 follows refraction
    float absorption=0, shoreFoam=0;
};
// Damped 2D wave equation. Supply a fixed update step to advance().
class WaveField {
public:
    explicit WaveField(Size size);
    Size size() const { return size_; }
    void disturb(Vec2 center,float radius,float delta);
    void advance(float dt,float speed=34,float damping=1.65f);
    std::span<const float> samples() const { return height_; }
private:
    Size size_;
    std::vector<float> height_,velocity_;
};

struct WaterRegion {
    Rect bounds;     // in logical pixels, positive dimensions
    Water water;     // y=0 inherits bounds.y
    std::shared_ptr<const Sprite> mask;    // stretched to bounds, alpha controls coverage
    std::shared_ptr<const WaveField> wave; // optional independent waves
};

enum class ToneMap : uint32_t { Clamp, Reinhard, ACES, Filmic, Cinema };
enum class Dither : uint32_t { None, Ordered, BlueNoise };
enum class PaletteMode : uint32_t { Off, Nearest, Luminance, IndexedRed };

// Red changes fastest, followed by green and blue, as in the .cube interchange format.
struct Lut3D {
    int edge=0;
    std::vector<Vec3> values;
    Vec3 minimum{},maximum{1,1,1};
    static Lut3D load(const std::filesystem::path& path);
    static Lut3D generate(int edge,const std::function<Vec3(Vec3)>& transform);
    void validate() const;
};
struct Curve {
    std::vector<Vec2> knots;
    float evaluate(float x) const;
};
struct ColorGrade {
    ToneMap toneMap=ToneMap::Clamp;
    float autoExposure=0, middleGray=.35f, adaptation=3;
    Vec3 whiteBalance{1,1,1};
    float temperature=0, contrast=1, saturation=1, vibrance=0, hue=0; // hue in degrees
    Vec3 lift{}, gamma{1,1,1}, gain{1,1,1};
    Vec3 shadows{},highlights{};
    float monochrome=0, sepia=0, invert=0;
    int posterize=0;                    // number of levels per channel
    std::array<Curve,3> curves;
    std::vector<Color> gradient;        // equidistant stops
    float gradientAmount=1;
    std::shared_ptr<const Lut3D> lut;
    float lutAmount=1;
    float toe=.12f, shoulder=.68f, highlightDesaturation=.35f; // Cinema
};
struct Palette {
    std::vector<Color> colors;          // 2..256 colors
    PaletteMode mode=PaletteMode::Off;
    int cycleStart=0, cycleCount=0;
    float cycleHz=0;                    // palette entries per second
    Dither dither=Dither::None;
    float strength=.05f;                // peak to peak
    int bits=8;
};
struct Optics {
    float threshold=.65f, bloomRadius=1, halation=0;
    int bloomPixel=1;
    Vec2 source{.29f,.22f};            // light source UV for flares
    float flare=0, dirt=0, anamorphic=0, aberration=0, lensDistortion=0;
    float dof=0, focus=.5f, bokeh=0, tiltShift=0;
    float motionBlur=0, radialBlur=0, gaussian=0, directionalBlur=0; // Gaussian sigma at 270p, max 16 physical texels
    Vec2 motion{8,0}, direction{1,.25f};
};
struct Pixels {
    int block=1, adaptive=0;             // adaptive block size grows with depth
    float sorting=0, sortThreshold=.15f;
    float resolution=1;                 // 0..1 fraction of logical width and height
    float outline=0, displacement=0, transition=0;
    Color outlineColor=rgb(0x120e24);
};
struct Display {
    float crt=0, scanlines=0, phosphorMask=0, persistence=0, curvature=0;
    float vhs=0, ntsc=0, noise=0, interference=0, lcdGrid=0, ghosting=0;
    float grain=0, scratch=0, flicker=0;
};
struct Distortion {
    float distortion=0, shockwave=0, glitch=0, split=0, datamosh=0;
    float feedback=0, ripple=0, edge=0, sharpen=0, emboss=0, halftone=0;
    float ascii=0, kaleidoscope=0, thermal=0, nightVision=0;
    float haze=0, waveRadius=.29f, waveWidth=.085f;
    Vec2 center{.5f,.5f};
    Vec2 feedbackOffset{1,0};
    int cells=8, sectors=8;
};
struct GpuEmitter {
    uint32_t count=0, seed=0x6493u;     // 0 disables the emitter, max 65,536
    Vec2 origin{}, spread{}, velocity{0,-35}, variation{22,15}, acceleration{0,18};
    float lifetime=2, size=1, glow=1, turbulence=0;
    Color start=rgb(0xffda74),end=rgb(0xe93251);
    float floor=-1, bounce=.5f;
    bool collide=false;
    Vec2 attractor{};
    float attraction=0, swirl=0, drag=0;
    float trail=0, endSize=-1, twinkle=0; // trail duration in seconds
    float timeScale=1;                  // 0 freezes this emitter, accepted range 0..4
    bool restart=false;                 // reset only this emitter for this draw
};
// The canvas behind a transparent surface supplies the refracted image.
struct OpticalMaterial {
    Color tint=rgb(0xffffff);
    float transmission=0, ior=1.5f, roughness=.3f, metallic=0;
    float thickness=8, dispersion=0, frost=0;
    static OpticalMaterial glass(Color tint=rgb(0xc3edff));
    static OpticalMaterial ice(Color tint=rgb(0x96ddff));
};
struct OverlayFX {
    Rect region{};                     // target pixels, empty selects the whole output
    float blur=0, shadow=0, glow=0;
    Color tint=0, glowColor=rgb(0x7beafa);
    Vec2 shadowOffset{2,3};
    float radius=3, dissolve=0;
};
struct Effects {
    float time=0, bloom=0, vignette=0, exposure=1;
    Lighting lighting;
    Atmosphere atmosphere;
    Optics optics;
    ColorGrade grade;
    Palette palette;
    Pixels pixels;
    Display display;
    Distortion warp;
    GpuEmitter particles;
    bool resetHistory=false;            // camera cuts and scene changes
    bool holdHistory=false;             // keep temporal effects still while inspecting a paused frame
    bool hdr=true;                      // preserve values above 1 through lighting and optics
    std::array<OpticalMaterial,16> materials{};
    OverlayFX overlay;
    Vec2 cameraOffset{};               // logical texture offset, after grading, before UI
};
} // namespace px
