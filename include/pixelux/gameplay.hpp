#pragma once
#include <pixelux/pixelux.hpp>

namespace px {
// Row-major frames in a texture atlas. Time is in seconds.
struct Animation {
    int w,h,columns,first,count;
    float fps;
    bool loop=true;
    Rect source(float time) const {
        if (columns<=0 || count<=0 || fps<=0 || w<=0 || h<=0) return {};
        float tick=std::floor(std::max(0.f,time)*fps);
        int frame=first+(loop ? int(std::fmod(tick,float(count))) : int(std::min(tick,float(count-1))));
        return {frame%columns*w,frame/columns*h,w,h};
    }
};

struct Body {
    Vec2 position; // top left
    Vec2 size;
    Vec2 velocity{};
};
struct Contacts {
    bool left=false,right=false,above=false,below=false;
};

// Axis-separated swept AABB vs a static tile grid. Inspect each crossed tile
// boundary so fast bodies cannot tunnel through a one-tile wall. Start outside solids.
template<class IsSolid>
Contacts moveAndSlide(Body& body,const Tilemap& map,float dt,IsSolid solid) {
    Contacts contacts;
    if(map.tileSize<=0 || dt<=0 || body.size.x<=0 || body.size.y<=0) return contacts;
    float tile=float(map.tileSize);
    auto axis=[&](float& position,float span,float& velocity,float across,float width,
                  bool horizontal,bool& negative,bool& positive) {
        float delta=velocity*dt;
        if (delta==0) return;
        int step=delta>0?1:-1;
        float edge=position+(step>0?span:0);
        float goal=edge+delta;
        int first=step>0?int(std::ceil(edge/tile)):int(std::floor(edge/tile))-1;
        int end=step>0?int(std::floor(goal/tile)):int(std::ceil(goal/tile))-1;
        int lo=int(std::floor(across/tile)),hi=int(std::ceil((across+width)/tile))-1;
        for(int cell=first;step>0?cell<=end:cell>=end;cell+=step) {
            for(int j=lo;j<=hi;++j) {
                int id=horizontal?map.at(cell,j):map.at(j,cell);
                if(!solid(id)) continue;
                position=step>0?cell*tile-span:(cell+1)*tile;
                velocity=0;
                (step>0?positive:negative)=true;
                return;
            }
        }
        position+=delta;
    };
    auto& p=body.position;
    auto& v=body.velocity;
    auto size=body.size;
    axis(p.x,size.x,v.x,p.y,size.y,true,contacts.left,contacts.right);
    axis(p.y,size.y,v.y,p.x,size.x,false,contacts.above,contacts.below);
    return contacts;
}
inline Contacts moveAndSlide(Body& body,const Tilemap& map,float dt) {
    return moveAndSlide(body,map,dt,[](int tile){ return tile>=0; });
}
} // namespace px
