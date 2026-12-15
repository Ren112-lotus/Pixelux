#include <pixelux/effects.hpp>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace px {
namespace {
uint32_t u8(float x) { return uint32_t(std::round(std::clamp(x,0.f,1.f)*255.f)); }
SurfaceMap::Packed pack(Surface m) {
    if(m.material>15) throw std::invalid_argument("Material ID must be in [0,15]");
    auto normal=[](float v) {return uint32_t(128+std::lround(std::clamp(v,-1.f,1.f)*127));};
    uint32_t a=normal(m.normal.x) | normal(m.normal.y)<<8 | u8(m.specular)<<16 | u8(m.height)<<24;
    return {a,alpha(m.emission,u8(m.radiance/16.f)),alpha(m.transmission,u8(m.occlusion)),
            uint32_t(std::round(std::clamp(m.depth,0.f,1.f)*65535.f)) | (uint32_t(m.lightMask)<<16)};
}
Color sample(const Sprite& img,int x,int y,int w,int h) {
    if(img.w<1 || img.h<1 || img.pixels.size()!=size_t(img.w)*img.h)
        throw std::invalid_argument("Invalid material image");
    int u=int(int64_t(x)*img.w/w), v=int(int64_t(y)*img.h/h);
    return img.pixels[v*img.w+u];
}
bool finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
} // namespace

OpticalMaterial OpticalMaterial::glass(Color tint) {
    return {tint,.96f,1.52f,.08f,0,12,.07f,0};
}
OpticalMaterial OpticalMaterial::ice(Color tint) {
    return {tint,.9f,1.31f,.37f,0,16,.12f,.56f};
}
void SurfaceMap::reset(Size size,Surface base) {
    if(!validResolution(size)) throw std::invalid_argument("Invalid material map extent");
    auto value=pack(base);
    size_t n=size_t(size.w)*size.h;
    data_.assign(n,value);
    size_=size;
    if(base.material) data_.resize(n+(n+3)/4,{base.material,base.material,base.material,base.material});
}
uint32_t SurfaceMap::materialID(size_t index) const {
    auto n=size_t(size_.w)*size_.h;
    return index<n && hasIDs()?data_[n+index/4][index%4]:0;
}
void SurfaceMap::assignID(size_t index,uint8_t id) {
    auto n=size_t(size_.w)*size_.h;
    if(id && !hasIDs()) data_.resize(n+(n+3)/4);
    if(hasIDs()) data_[n+index/4][index%4]=id;
}
void SurfaceMap::set(int x,int y,Surface mat) {
    if(unsigned(x)<unsigned(size_.w) && unsigned(y)<unsigned(size_.h)) {
        size_t index=size_t(y)*size_.w+x;
        data_[index]=pack(mat);
        if(mat.material || hasIDs()) assignID(index,mat.material);
    }
}
void SurfaceMap::fill(Rect r,Surface mat) {
    if(r.w<=0 || r.h<=0) return;
    int start=std::max(0,r.x),end=int(std::min<int64_t>(size_.w,int64_t(r.x)+r.w));
    if(start>=end) return;
    auto value=pack(mat);
    for(int y=std::max(0,r.y); y<std::min<int64_t>(size_.h,int64_t(r.y)+r.h); ++y) {
        std::fill_n(data_.data()+y*size_.w+start,end-start,value);
        if(mat.material || hasIDs())
            for(int x=start;x<end;++x) assignID(size_t(y)*size_.w+x,mat.material);
    }
}
void SurfaceMap::stamp(Rect r,const SurfaceImages& maps,Surface base) {
    if(r.w<=0 || r.h<=0) return;
    for(int y=std::max(0,r.y); y<std::min<int64_t>(size_.h,int64_t(r.y)+r.h); ++y) {
        for(int x=std::max(0,r.x); x<std::min<int64_t>(size_.w,int64_t(r.x)+r.w); ++x) {
            auto lookup=[&](const Sprite* image){return sample(*image,x-r.x,y-r.y,r.w,r.h);};
            if(maps.mask && !(lookup(maps.mask)>>24)) continue;
            Surface m=base;
            if(maps.normals) {
                Color n=lookup(maps.normals);
                m.normal={((n&255)-128.f)/127.f,(((n>>8)&255)-128.f)/127.f};
            }
            if(maps.emission) {
                m.emission=lookup(maps.emission);
                m.radiance=(base.radiance>0?base.radiance:1.f)*float(m.emission>>24)/255;
            }
            if(maps.specular) m.specular=(lookup(maps.specular)&255)/255.f;
            if(maps.height) m.height=(lookup(maps.height)&255)/255.f;
            if(maps.depth) m.depth=(lookup(maps.depth)&255)/255.f;
            if(maps.material) m.material=uint8_t(lookup(maps.material)&255);
            set(x,y,m);
        }
    }
}
Surface SurfaceMap::get(int x,int y) const {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) return {};
    auto [a,b,c,d]=data_[y*size_.w+x];
    return {{((a&255)-128.f)/127.f,(((a>>8)&255)-128.f)/127.f},
            ((a>>16)&255)/255.f,(a>>24)/255.f,alpha(b,255),(b>>24)*16.f/255.f,
            alpha(c,255),(c>>24)/255.f,(d&65535)/65535.f,uint16_t(d>>16),uint8_t(materialID(size_t(y)*size_.w+x))};
}

