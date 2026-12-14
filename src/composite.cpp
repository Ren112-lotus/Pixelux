#include <pixelux/composite.hpp>
#include <stdexcept>

namespace px {
namespace {
unsigned byte(float f) { return unsigned(std::clamp(f+.5f,0.f,255.f)); }
float clamp01(float f) { return std::clamp(f,0.f,1.f); }
Color opacity(Color c,float k) { return alpha(c,byte((c>>24)*k)); }
bool usable(const Sprite& s) { return s.w>0 && s.h>0 && s.pixels.size()==size_t(s.w)*s.h; }
Color texel(const Sprite& s,int x,int y) {
    return unsigned(x)<unsigned(s.w) && unsigned(y)<unsigned(s.h)?s.pixels[y*s.w+x]:0;
}
void paint(Canvas& dest,int x,int y,Color source,const Composite& op) {
    if (!(source>>24) || unsigned(x)>=unsigned(dest.width()) || unsigned(y)>=unsigned(dest.height())) return;
    float a=clamp01(op.opacity);
    if(op.mask) {
        if(!usable(*op.mask)) return;
        a*=(texel(*op.mask,x-op.maskOrigin.x,y-op.maskOrigin.y)>>24)/255.f;
    }
    if(a<=0 || (op.stencil && !op.stencil->test(x,y,op.state))) return;
    if(op.blend==Blend::Replace && !op.custom && a>=1.f) {
        dest.data()[y*dest.width()+x]=0;
    } else if(op.custom || op.blend!=Blend::Normal) {
        Color destColor=dest.get(x,y);
        Color c=op.custom?op.custom(source,destColor):blend(source,destColor,op.blend);
        source=alpha(c,source>>24);
    }
    dest.pixel(x,y,opacity(source,a));
}
template<class Fn>
void clipped(Size size,Rect r,Fn fn) {
    if(r.w<=0 || r.h<=0) return;
    int endX=int(std::min<int64_t>(size.w,int64_t(r.x)+r.w));
    int endY=int(std::min<int64_t>(size.h,int64_t(r.y)+r.h));
    for(int y=std::max(0,r.y);y<endY;++y)
        for(int x=std::max(0,r.x);x<endX;++x) fn(x,y);
}
float fract(float f) { return f-std::floor(f); }
} // namespace

Color blend(Color s,Color d,Blend mode) {
    if(mode==Blend::Normal || mode==Blend::Replace) return s;
    Color c=s&0xff000000;
    for(int i=0;i<24;i+=8) {
        int a=int(s>>i)&255,b=int(d>>i)&255,v=a;
        switch(mode) {
        case Blend::Add: v=std::min(255,a+b);break;
        case Blend::Subtract: v=std::max(0,b-a);break;
        case Blend::Multiply: v=(a*b+127)/255;break;
        case Blend::Screen: v=255-((255-a)*(255-b)+127)/255;break;
        case Blend::Overlay: v=b<128?2*a*b/255:255-2*(255-a)*(255-b)/255;break;
        case Blend::Difference: v=std::abs(b-a);break;
        default: break;
        }
        // Straight-alpha blending on an empty target preserves source color.
        unsigned dstAlpha=d>>24;
        c|=uint32_t((v*dstAlpha+a*(255-dstAlpha)+127)/255)<<i;
    }
    return c;
}

Sprite Canvas::snapshot() const {
    Sprite result{width(),height(),{}};
    result.pixels.resize(data().size());
    for(int y=0;y<height();++y) for(int x=0;x<width();++x)
        result.pixels[y*width()+x]=get(x,y);
    return result;
}
void Canvas::subpixel(const Sprite& image,Vec2 pos,float strength) {
    if (!usable(image) || !std::isfinite(pos.x) || !std::isfinite(pos.y)
        || pos.x>=width() || pos.y>=height() || pos.x<=-image.w || pos.y<=-image.h) return;
    int x0=int(std::floor(pos.x)),y0=int(std::floor(pos.y));
    float u=fract(pos.x),v=fract(pos.y);
    float weights[]={(1-u)*(1-v),u*(1-v),(1-u)*v,u*v};
    clipped(size(),{x0,y0,image.w+1,image.h+1},[&](int x,int y) {
        float a=0,r=0,g=0,b=0;
        for(int k=0;k<4;++k) {
            auto c=texel(image,x-x0-(k&1),y-y0-(k>>1));
            float alphaWeight=(c>>24)*weights[k];
            a+=alphaWeight; r+=(c&255)*alphaWeight;
            g+=((c>>8)&255)*alphaWeight; b+=((c>>16)&255)*alphaWeight;
        }
        if(a>0) pixel(x,y,byte(r/a)|(byte(g/a)<<8)|(byte(b/a)<<16)|(byte(a*clamp01(strength))<<24));
    });
}

Stencil::Stencil(Size size):size_(size) {
    if(!validResolution(size)) throw std::invalid_argument("Invalid stencil size");
    values_.resize(size_t(size.w)*size.h);
}
void Stencil::clear(uint8_t v) { std::fill(values_.begin(),values_.end(),v); }
uint8_t Stencil::at(int x,int y) const {
    return unsigned(x)<unsigned(size_.w) && unsigned(y)<unsigned(size_.h)?values_[y*size_.w+x]:0;
}
bool Stencil::test(int x,int y,const StencilState& state) {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h)) return false;
    auto& value=values_[y*size_.w+x];
    int a=value&state.readMask,b=state.reference&state.readMask;
    bool passed=false;
    switch(state.compare) {
        case Compare::Always: passed=true;break;
        case Compare::Equal: passed=a==b;break;
        case Compare::NotEqual: passed=a!=b;break;
        case Compare::Less: passed=a<b;break;
        case Compare::Greater: passed=a>b;break;
        case Compare::Never: break;
    }
    int result=value;
    switch(passed?state.pass:state.fail) {
        case StencilOp::Keep: break;
        case StencilOp::Replace: result=state.reference;break;
        case StencilOp::Increment: result=std::min(255,value+1);break;
        case StencilOp::Decrement: result=std::max(0,value-1);break;
        case StencilOp::Invert: result=255-value;break;
        case StencilOp::Zero: result=0;break;
    }
    value=uint8_t((result&state.writeMask)|(value&~state.writeMask));
    return passed;
}
void Stencil::rect(Rect r,uint8_t v) {
    clipped(size_,r,[&](int x,int y){values_[y*size_.w+x]=v;});
}
void Stencil::stamp(const Sprite& s,Point at,uint8_t value,uint8_t threshold) {
    if(!usable(s)) return;
    clipped(size_,{at.x,at.y,s.w,s.h},[&](int x,int y) {
        if((texel(s,x-at.x,y-at.y)>>24)>=threshold) values_[y*size_.w+x]=value;
    });
}
void composite(Canvas& dst,const Canvas& src,Point at,const Composite& op) {
    if(&dst==&src) { composite(dst,src.snapshot(),at,op); return; }
    clipped(dst.size(),{at.x,at.y,src.width(),src.height()},[&](int x,int y) {
        paint(dst,x,y,src.get(x-at.x,y-at.y),op);
    });
}
void composite(Canvas& dst,const Sprite& src,Point at,const Composite& op) {
    decal(dst,src,{at.x,at.y,src.w,src.h},op);
}
void decal(Canvas& dst,const Sprite& src,Rect r,const Composite& op) {
    if(!usable(src)) return;
    clipped(dst.size(),r,[&](int x,int y) {
        int u=int(int64_t(x-r.x)*src.w/r.w),v=int(int64_t(y-r.y)*src.h/r.h);
        paint(dst,x,y,texel(src,u,v),op);
    });
}
float noise(Vec2 p,uint32_t seed) {
    auto lattice=[&](int x,int y) {
        uint32_t bits=uint32_t(x)*0x9e3779b1u+uint32_t(y)*0x8da6b343u+seed;
        bits=(bits^(bits>>16))*0x7feb352du;
        bits=(bits^(bits>>15))*0x846ca68bu;
        return float((bits^(bits>>16))>>8)/16777216.f;
    };
    int x=int(std::floor(p.x)),y=int(std::floor(p.y));
    float u=fract(p.x),v=fract(p.y);
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    return std::lerp(std::lerp(lattice(x,y),lattice(x+1,y),u),
                     std::lerp(lattice(x,y+1),lattice(x+1,y+1),u),v);
}
} // namespace px

