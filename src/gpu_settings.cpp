#include "gpu_settings.hpp"
#include <bit>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace px::gpu {
namespace {
constexpr float radians=std::numbers::pi_v<float>/180.f;
vec4 rgbf(Color c,float a=0.f) { return {(c&255)/255.f,((c>>8)&255)/255.f,((c>>16)&255)/255.f,a}; }
template<class T> void packPanel(T& u,const OverlayFX& panel) {
    u.panel={float(panel.region.x),float(panel.region.y),float(panel.region.w),float(panel.region.h)};
    u.panelEffects={std::clamp(panel.blur,0.f,24.f),std::clamp(panel.shadow,0.f,1.f),
                    std::clamp(panel.glow,0.f,4.f),std::clamp(panel.dissolve,0.f,1.f)};
    u.panelTint=rgbf(panel.tint,(panel.tint>>24)/255.f);
    u.panelGlow=rgbf(panel.glowColor,(panel.glowColor>>24)/255.f);
    u.panelShape={panel.shadowOffset.x,panel.shadowOffset.y,std::clamp(panel.radius,1.f,32.f),0};
}
vec4 v4(Vec3 v,float w=0.f) { return {v.x,v.y,v.z,w}; }
uint32_t word(float x) { return std::bit_cast<uint32_t>(x); }
unsigned byte(float x) { return unsigned(std::lround(std::clamp(x,0.f,1.f)*255)); }

// Toroidal void-and-cluster rank ordering. At every threshold the most dispersed
// pixels are occupied. The half-populated mask is first relaxed by exchanging
// the densest occupied cell and the emptiest unoccupied cell.
const std::array<uint32_t,4096>& blueRanks() {
    static const auto ranks=[] {
        constexpr int side=64, n=side*side;
        std::array<uint32_t,n> order{},out{};
        std::array<float,n> density{};
        std::array<bool,n> occupied{};
        uint32_t state=0x469baec3u;
        for(unsigned i=0;i<n;++i) {
            state^=state<<13; state^=state>>17; state^=state<<5;
            unsigned j=state%(i+1);
            order[i]=order[j];
            order[j]=i;
        }
        struct Tap { int dx,dy; float weight; };
        std::vector<Tap> kernel;
        for(int y=-7;y<=7;++y) for(int x=-7;x<=7;++x)
            kernel.push_back({x,y,std::exp(-float(x*x+y*y)/(2*1.55f*1.55f))});
        auto change=[&](int p,bool set) {
            occupied[p]=set;
            for(auto k:kernel) {
                int x=(p%side+k.dx+side)%side,y=(p/side+k.dy+side)%side;
                density[y*side+x]+=(set?1.f:-1.f)*k.weight;
            }
        };
        auto select=[&](bool crowded) {
            int best=-1;
            for(int i=0;i<n;++i) if(occupied[i]==crowded &&
                (best<0 || (crowded?density[i]>density[best]:density[i]<density[best]))) best=i;
            return best;
        };
        for(int i=0;i<n/2;++i) change(int(order[i]),true);
        for(int i=0;i<n;++i) {
            int a=select(true); change(a,false);
            int b=select(false); change(b,true);
            if(a==b) break;
        }
        auto half=occupied;
        auto field=density;
        for(int rank=n/2-1;rank>=0;--rank) {
            int p=select(true);
            out[p]=uint32_t(rank); change(p,false);
        }
        occupied=half; density=field;
        for(int rank=n/2;rank<n;++rank) {
            int p=select(false);
            out[p]=uint32_t(rank); change(p,true);
        }
        return out;
    }();
    return ranks;
}

// Color table layout, in uints: palette [0,256), curves [256,512),
// gradient [512,768), blue noise [768,4864), then RGB float LUT triples.
void colorTables(std::vector<uint32_t>& table,const ColorGrade& grade,const Palette& pal,Settings& u) {
    bool curves=std::any_of(grade.curves.begin(),grade.curves.end(),[](auto& c){return !c.knots.empty();});
    if(pal.mode!=PaletteMode::Off && (pal.colors.size()<2 || pal.colors.size()>256))
        throw std::invalid_argument("Select 2..256 palette colors");
    if(pal.cycleCount<0 || pal.cycleStart<0 || (pal.cycleCount>0 &&
       int64_t(pal.cycleStart)+pal.cycleCount>int64_t(pal.colors.size())))
        throw std::invalid_argument("Palette cycle outside the palette");
    if(pal.bits<1 || pal.bits>8) throw std::invalid_argument("Use 1..8 color bits per channel");
    u.palette={uint32_t(pal.colors.size()),uint32_t(pal.mode),uint32_t(pal.cycleStart),uint32_t(pal.cycleCount)};
    u.quantize={pal.cycleHz,float(pal.dither),pal.strength,float(pal.bits)};
    u.tables={float(curves),grade.gradient.empty()?0.f:grade.gradientAmount,0,0};
    table.clear();
    if(!curves && grade.gradient.empty() && !grade.lut && pal.mode==PaletteMode::Off &&
       pal.dither!=Dither::BlueNoise) return;
    table.resize(pal.dither==Dither::BlueNoise || grade.lut?4864:768);
    if(pal.mode!=PaletteMode::Off) std::copy(pal.colors.begin(),pal.colors.end(),table.begin());
    if(curves) for(int i=0;i<256;++i) {
        float x=i/255.f;
        table[256+i]=byte(grade.curves[0].evaluate(x)) | (byte(grade.curves[1].evaluate(x))<<8)
                 | (byte(grade.curves[2].evaluate(x))<<16);
    }
    if(!grade.gradient.empty()) for(int i=0;i<256;++i) {
        float p=i/255.f*(grade.gradient.size()-1);
        size_t j=std::min(size_t(p),grade.gradient.size()-1);
        table[512+i]=mix(grade.gradient[j],grade.gradient[std::min(j+1,grade.gradient.size()-1)],p-j);
    }
    if(pal.dither==Dither::BlueNoise) {
        const auto& noise=blueRanks();
        std::copy(noise.begin(),noise.end(),table.begin()+768);
    }
    if(grade.lut) {
        const auto& l=*grade.lut;
        l.validate();
        u.tables.z=float(l.edge);
        u.tables.w=grade.lutAmount;
        u.lutMin=v4(l.minimum);
        u.lutScale={1/(l.maximum.x-l.minimum.x),1/(l.maximum.y-l.minimum.y),1/(l.maximum.z-l.minimum.z),0};
        table.reserve(4864+l.values.size()*3);
        for(auto c:l.values) {
            table.push_back(word(c.x)); table.push_back(word(c.y)); table.push_back(word(c.z));
        }
    }
}
} // namespace

