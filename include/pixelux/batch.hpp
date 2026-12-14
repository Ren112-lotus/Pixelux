#pragma once
#include <pixelux/ecs.hpp>
#include <pixelux/composite.hpp>
#include <pixelux/effects.hpp>

namespace px {
struct Material2D;
// GPU instances are composited in submission order, on top of the CPU
// canvas. Texture handles are local to this batch and expire at begin().
class SpriteBatch {
public:
    using Texture=uint32_t;
    struct Instance {
        Texture texture;
        Rect source;
        Affine pose;
        Color tint;
        Blend blend;
    };
    static constexpr size_t capacity=1u<<20;
    Texture texture(std::shared_ptr<const Sprite> image,std::shared_ptr<const Material2D> material={});
    void draw(Texture image,Affine pose,Rect source={},Color tint=rgb(0xffffff),Blend blend=Blend::Normal);
    void draw(std::shared_ptr<const Sprite> image,Affine pose,Rect source={},Color tint=rgb(0xffffff),
              Blend blend=Blend::Normal,std::shared_ptr<const Material2D> material={}) {
        draw(texture(std::move(image),std::move(material)),pose,source,tint,blend);
    }
    void clear();
    size_t size() const {return instances_.size();}
    std::span<const Instance> instances() const {return instances_;}
    std::span<const std::shared_ptr<const Sprite>> images() const {return images_;}
    std::span<const std::shared_ptr<const Material2D>> materials() const {return materials_;}
private:
    struct Key {
        const Sprite* image;
        const Material2D* material;
        bool operator==(const Key&) const=default;
    };
    struct Hash {
        size_t operator()(Key k) const {
            return std::hash<const Sprite*>{}(k.image)^(std::hash<const Material2D*>{}(k.material)<<1);
        }
    };
    std::unordered_map<Key,Texture,Hash> indices_;
    std::vector<std::shared_ptr<const Sprite>> images_;
    std::vector<std::shared_ptr<const Material2D>> materials_;
    std::vector<Instance> instances_;
};

struct SpriteRenderer {
    std::shared_ptr<const Sprite> image;
    Rect source{};
    Vec2 pivot{};
    Color tint=rgb(0xffffff);
    int layer=0;
    Blend blend=Blend::Normal;
    bool visible=true;
    std::shared_ptr<const Material2D> material;
};
void drawSprites(SpriteBatch&,const World&,Camera camera={});

enum class HeightSource { Luminance, Alpha, Red };
// A Sobel derivative of the height field, encoded as RGB unit normals.
Sprite normalMap(const Sprite&,float strength=2,HeightSource source=HeightSource::Luminance,bool wrap=false);
struct Material2D {
    Surface base;
    std::shared_ptr<const Sprite> normals,emission,specular,height,depth,mask;
    void stamp(SurfaceMap&,Rect area) const;
};

struct FrameStats {
    uint64_t frame=0,uploadedBytes=0,allocatedBytes=0;
    uint32_t submitted=0,visible=0,activeTiles=0,dispatches=0;
    double updateMs=0,drawMs=0,gpuMs=-1,recordMs=0;
    // Adjacent GPU timestamp intervals. The secondary view includes all its
    // passes. Lighting includes SDF generation. -1 means no GPU timestamps.
    struct Timings {
        double secondary=-1,sprites=-1,lighting=-1,indirect=-1,post=-1,present=-1;
    } gpu;
};
} // namespace px
