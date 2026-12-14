#include "exhibits.hpp"

namespace gallery {
using namespace px;
namespace {
Palette twilight() {
    Palette p;
    p.colors={rgb(0x090d20),rgb(0x171630),rgb(0x202b4c),rgb(0x344768),
        rgb(0x416589),rgb(0x58afaf),rgb(0x895e98),rgb(0x5c376e),
        rgb(0xb45678),rgb(0xe27e83),rgb(0xe5a3b9),rgb(0x863445),
        rgb(0xfb9553),rgb(0xfbd181),rgb(0xffefb8),rgb(0xfffbf2)};
    p.mode=PaletteMode::Nearest;
    return p;
}
void amberLut(ColorGrade& g) {
    static auto lut=std::make_shared<Lut3D>(Lut3D::generate(17,[](Vec3 v) {
        float l=.23f*v.x+.64f*v.y+.13f*v.z;
        float k=std::clamp(l*1.23f-.1f,0.f,1.f);
        k=k*k*(3-2*k);
        Vec3 cool{v.x*.44f,v.y*1.14f+.042f,v.z*.91f+.06f};
        Vec3 gold{v.x*1.21f+.019f,v.y*.93f+.09f,v.z*.69f};
        return Vec3{std::lerp(cool.x,gold.x,k),std::lerp(cool.y,gold.y,k),std::lerp(cool.z,gold.z,k)};
    }));
    g.lut=lut;
}
void motionTarget(Frame& f,float t) {
    // Rapid motion gives the temporal filters something to follow even on a static camera.
    for(int k=0;k<5;++k) {
        float phase=t*4.f+k*1.25664f;
        int x=int(232+142*std::cos(phase)),y=int(123+51*std::sin(phase*2));
        Color c=k%2?rgb(0x4ef3ed):rgb(0xff964f);
        f.canvas.ellipse(x,y,7,7,c);
        f.canvas.ellipse(x,y,3,3,rgb(0xfffce5));
        f.canvas.line(x-11,y,x+11,y,c);
        f.light({float(x),float(y),31,c,.93f});
    }
}
void depthMap(Frame& f) {
    auto& m=f.surface();
    int w=f.canvas.width(),h=f.canvas.height();
    for(int y=0;y<h;y++) {
        Surface s;
        s.depth=std::clamp(1.f-(float(y)/h-.19f)*1.51f,0.f,1.f);
        m.fill({0,y,w,1},s);
    }
    Surface near;
    near.depth=.17f;
    m.fill({302,150,134,58},near);
    for(int i=0;i<70;i++) m.fill({344-i/2,80+i,51+i,1},near);
}
} // namespace

void filters(Frame& f,Id id,bool on,float t) {
    auto& fx=f.fx;
    auto& o=fx.optics;
    auto& g=fx.grade;
    auto& p=fx.pixels;
    auto& d=fx.display;
    auto& w=fx.warp;
    auto& pal=fx.palette;
    if(id==Id::Bloom || id==Id::PixelatedBloom) fx.bloom=0;
    if(id==Id::Vignette) fx.vignette=0;
    if(id==Id::DepthOfField || id==Id::Bokeh || id==Id::AdaptivePixelation) depthMap(f);
    if(id==Id::LCDGhosting || id==Id::PhosphorPersistence || id==Id::Datamoshing ||
       id==Id::TemporalFeedback || id==Id::MotionBlur) motionTarget(f,t);
    if(id==Id::AutoExposure) {
        float daylight=.26f+.69f*(.5f+.5f*std::sin(1.33f*t+2.7f));
        fx.lighting.ambient={daylight,daylight,daylight};
    }
    if(id==Id::ToneMapping) {
        f.light({147,70,89,rgb(0xff9933),3.2f});
        f.light({357,160,101,rgb(0xff6129),2.5f});
    }
    if(id==Id::OrderedDithering || id==Id::BlueNoiseDithering) {
        pal=twilight(); pal.strength=.205f;
    }
    if(id==Id::PaletteCycling) {
        pal=twilight();
        pal.colors={rgb(0x050622),rgb(0x18123a),rgb(0x412d68),rgb(0x7352aa),
            rgb(0x7093cb),rgb(0x60c9d3),rgb(0x55f1bc),rgb(0xffffbc),
            rgb(0xffc14a),rgb(0xff6b64),rgb(0xff548e),rgb(0xffebdf)};
        pal.mode=PaletteMode::Luminance;
    }
    if(id==Id::PixelatedBloom) { fx.bloom=1.28f; o.bloomRadius=1.95f; }
    if(!on) return;

    switch(id) {
    case Id::Bloom: fx.bloom=1.18f; o.bloomRadius=1.9f; o.threshold=.49f; break;
    case Id::Halation: o.halation=1.43f; o.bloomRadius=1.26f; o.threshold=.53f; break;
    case Id::LensFlare: o.flare=1.7f; break;
    case Id::LensDirt: o.dirt=1.7f; break;
    case Id::AnamorphicFlare: o.anamorphic=1.12f; break;
    case Id::ChromaticAberration: o.aberration=1.34f; break;
    case Id::Vignette: fx.vignette=.92f; break;
    case Id::LensDistortion: o.lensDistortion=-.67f; break;
    case Id::DepthOfField: o.dof=1.17f; o.focus=.17f; break;
    case Id::Bokeh: o.bokeh=.94f; o.focus=.86f; break;
    case Id::MotionBlur: o.motionBlur=.89f; o.motion={16,4}; break;
    case Id::RadialBlur: o.radialBlur=.92f; break;
    case Id::GaussianBlur: o.gaussian=3.25f; break;
    case Id::DirectionalBlur: o.direction={.42f,1.f}; o.directionalBlur=.88f; break;
    case Id::TiltShift: o.focus=.69f; o.tiltShift=1.09f; break;
    case Id::ColorGrading:
        g.contrast=1.22f;g.temperature=.24f;g.saturation=1.21f;
        g.shadows={-.014f,.052f,.097f};g.highlights={.15f,.046f,-.09f};break;
    case Id::LUT: amberLut(g); break;
    case Id::PaletteQuantization: pal=twilight();break;
    case Id::ToneMapping: g.toneMap=ToneMap::ACES;break;
    case Id::Exposure: fx.exposure=1.6f;break;
    case Id::AutoExposure: g.autoExposure=1;g.middleGray=.37f;g.adaptation=3;break;
    case Id::WhiteBalance: g.whiteBalance={.74f,1.28f,1.09f};break;
    case Id::ColorTemperature: g.temperature=1.42f;break;
    case Id::Contrast: g.contrast=1.48f;break;
    case Id::Saturation: g.saturation=1.94f;break;
    case Id::Vibrance: g.vibrance=1.9f;break;
    case Id::HueShift: g.hue=103;break;
    case Id::ColorCurves:
        g.curves[0].knots={{0,0},{.24f,.11f},{.67f,.91f},{1,1}};
        g.curves[1].knots={{0,.035f},{.45f,.6f},{1,.98f}};
        g.curves[2].knots={{0,.14f},{.63f,.58f},{1,.85f}};break;
    case Id::LiftGammaGain: g.lift={.011f,.052f,.075f}; g.gamma={1.21f,.97f,.82f}; g.gain={1.31f,1.03f,.91f}; break;
    case Id::SplitToning: g.shadows={-.01f,.094f,.11f};g.highlights={.23f,.057f,-.16f};break;
    case Id::Posterization: g.posterize=5;break;
    case Id::GradientMapping: g.gradient={rgb(0x111331),rgb(0x58399c),rgb(0xe3507f),rgb(0xffb94c),rgb(0xfffbc8)};break;
    case Id::Monochrome: g.monochrome=1;break;
    case Id::Sepia: g.sepia=1;break;
    case Id::ColorInversion: g.invert=1;break;
    case Id::OrderedDithering: pal.dither=Dither::Ordered;break;
    case Id::BlueNoiseDithering: pal.dither=Dither::BlueNoise;break;
    case Id::PaletteMapping:
        pal.mode=PaletteMode::Luminance;
        pal.colors={rgb(0x081526),rgb(0x163649),rgb(0x245b68),rgb(0x3a8c85),
                    rgb(0x7ebc92),rgb(0xc9dd91),rgb(0xfff0a5),rgb(0xffffdd)};break;
    case Id::PaletteCycling: pal.cycleStart=3; pal.cycleCount=8; pal.cycleHz=4;break;
    case Id::PixelatedBloom: o.bloomPixel=7;break;
    case Id::Pixelation: p.block=6;break;
    case Id::AdaptivePixelation: p.adaptive=10;break;
    case Id::PixelSorting: p.sorting=.94f; p.sortThreshold=.22f; break;
    case Id::ColorBitDepth: pal.bits=2;break;
    case Id::ResolutionReduction: p.resolution=.36f;break;
    case Id::PixelOutline: p.outline=1; p.outlineColor=rgb(0x05051a);break;
    case Id::PixelDisplacement: p.displacement=.9f;break;
    case Id::PixelateTransition: p.transition=.5f-.5f*std::cos(t*1.6f);break;
    case Id::CRT: d.crt=1;break;
    case Id::Scanline: d.scanlines=.45f;break;
    case Id::PhosphorMask: d.phosphorMask=1;break;
    case Id::PhosphorPersistence: d.persistence=.98f;break;
    case Id::ScreenCurvature: d.curvature=1.4f;break;
    case Id::VHS: d.vhs=1.05f;break;
    case Id::NTSCArtifact: d.ntsc=1;break;
    case Id::AnalogNoise: d.noise=.28f;break;
    case Id::SignalInterference: d.interference=1;break;
    case Id::LCDGrid: d.lcdGrid=.87f;break;
    case Id::LCDGhosting: d.ghosting=.82f;break;
    case Id::FilmGrain: d.grain=.27f;break;
    case Id::FilmScratch: d.scratch=1;break;
    case Id::FilmFlicker: d.flicker=.24f;break;
    case Id::ScreenDistortion: w.distortion=.77f;break;
    case Id::ShockwaveDistortion: w.shockwave=1;w.waveRadius=.12f+.55f*lake::fract(t*.49f);break;
    case Id::Glitch: w.glitch=.87f;break;
    case Id::RGBSplit: w.split=.88f;break;
    case Id::Datamoshing: w.datamosh=.96f;break;
    case Id::TemporalFeedback: w.feedback=.83f;w.feedbackOffset={3,1};break;
    case Id::ScreenRipple: w.ripple=1.19f;break;
    case Id::EdgeDetection: w.edge=1;break;
    case Id::Sharpen: w.sharpen=1.55f;break;
    case Id::Emboss: w.emboss=1;break;
    case Id::Halftone: w.halftone=1;w.cells=5;break;
    case Id::ASCII: w.ascii=1;w.cells=6;break;
    case Id::Kaleidoscope: w.kaleidoscope=1;w.sectors=7;w.center={.34f,.35f};break;
    case Id::ThermalVision: w.thermal=1;break;
    case Id::NightVision: w.nightVision=1;break;
    default: break; // The 2D shadow example is rendered by observatory().
    }
}
} // namespace gallery