namespace px {
void styledSprite(Canvas& dst,const Sprite& img,Rect r,const SpriteStyle& style) {
    if(!usable(img) || r.w<=0 || r.h<=0) return;
    int outline=std::clamp(style.outline,0,64);
    int radius=std::clamp(style.glowRadius,1,64);
    bool distance=outline>0 || style.innerGlow>0 || style.outerGlow>0 || style.rim>0;
    int pad=distance?std::max(outline,radius)+2:0;
    if(r.w>4096 || r.h>4096 || int64_t(r.w)*r.h>8388608)
        throw std::invalid_argument("Styled sprite too large");
    int w=r.w+2*pad,h=r.h+2*pad;
    std::vector<Color> samples(size_t(w)*h);
    float phase=fract(style.time);
    auto uvSample=[&](Vec2 uv) {
        return texel(img,int(fract(uv.x)*img.w),int(fract(uv.y)*img.h));
    };
    for(int y=0;y<r.h;++y) {
        for(int x=0;x<r.w;++x) {
            Vec2 uv{(x+.5f)/r.w,(y+.5f)/r.h};
            Vec2 uv0=uv+style.uvVelocity*style.time;
            if(style.hologram>0) uv0.x+=.022f*style.hologram*std::sin(123*uv.y+style.time*5);
            Color c=uvSample(uv0);
            if(style.flowMap && usable(*style.flowMap) && style.flow!=0) {
                const auto& flow=*style.flowMap;
                Color vel=texel(flow,int(uv.x*flow.w),int(uv.y*flow.h));
                Vec2 v=Vec2{(vel&255)/127.5f-1,((vel>>8)&255)/127.5f-1}*style.flow;
                auto b=uvSample(uv0-v*fract(phase+.5f));
                c=mix(uvSample(uv0-v*phase),b,std::abs(phase*2-1));
            }
            if(!(c>>24)) continue;
            if(style.dissolve>0) {
                float t=noise(uv*8,42)*.65f+noise(uv*22,17)*.35f-style.dissolve;
                if(t<0) continue;
                if(t<style.edgeWidth) c=alpha(style.edgeColor,c>>24);
            }
            if(style.hologram>0) {
                float brightness=((c&255)+((c>>8)&255)+((c>>16)&255))/765.f;
                float scan=.72f+.28f*std::sin(y*2.35f+style.time*6);
                Color tint=mix(rgb(0x061348),style.hologramColor,brightness*.77f+.28f);
                auto holo=opacity(tint,scan*.87f*(c>>24)/255);
                c=mix(c,holo,style.hologram);
            }
            samples[(pad+y)*w+pad+x]=c;
        }
    }
    if(!distance) {
        clipped(dst.size(),r,[&](int x,int y){paint(dst,x,y,samples[(y-r.y)*w+x-r.x],style.composite);});
        return;
    }
    // Two chamfer sweeps derive an inexpensive distance to the nearest alpha boundary.
    std::vector<float> dist(samples.size(),1e4f);
    auto inside=[&](int i){return (samples[i]>>24)>0;};
    for(int y=1;y<h-1;++y) for(int x=1;x<w-1;++x) {
        int i=y*w+x;
        if(inside(i)!=inside(i-1) || inside(i)!=inside(i+1) ||
           inside(i)!=inside(i-w) || inside(i)!=inside(i+w)) dist[i]=.5f;
    }
    for(int s:{1,-1}) {
        for(int row=1;row<h-1;++row) for(int col=1;col<w-1;++col) {
            int i=s>0?row*w+col:(h-1-row)*w+w-1-col;
            dist[i]=std::min({dist[i],dist[i-s]+1,dist[i-s*w]+1,
                dist[i-s*w-s]+1.414214f,dist[i-s*w+s]+1.414214f});
        }
    }
    Vec2 light=normalized(style.lightDirection);
    for(int y=1;y<h-1;++y) for(int x=1;x<w-1;++x) {
        int i=y*w+x;
        float glow=clamp01(1-dist[i]/radius);
        Color c=samples[i];
        if(inside(i)) {
            auto signedAt=[&](int j){return inside(j)?-dist[j]:dist[j];};
            Vec2 normal=normalized({signedAt(i+1)-signedAt(i-1),signedAt(i+w)-signedAt(i-w)});
            float shine=glow*(style.innerGlow+style.rim*std::max(0.f,dot(normal,light)));
            c=mix(c,alpha(style.glowColor,c>>24),shine);
        } else if(dist[i]<outline) c=style.outlineColor;
        else if(glow>0 && style.outerGlow>0) c=opacity(style.glowColor,glow*glow*style.outerGlow);
        else continue;
        paint(dst,r.x-pad+x,r.y-pad+y,c,style.composite);
    }
}
} // namespace px
