#include <pixelux/batch.hpp>
#include <stdexcept>

namespace px {
namespace {
void validate(const Sprite& image) {
    if(image.w<1 || image.h<1 || size_t(image.w)*image.h!=image.pixels.size())
        throw std::invalid_argument("Invalid sprite pixels");
}
}
SpriteBatch::Texture SpriteBatch::texture(std::shared_ptr<const Sprite> image,
                                          std::shared_ptr<const Material2D> material) {
    if(!image) throw std::invalid_argument("Missing sprite");
    Key key{image.get(),material.get()};
    auto it=indices_.find(key);
    if(it!=indices_.end()) return it->second;
    validate(*image);
    Texture id=Texture(images_.size());
    images_.push_back(std::move(image));
    try {
        materials_.push_back(std::move(material));
        indices_.emplace(key,id);
    } catch(...) {
        images_.pop_back();
        if(materials_.size()>id) materials_.pop_back();
        throw;
    }
    return id;
}
void SpriteBatch::draw(Texture id,Affine m,Rect r,Color tint,Blend blend) {
    if(size()>=capacity) throw std::length_error("Sprite batch full");
    auto& image=*images_.at(id);
    if(!r.w && !r.h) r={0,0,image.w,image.h};
    if(r.x<0 || r.y<0 || r.w<=0 || r.h<=0 || r.x>image.w-r.w || r.y>image.h-r.h)
        throw std::invalid_argument("Invalid texture region");
    for(auto v:{m.x.x,m.x.y,m.y.x,m.y.y,m.origin.x,m.origin.y})
        if(!std::isfinite(v)) throw std::invalid_argument("Non-finite sprite transform");
    instances_.push_back({id,r,m,tint,blend});
}
void SpriteBatch::clear() {indices_.clear();images_.clear();materials_.clear();instances_.clear();}
void drawSprites(SpriteBatch& batch,const World& world,Camera camera) {
    struct Item { Entity id; const SpriteRenderer* sprite; };
    std::vector<Item> items;
    world.each<SpriteRenderer>([&](Entity id,const SpriteRenderer& s){
        if(s.visible && s.image) items.push_back({id,&s});
    });
    std::stable_sort(items.begin(),items.end(),[](auto& a,auto& b){return a.sprite->layer<b.sprite->layer;});
    for(auto& item:items) {
        const auto& s=*item.sprite;
        auto m=world.matrix(item.id);
        m.origin=camera.project(m.point(s.pivot*-1));
        m.x=m.x*camera.zoom;
        m.y=m.y*camera.zoom;
        batch.draw(s.image,m,s.source,s.tint,s.blend,s.material);
    }
}
Sprite normalMap(const Sprite& image,float strength,HeightSource source,bool wrap) {
    validate(image);
    if(!std::isfinite(strength)) throw std::invalid_argument("Invalid normal scale");
    Sprite normals{image.w,image.h,{}};
    normals.pixels.resize(image.pixels.size());
    auto sample=[&](int x,int y) {
        x=wrap?(x+image.w)%image.w:std::clamp(x,0,image.w-1);
        y=wrap?(y+image.h)%image.h:std::clamp(y,0,image.h-1);
        Color c=image.pixels[size_t(y)*image.w+x];
        if(source==HeightSource::Alpha) return (c>>24)/255.f;
        if(source==HeightSource::Red) return (c&255)/255.f;
        return ((c&255)*.2126f+(c>>8&255)*.7152f+(c>>16&255)*.0722f)*(c>>24)/65025.f;
    };
    for(int y=0;y<image.h;++y) for(int x=0;x<image.w;++x) {
        Vec2 v{};
        for(int k=-1;k<=1;++k) {
            float w=(k==0?.25f:.125f)*strength;
            v.x+=(sample(x-1,y+k)-sample(x+1,y+k))*w;
            v.y+=(sample(x+k,y-1)-sample(x+k,y+1))*w;
        }
        float z=1/std::sqrt(1+dot(v,v));
        auto pack=[](float v){return uint32_t(std::lround(128+127*v));};
        size_t i=size_t(y)*image.w+x;
        normals.pixels[i]=pack(v.x*z)|(pack(v.y*z)<<8)|(pack(z)<<16)|(image.pixels[i]&0xff000000);
    }
    return normals;
}
Sprite normalMap(const Sprite& image,const NormalSettings& s) {
    validate(image);
    if(!(s.radius>=1 && s.radius<=32 && std::isfinite(s.strength) && s.detail>=0 && s.detail<=1 &&
         s.bevel>=0 && s.bevel<=8)) throw std::invalid_argument("Invalid normal map settings");
    Sprite out{image.w,image.h,std::vector<Color>(image.pixels.size())};
    auto pixel=[&](int x,int y)->Color {
        if(s.wrap) {
            x=(x%image.w+image.w)%image.w;
            y=(y%image.h+image.h)%image.h;
        }
        if(unsigned(x)>=unsigned(image.w)||unsigned(y)>=unsigned(image.h)) return 0;
        return image.pixels[size_t(y)*image.w+x];
    };
    auto height=[&](Color c) {
        float a=(c>>24)/255.f;
        if(s.source==HeightSource::Alpha) return a;
        if(s.source==HeightSource::Red) return a*float(c&255)/255;
        return a*((c&255)*.2126f+(c>>8&255)*.7152f+(c>>16&255)*.0722f)/255.f;
    };
    for(int y=0;y<image.h;++y) for(int x=0;x<image.w;++x) {
        size_t i=size_t(y)*image.w+x;
        auto a=image.pixels[i]&0xff000000u;
        if(!a) {out.pixels[i]=0xff8080; continue;}
        // Multiscale Scharr derivatives. A separate alpha profile lets a
        // flat-colored silhouette catch light independently of painted detail.
        auto gradient=[&](int r) {
            Vec2 sum{};
            for(int k=-1;k<=1;++k) {
                float w=(k==0?10.f:3.f)/32;
                sum.x+=w*(height(pixel(x-r,y+k*r))-height(pixel(x+r,y+k*r)));
                sum.y+=w*(height(pixel(x+k*r,y-r))-height(pixel(x+k*r,y+r)));
            }
            return sum;
        };
        auto v=gradient(1)*s.detail+gradient(s.radius)*(1-s.detail);
        if(s.bevel>0) {
            Vec2 edge{};
            for(int r=1;r<=s.radius;++r) {
                edge.x+=float(pixel(x-r,y)>>24)-float(pixel(x+r,y)>>24);
                edge.y+=float(pixel(x,y-r)>>24)-float(pixel(x,y+r)>>24);
            }
            v=v+edge*(s.bevel/(255*s.radius));
        }
        v=v*s.strength;
        if(s.flipY) v.y=-v.y;
        float z=1/std::sqrt(1+dot(v,v));
        auto pack=[](float n){return uint32_t(std::lround(128+127*n));};
        out.pixels[i]=a|(pack(z)<<16)|(pack(v.y*z)<<8)|pack(v.x*z);
    }
    return out;
}
void Material2D::stamp(SurfaceMap& surface,Rect area) const {
    surface.stamp(area,{normals.get(),emission.get(),specular.get(),height.get(),depth.get(),mask.get(),material.get()},base);
}
} // namespace px