void SettingsUpload::prepare(const Frame& frame,float dt,bool reset,bool hasHistory) {
    const auto& fx=frame.fx;
    const auto& light=fx.lighting;
    const auto& fog=fx.atmosphere;
    const auto& o=fx.optics;
    const auto& g=fx.grade;
    const auto& p=fx.pixels;
    const auto& d=fx.display;
    const auto& w=fx.warp;
    auto water=frame.water();
    auto& u=data;
    u={};
    u.ambient=v4(light.ambient,light.diffuse);
    u.shading={light.occlusion,light.contact,light.indirect,std::max(.01f,light.heightScale)};
    u.reach={std::max(1.f,light.occlusionRadius),std::max(1.f,light.bounceRadius),
             float(std::clamp(light.shadowPixel,1,128)),float(std::clamp(light.shadowSteps,1,1024))};
    u.scene={frame.materials()!=nullptr,uint32_t(frame.ripples().size()),
             uint32_t(frame.waveSize().w),uint32_t(frame.waveSize().h)};
    u.waterParams={water.refraction,water.caustics,water.fresnel,water.viewAngle*radians};
    u.waterMotion={water.speed,water.distortion,water.mirrorScale,
                   water.transmission<0 ? water.refraction : water.transmission};
    u.fogColor=rgbf(fog.fogColor); u.sunColor=rgbf(fog.sunColor);
    u.volume={fog.volumeLight,fog.volumeFog,fog.rays,fog.scattering};
    u.fog={fog.distanceFog,fog.heightFog,fog.fogLine,fog.cloudShadow};
    u.sky={fog.sun.x,fog.sun.y,fog.wind.x,fog.wind.y};
    u.world={fog.scale,dt,float(reset),hasHistory ? (fx.holdHistory?2.f:1.f) : 0.f};
    u.lens={o.threshold,std::max(.1f,o.bloomRadius),float(std::clamp(o.bloomPixel,1,128)),o.halation};
    u.flare={o.flare,o.dirt,o.anamorphic,o.aberration};
    u.focus={o.dof,o.focus,o.bokeh,o.tiltShift};
    u.blur={o.motionBlur,o.radialBlur,o.gaussian,o.directionalBlur};
    u.vectors={o.motion.x,o.motion.y,o.direction.x,o.direction.y};
    u.optics={o.source.x,o.source.y,o.lensDistortion,float(fx.hdr)};
    u.meter={g.autoExposure,g.middleGray,g.adaptation,float(g.toneMap)};
    u.balance=v4(g.whiteBalance,g.temperature);
    u.grade={g.contrast,g.saturation,g.vibrance,g.hue*radians};
    u.lift=v4(g.lift); u.gammaPower=v4(g.gamma); u.gain=v4(g.gain);
    u.shadows=v4(g.shadows); u.highlights=v4(g.highlights);
    u.tinting={g.monochrome,g.sepia,g.invert,float(g.posterize)};
    colorTables(colorData,g,fx.palette,u);
    u.blocks={float(std::max(1,p.block)),float(p.adaptive),std::clamp(p.resolution,.001f,1.f),p.transition};
    u.pixelFX={p.outline,p.displacement,p.sorting,p.sortThreshold};
    u.outlineColor=rgbf(p.outlineColor);
    u.crt={d.crt,d.scanlines,d.phosphorMask,d.persistence};
    u.analog={d.curvature,d.vhs,d.ntsc,d.noise};
    u.physical={d.interference,d.lcdGrid,d.ghosting,d.grain};
    u.film={d.scratch,d.flicker,0,0};
    u.warp={w.distortion,w.shockwave,w.glitch,w.split};
    u.temporal={w.datamosh,w.feedback,w.feedbackOffset.x,w.feedbackOffset.y};
    u.edges={w.ripple,w.edge,w.sharpen,w.emboss};
    u.pattern={w.halftone,w.ascii,w.kaleidoscope,w.haze};
    u.vision={w.thermal,w.nightVision,float(std::clamp(w.cells,2,64)),float(std::clamp(w.sectors,2,64))};
    u.shock={w.center.x,w.center.y,w.waveRadius,std::max(.0001f,w.waveWidth)};
    packPanel(u,fx.overlay);
    for(const auto& panel:frame.overlayEffects()) packPanel(u.panels[u.regionInfo.x++],panel);
    u.population.x=frame.particleCount();
    u.subpixel={fx.cameraOffset.x,fx.cameraOffset.y,0,0};
    u.cloudLayers={std::clamp(fog.clouds,0.f,1.f),std::clamp(fog.coverage,0.f,1.f),
                   fog.cloudLine,float(std::clamp(fog.samples,2,32))};
    u.scattering={std::clamp(fog.shafts,0.f,4.f),std::clamp(fog.anisotropy,-.88f,.88f),0,0};
    u.cinema={std::clamp(g.toe,0.f,1.f),std::clamp(g.shoulder,.05f,1.f),
              std::clamp(g.highlightDesaturation,0.f,1.f),0};
    u.waterDetail[0]={water.absorption,water.shoreFoam,0,0};
    for(size_t i=1;i<fx.materials.size();++i) {
        auto& m=fx.materials[i];
        u.coating[i]={std::clamp(m.transmission,0.f,1.f),std::clamp(m.ior,1.f,3.f),
                      std::clamp(m.roughness,0.f,1.f),std::clamp(m.metallic,0.f,1.f)};
        u.crystal[i]={std::clamp(m.thickness,0.f,256.f),std::clamp(m.dispersion,0.f,1.f),
                      std::clamp(m.frost,0.f,1.f),0};
        u.absorption[i]=rgbf(m.tint);
    }
    if(frame.overlayImage() || frame.viewImage()) {
        auto size=frame.outputSize();
        u.outputInfo={unsigned(size.w),unsigned(size.h),uint32_t(frame.filterBase),uint32_t(frame.overlayImage()!=nullptr)};
        auto target=frame.destination;
        if(target.w<1 || target.h<1) target={0,0,size.w,size.h};
        u.target={float(target.x),float(target.y),float(target.w),float(target.h)};
    }
    u.viewInfo={};
    if(auto* view=frame.viewImage()) {
        auto r=frame.viewArea();
        auto s=view->outputSize();
        u.viewArea={float(r.x),float(r.y),float(r.w),float(r.h)};
        u.viewInfo={unsigned(s.w),unsigned(s.h),unsigned(frame.viewWidth()),frame.viewDivider()};
    }

    worldData.clear();
    for(float sample:frame.waveSamples()) worldData.push_back(word(sample));
    for(auto& area:frame.waterRegions()) {
        auto& dst=u.pools[u.waters.x++];
        auto r=area.bounds;
        auto& w=area.water;
        u.waterDetail[u.waters.x]={w.absorption,w.shoreFoam,0,0};
        dst.bounds={float(r.x),float(r.y),float(r.w),float(r.h)};
        dst.motion={w.speed,w.distortion,w.mirrorScale,w.transmission<0?w.refraction:w.transmission};
        dst.params={w.refraction,w.caustics,w.fresnel,w.viewAngle*radians};
        dst.values={float(w.y),w.opacity,w.amplitude,w.shimmerX};
        dst.colors={w.tint,w.shimmer,0,0};
        dst.grid={0,u.scene.z,u.scene.w,0};
        if(area.mask) {
            auto& m=*area.mask;
            dst.colors.z=uint32_t(worldData.size());
            dst.colors.w=uint32_t(m.w)|(uint32_t(m.h)<<16);
            for(size_t i=0;i<m.pixels.size();++i) {
                if(i%4==0) worldData.push_back(0);
                worldData.back()|=(m.pixels[i]>>24)<<((i%4)*8);
            }
        }
        if(area.wave) {
            auto s=area.wave->size();
            dst.grid={uint32_t(worldData.size()),uint32_t(s.w),uint32_t(s.h),0};
            for(float sample:area.wave->samples()) worldData.push_back(word(sample));
        }
        if(worldData.size()>32*1024*1024) throw std::length_error("Reflection data exceeds 128 MiB");
    }
    size_t index=0;
    for(const auto& l:frame.lights()) {
        auto& dst=u.lights[index++];
        float phase=fx.time*l.frequency+l.phase;
        float power=l.power*(1+l.flicker*(.62f*std::sin(phase)+.38f*std::sin(2.73f*phase+1.19f)));
        dst.position={l.x,l.y,std::max(.001f,l.radius),std::max(0.f,power)};
        dst.tint=rgbf(l.color,l.elevation);
        auto dir=length(l.direction)>.001f?normalized(l.direction):Vec2{0,1};
        float half=std::clamp(l.angle*.5f,.05f,179.9f);
        dst.cone={dir.x,dir.y,std::cos(half*radians),std::cos(std::clamp(half-l.feather,0.f,half)*radians)};
        dst.shape={std::abs(l.extent.x)*.5f,std::abs(l.extent.y)*.5f,std::max(0.f,l.softness),0};
        dst.options={uint32_t(l.kind),l.mask,uint32_t(l.shadows),0};
        if(l.cookie) {
            const Sprite& texture=*l.cookie;
            if(texture.w<1 || texture.h<1 || texture.pixels.size()!=size_t(texture.w)*texture.h)
                throw std::invalid_argument("Invalid light cookie");
            dst.options.w=uint32_t(worldData.size()+1);
            for(int y=0;y<64;y++) for(int x=0;x<64;x++)
                worldData.push_back(texture.pixels[size_t(y)*texture.h/64*texture.w+size_t(x)*texture.w/64]);
        }
    }
    auto& rc=light.cascades;
    if(rc.strength>0 && (rc.levels<1 || rc.levels>6 || rc.spacing<1 || rc.spacing>32 ||
       !(rc.interval>0 && rc.interval<=8192) || !(rc.falloff>0) || !std::isfinite(rc.strength)))
        throw std::invalid_argument("Invalid radiance cascades configuration");
    u.distanceField={uint32_t(worldData.size()),uint32_t(light.sdfShadows),
                     rc.strength>0?uint32_t(rc.levels):0u,uint32_t(rc.spacing)};
    u.radiance={rc.strength,rc.interval,rc.falloff,std::clamp(rc.diffuse,0.f,1.f)};
    u.skyRadiance=v4(rc.sky,float(rc.indirectOnly));
    u.lightArt={std::clamp(rc.edgeGuard,0.f,1.f),std::clamp(rc.saturation,0.f,4.f),
                float(std::clamp(light.bands,0,64)),std::clamp(light.wrap,0.f,1.f)};
    uint32_t ids=frame.materials() && frame.materials()->hasIDs();
    u.diagnostics={uint32_t(light.showDistance),ids,ids,0};
    index=0;
    for(auto ring:frame.ripples()) {
        u.rings[index++]={{ring.center.x,ring.center.y,ring.radius,ring.amplitude},
                          {ring.width,ring.wavelength,0,0}};
    }

}
} // namespace px::gpu
