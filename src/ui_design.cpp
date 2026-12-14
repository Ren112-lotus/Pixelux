#include "ui_internal.hpp"

namespace px {
using namespace ui_detail;
namespace {
void checkArea(Rect r) {
    if(r.w<0 || r.h<0 || r.w>10000000 || r.h>10000000 ||
       std::abs(double(r.x))>100000000 || std::abs(double(r.y))>100000000)
        throw std::invalid_argument("Invalid layout area");
}
void checkPadding(Insets p) {
    for(int n:{p.left,p.right,p.top,p.bottom})
        if(n<0 || n>10000000) throw std::invalid_argument("Invalid inset");
}
void checkPoint(Vec2 p) {
    if(!(p.x>=0 && p.x<=1 && p.y>=0 && p.y<=1)) throw std::invalid_argument("Invalid anchor");
}
int rounded(double x) { return int(std::round(x)); }
}
Rect inset(Rect r,Insets p) {
    checkArea(r);checkPadding(p);
    return {r.x+std::min(p.left,r.w),r.y+std::min(p.top,r.h),
            std::max(0,r.w-p.left-p.right),std::max(0,r.h-p.top-p.bottom)};
}
Rect anchor(Rect r,Size s,Vec2 at,Vec2 pivot,Point offset) {
    checkArea(r);checkArea({offset.x,offset.y,s.w,s.h});checkPoint(at);checkPoint(pivot);
    return {r.x+rounded(at.x*r.w-pivot.x*s.w)+offset.x,
            r.y+rounded(at.y*r.h-pivot.y*s.h)+offset.y,s.w,s.h};
}
Rect stretch(Rect r,Vec2 a,Vec2 b,Insets p) {
    checkArea(r);checkPoint(a);checkPoint(b);
    if(a.x>b.x||a.y>b.y) throw std::invalid_argument("Reversed anchors");
    int x=rounded(a.x*r.w),y=rounded(a.y*r.h);
    return inset({r.x+x,r.y+y,rounded(b.x*r.w)-x,rounded(b.y*r.h)-y},p);
}
Layout::Layout(Rect area,Axis axis,int gap):area_(area),axis_(axis),gap_(gap) {
    checkArea(area);
    if(gap<0) throw std::invalid_argument("Invalid gap");
}
Rect Layout::next(int extent) {
    if(extent<0) throw std::invalid_argument("Negative layout extent");
    auto r=area_;
    auto& pos=axis_==Axis::Row?area_.x:area_.y;
    auto& space=axis_==Axis::Row?area_.w:area_.h;
    auto& len=axis_==Axis::Row?r.w:r.h;
    len=std::min(extent,space);
    int used=len+std::min(gap_,space-len);
    pos+=used;space-=used;
    return r;
}
std::vector<Rect> Layout::split(std::span<const Track> tracks) const {
    if(tracks.empty()) return {};
    if(tracks.size()>4096) throw std::length_error("Too many layout tracks");
    int count=int(tracks.size());
    int extent=axis_==Axis::Row?area_.w:area_.h;
    int gap=count>1?std::min(gap_,extent/(count-1)):0;
    double available=extent-gap*(count-1);
    std::vector<double> sizes;
    double total=0;
    for(auto t:tracks) {
        if(t.minimum<0 || t.maximum<t.minimum || t.weight<0 || !std::isfinite(t.weight))
            throw std::invalid_argument("Invalid layout track");
        sizes.push_back(t.minimum);
        total+=t.minimum;
    }
    if(total>available) {
        for(double& v:sizes) v*=available/total;
    } else {
        double extra=available-total;
        while(extra>.00001) {
            double weights=0;
            for(int i=0;i<count;++i) if(sizes[i]<tracks[i].maximum) weights+=tracks[i].weight;
            if(weights==0) break;
            double left=extra;
            for(int i=0;i<count;++i) {
                double gain=std::min(tracks[i].maximum-sizes[i],extra*tracks[i].weight/weights);
                sizes[i]+=gain;
                left-=gain;
            }
            if(extra-left<.00001) break;
            extra=left;
        }
    }
    Layout cursor(area_,axis_,gap);
    std::vector<Rect> result;
    double sum=0;
    for(double size:sizes) {
        int start=rounded(sum);
        sum+=size;
        result.push_back(cursor.next(rounded(sum)-start));
    }
    return result;
}
Grid::Grid(Rect r,int columns,int rows,Size gap):area_(r),columns_(columns),rows_(rows),gap_(gap) {
    checkArea(r);
    if(columns<1||rows<1||int64_t(columns)*rows>10000000||gap.w<0||gap.h<0)
        throw std::invalid_argument("Invalid grid");
    gap_.w=columns==1?0:std::min(gap.w,r.w/(columns-1));
    gap_.h=rows==1?0:std::min(gap.h,r.h/(rows-1));
}
Grid Grid::responsive(Rect r,int items,int minWidth,Size gap,int maxColumns) {
    if(items<1 || items>10000000 || minWidth<=0 || maxColumns<=0 || gap.w<0)
        throw std::invalid_argument("Invalid responsive grid");
    int columns=std::clamp(int((int64_t(r.w)+gap.w)/(int64_t(minWidth)+gap.w)),1,std::min(maxColumns,items));
    return Grid(r,columns,(items+columns-1)/columns,gap);
}
Rect Grid::cell(int index,int sx,int sy) const {
    if(index<0||index>=columns_*rows_) throw std::out_of_range("Grid index");
    int col=index%columns_,row=index/columns_;
    if(sx<1 || sy<1 || sx>columns_-col || sy>rows_-row) throw std::out_of_range("Grid span");
    auto edge=[](int i,int length,int count,int gap) {
        return int(int64_t(length+gap)*i/count);
    };
    auto x=[&](int i){return edge(i,area_.w,columns_,gap_.w);};
    auto y=[&](int i){return edge(i,area_.h,rows_,gap_.h);};
    return {area_.x+x(col),area_.y+y(row),x(col+sx)-x(col)-gap_.w,y(row+sy)-y(row)-gap_.h};
}

void ui_detail::blit(Canvas& c,const Sprite& s,Rect src,Rect dest,Rect clip,Color tint,int tx,int ty) {
    auto area=intersect(dest,clip);
    if(area.w<1||area.h<1||src.w<1||src.h<1||(tint>>24)==0) return;
    auto sample=[](int pos,int span,int pixels,int tile) {
        return tile?(pos/tile)%pixels:int(int64_t(pos)*pixels/span);
    };
    for(int y=area.y;y<area.y+area.h;++y) {
        size_t row=size_t(src.y+sample(y-dest.y,dest.h,src.h,ty))*s.w;
        for(int x=area.x;x<area.x+area.w;++x) {
            auto p=s.pixels[row+src.x+sample(x-dest.x,dest.w,src.w,tx)];
            if(tint!=0xffffffffu) {
                auto mul=[&](int shift){return ((((p>>shift)&255)*((tint>>shift)&255)+127)/255)<<shift;};
                p=mul(0)|mul(8)|mul(16)|mul(24);
            }
            c.pixel(x,y,p);
        }
    }
}
void NineSlice::draw(Canvas& c,Rect dest,Rect clip,float opacity) const {
    if(!image) return;
    validateSprite(*image);checkPadding(border);checkArea(dest);checkArea(source);
    Rect src=source;
    if(!src.w&&!src.h) src={0,0,image->w,image->h};
    if(scale<1||scale>256 || !std::isfinite(opacity) || src.x<0 || src.y<0 ||
       src.x+src.w>image->w || src.y+src.h>image->h ||
       border.left+border.right>=src.w || border.top+border.bottom>=src.h)
        throw std::invalid_argument("Invalid nine-slice source or scale");
    auto edges=[](int length,int lo,int hi,int zoom) {
        int a,b;
        if(int64_t(lo+hi)*zoom>length) {
            a=rounded(double(length)*lo/(lo+hi)); b=length-a;
        } else {a=lo*zoom;b=hi*zoom;}
        return std::array<int,4>{0,a,length-b,length};
    };
    auto sx=edges(src.w,border.left,border.right,1),sy=edges(src.h,border.top,border.bottom,1);
    auto dx=edges(dest.w,border.left,border.right,scale),dy=edges(dest.h,border.top,border.bottom,scale);
    clip=canvasClip(c,clip);
    for(int y=0;y<3;++y) for(int x=0;x<3;++x)
        blit(c,*image,{src.x+sx[x],src.y+sy[y],sx[x+1]-sx[x],sy[y+1]-sy[y]},
             {dest.x+dx[x],dest.y+dy[y],dx[x+1]-dx[x],dy[y+1]-dy[y]},
             clip,fade(tint,opacity),tile&&x==1?scale:0,tile&&y==1?scale:0);
}
void UIMotion::advance(bool show,float dt) {
    ui_detail::duration(dt);ui_detail::duration(duration);
    progress=duration==0?float(show):std::clamp(progress+(show?dt:-dt)/duration,0.f,1.f);
}
float UIMotion::opacity() const { return std::clamp(ease(curve,progress),0.f,1.f); }
Rect UIMotion::bounds(Rect r) const {
    checkArea(r);
    if(!(scale>=0 && scale<=16 && std::abs(offset.x)<=1000000 && std::abs(offset.y)<=1000000 &&
         progress>=0 && progress<=1)) throw std::invalid_argument("Invalid UI motion");
    float t=ease(curve,progress);
    float s=std::max(0.f,std::lerp(scale,1.f,t));
    int w=rounded(r.w*s),h=rounded(r.h*s);
    return {r.x+(r.w-w)/2+rounded(offset.x*(1-t)),r.y+(r.h-h)/2+rounded(offset.y*(1-t)),w,h};
}
void ScreenTransition::start(const Canvas& c,Transition type,float seconds,Ease curve) {
    ui_detail::duration(seconds);
    if(seconds==0) {finish();return;}
    // Keep premultiplied pixels, so fading a translucent overlay also interpolates its alpha.
    previous_={c.width(),c.height(),{c.data().begin(),c.data().end()}};
    type_=type;curve_=curve;duration_=seconds;time_=0;
}
void ScreenTransition::advance(float dt) {
    ui_detail::duration(dt);
    if(active() && (time_+=dt)>=duration_) finish();
}
void ScreenTransition::draw(Canvas& next) const {
    if(!active()) return;
    float t=std::clamp(ease(curve_,time_/duration_),0.f,1.f);
    int w=next.width(),h=next.height();
    int split=rounded(w*t);
    auto target=next.data();
    for(int y=0;y<h;++y) {
        int row=(y*previous_.h/h)*previous_.w;
        for(int x=0;x<w;++x) {
            if(type_==Transition::Wipe && x<split) continue;
            int srcX=x+(type_==Transition::Slide?split:0);
            auto& pixel=target[y*w+x];
            if(srcX>=w) continue;
            auto old=previous_.pixels[row+srcX*previous_.w/w];
            if(type_==Transition::Fade) {
                // Round once per component. Color::mix rounds both terms separately.
                auto lerp=[&](int shift) {
                    return Color(rounded(std::lerp(float((old>>shift)&255),float((pixel>>shift)&255),t)))<<shift;
                };
                pixel=lerp(0)|lerp(8)|lerp(16)|lerp(24);
            } else pixel=old;
        }
    }
}
} // namespace px
