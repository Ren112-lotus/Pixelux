#pragma once
#include <pixelux/stats.hpp>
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
struct NormalSettings {
    HeightSource source=HeightSource::Luminance;
    float strength=2, bevel=.7f, detail=.45f;
    int radius=3;                       // broad detail and alpha silhouette, 1..32
    bool wrap=false, flipY=false;
};
Sprite normalMap(const Sprite&,const NormalSettings&);
struct Material2D {
    Surface base;
    std::shared_ptr<const Sprite> normals,emission,specular,height,depth,mask;
    std::shared_ptr<const Sprite> material;
    void stamp(SurfaceMap&,Rect area) const;
};
} // namespace px