WaveField::WaveField(Size size):size_(size) {
    if(!validResolution(size) || size.w<3 || size.h<3)
        throw std::invalid_argument("Wave field needs a grid at least 3 x 3");
    height_.resize(size_t(size.w)*size.h);
    velocity_.resize(height_.size());
}
void WaveField::disturb(Vec2 center,float radius,float delta) {
    if(radius<=0) return;
    for(int y=std::max(1,int(center.y-radius));y<std::min(float(size_.h-1),center.y+radius);++y)
        for(int x=std::max(1,int(center.x-radius));x<std::min(float(size_.w-1),center.x+radius);++x) {
            float distance=length(Vec2{float(x),float(y)}-center)/radius;
            if(distance<1) height_[y*size_.w+x]+=delta*(.5f+.5f*std::cos(3.14159265f*distance));
        }
}
void WaveField::advance(float dt,float speed,float damping) {
    if(!(dt>0) || !(speed>=0)) return;
    // Limit the Courant number in 2D. Allocate no memory during a step.
    int n=std::max(1,int(std::ceil(speed*dt/.65f)));
    float step=dt/n,k=step*speed*speed,loss=std::exp(-std::max(0.f,damping)*step);
    int w=size_.w;
    for(int i=0;i<n;++i) {
        for(int y=1;y<size_.h-1;++y) for(int x=1;x<w-1;++x) {
            int p=w*y+x;
            float laplacian=height_[p-1]+height_[p+1]+height_[p-w]+height_[p+w]-4*height_[p];
            velocity_[p]=(velocity_[p]+k*laplacian)*loss;
        }
        for(size_t p=w+1;p<height_.size()-w-1;++p) height_[p]+=velocity_[p]*step;
    }
}

void Lut3D::validate() const {
    if(edge<2 || edge>65 || values.size()!=size_t(edge)*edge*edge || !finite(minimum) || !finite(maximum)
       || maximum.x<=minimum.x || maximum.y<=minimum.y || maximum.z<=minimum.z)
        throw std::invalid_argument("A 3D LUT needs 2..65 samples per axis and a valid domain");
    if(!std::all_of(values.begin(),values.end(),finite))
        throw std::invalid_argument("Non-finite LUT sample");
}
Lut3D Lut3D::generate(int n,const std::function<Vec3(Vec3)>& transform) {
    if(n<2 || n>65) throw std::invalid_argument("LUT size must be 2..65");
    Lut3D lut;
    lut.edge=n;
    lut.values.reserve(size_t(n)*n*n);
    float scale=1.f/(n-1);
    for(int b=0;b<n;++b) for(int g=0;g<n;++g) for(int r=0;r<n;++r)
        lut.values.push_back(transform({r*scale,g*scale,b*scale}));
    lut.validate();
    return lut;
}
Lut3D Lut3D::load(const std::filesystem::path& path) {
    std::ifstream in(path);
    if(!in) throw std::runtime_error("Cannot open LUT: "+path.string());
    Lut3D lut;
    std::string line;
    int number=0;
    while(std::getline(in,line)) {
        ++number;
        if(auto pos=line.find('#');pos!=std::string::npos) line.resize(pos);
        if(number==1 && line.starts_with("\xef\xbb\xbf")) line.erase(0,3);
        std::istringstream words(line);
        words.imbue(std::locale::classic());
        std::string key;
        if(!(words>>key) || key=="TITLE") continue;
        auto invalid=[&]{ throw std::runtime_error("Invalid .cube data at line "+std::to_string(number)); };
        auto triple=[&] {
            Vec3 v;
            if(!(words>>v.x>>v.y>>v.z) || !finite(v)) invalid();
            return v;
        };
        if(key=="LUT_3D_SIZE") {
            if(lut.edge || !(words>>lut.edge) || lut.edge<2 || lut.edge>65) invalid();
            lut.values.reserve(size_t(lut.edge)*lut.edge*lut.edge);
        } else if(key=="DOMAIN_MIN") lut.minimum=triple();
        else if(key=="DOMAIN_MAX") lut.maximum=triple();
        else {
            if(!lut.edge || lut.values.size()>=size_t(lut.edge)*lut.edge*lut.edge) invalid();
            words.clear(); words.seekg(0);
            lut.values.push_back(triple());
        }
        std::string extra;
        if(words>>extra) invalid();
    }
    lut.validate();
    return lut;
}
float Curve::evaluate(float x) const {
    if(knots.empty()) return x;
    if(x<=knots.front().x) return knots.front().y;
    for(size_t i=1;i<knots.size();++i) {
        auto a=knots[i-1],b=knots[i];
        if(b.x<=a.x) throw std::invalid_argument("Curve knots must be ordered");
        if(x<b.x) return std::lerp(a.y,b.y,(x-a.x)/(b.x-a.x));
    }
    return knots.back().y;
}
} // namespace px
