#pragma once
#include <pixelux/ui_controls.hpp>
#include <stdexcept>

namespace px::ui_detail {
inline Rect intersect(Rect a,Rect b) {
    int x=std::max(a.x,b.x),y=std::max(a.y,b.y);
    return {x,y,std::max(0,std::min(a.x+a.w,b.x+b.w)-x),std::max(0,std::min(a.y+a.h,b.y+b.h)-y)};
}
inline bool contains(Rect r,Point p) {
    return p.x>=r.x && p.x<r.x+r.w && p.y>=r.y && p.y<r.y+r.h;
}
inline Rect canvasClip(const Canvas& c,Rect clip) {
    Rect all{0,0,c.width(),c.height()};
    return clip.w==0 && clip.h==0?all:intersect(all,clip);
}
inline Color fade(Color c,float opacity) {
    return alpha(c,unsigned(std::clamp(opacity,0.f,1.f)*float(c>>24)+.5f));
}
inline void duration(float seconds) {
    if(!std::isfinite(seconds)||seconds<0) throw std::invalid_argument("Invalid UI duration");
}
inline void validateSprite(const Sprite& s) {
    if(s.w<=0||s.h<=0||size_t(s.w)*s.h!=s.pixels.size()) throw std::invalid_argument("Invalid UI sprite");
}
void blit(Canvas&,const Sprite&,Rect src,Rect dest,Rect clip,Color tint=rgb(0xffffff),
          int tileX=0,int tileY=0);
} // namespace px::ui_detail
