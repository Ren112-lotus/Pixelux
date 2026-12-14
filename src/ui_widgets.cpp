#include "ui_internal.hpp"

namespace px {
using namespace ui_detail;
void UI::fill(Rect r,Color color) {
    auto a=intersect(r,clip());
    if(a.w && a.h) dest_->rect(a.x,a.y,a.w,a.h,fade(color,opacity()));
}
void UI::border(Rect r,Color c) {
    if(r.w<1||r.h<1) return;
    fill({r.x,r.y,r.w,1},c);
    if(r.h>1) fill({r.x,r.y+r.h-1,r.w,1},c);
    if(r.h>2) {
        fill({r.x,r.y+1,1,r.h-2},c);
        if(r.w>1) fill({r.x+r.w-1,r.y+1,1,r.h-2},c);
    }
}
void UI::panel(Rect r,Color color) {fill(r,color);}
void UI::panel(Rect r,const NineSlice& skin) {
    Rect a=clip();
    if(a.w && a.h) skin.draw(*dest_,r,a,opacity());
}
void UI::image(Rect r,const Sprite& sprite,Color tint) {
    auto area=clip();
    validateSprite(sprite);
    blit(*dest_,sprite,{0,0,sprite.w,sprite.h},r,area,fade(tint,opacity()));
}
void UI::label(Rect r,std::string_view text,Align align) {
    auto area=intersect(r,clip());
    if(!area.w || !area.h) return;
    TextStyle style{theme.fontSize,fade(enabled?theme.text:theme.muted,opacity())};
    int w=font_.measure(text,style).width;
    int dx=align==Align::Center?(r.w-w)/2:align==Align::End?r.w-w-theme.padding:theme.padding;
    font_.draw(*dest_,{r.x+dx,r.y+(r.h-theme.fontSize)/2},text,style,area);
}
TextMetrics UI::rich(Rect r,const RichText& text,TextStyle style) {
    auto area=intersect(r,clip());
    if(!style.wrap) style.wrap=r.w;
    style.color=fade(style.color,opacity());
    style.edge=fade(style.edge,opacity());
    if(!area.w || !area.h) return font_.measureRich(text,style);
    return font_.drawRich(*dest_,{r.x,r.y},text,style,time_,area);
}
Rect UI::box(Id id,Rect r,bool selected,const UISkin* override) {
    auto s=state(id);
    auto& skin=override?*override:theme.button;
    int dy=int(std::round(theme.press*s.hold-theme.lift*s.highlight));
    r.y+=dy;
    float pulse=1-std::clamp(theme.pulse,0.f,1.f)*(.5f+.5f*std::cos(5*time_));
    int glow=std::clamp(theme.glow,0,64);
    if(s.highlight>0) for(int i=glow;i>0;--i) {
        float intensity=s.highlight*pulse*float(glow-i+1)/(glow+1);
        border({r.x-i,r.y-i,r.w+2*i,r.h+2*i},fade(theme.accent,intensity*intensity*.48f));
    }
    const NineSlice* surface=&skin.normal;
    if(!enabled && skin.disabled) surface=&skin.disabled;
    else if(s.pressed && skin.pressed) surface=&skin.pressed;
    else if(s.hovered && skin.hover) surface=&skin.hover;
    else if(selected && skin.selected) surface=&skin.selected;
    else if(s.focused && skin.focused) surface=&skin.focused;
    if(*surface) {
        panel(r,*surface);
        if(!enabled && !skin.disabled) fill(r,fade(theme.background,.6f));
    } else {
        Color base=selected?theme.active:theme.background;
        base=mix(base,theme.hover,s.highlight);
        base=mix(base,theme.active,s.hold);
        if(!enabled) base=fade(base,.5f);
        fill(r,base);
    }
    if((s.focused && !skin.focused) || (selected && !skin.selected))
        border(r,fade(theme.accent,pulse));
    return r;
}
bool UI::button(Id id,Rect r,std::string_view text) {
    if(!widget(id,r)) return false;
    label(box(id,r),text,Align::Center);
    return confirm(id);
}
bool UI::imageButton(Id id,Rect r,const Sprite& sprite,bool selected,const UISkin* skin) {
    if(!widget(id,r)) return false;
    validateSprite(sprite);
    int p=theme.padding;
    Rect area=inset(box(id,r,selected,skin),{p,p,p,p});
    float fit=std::min(float(area.w)/sprite.w,float(area.h)/sprite.h);
    Size size{int(std::round(fit*sprite.w)),int(std::round(fit*sprite.h))};
    image(anchor(area,size,{.5f,.5f},{.5f,.5f}),sprite,enabled?rgb(0xffffff):theme.muted);
    return confirm(id);
}
bool UI::checkbox(Id id,Rect r,std::string_view text,bool& value) {
    if(!widget(id,r)) return false;
    bool changed=confirm(id);
    if(changed) value=!value;
    r=box(id,r);
    int side=std::min({r.w-2*theme.padding,r.h-2,theme.fontSize});
    if(side>0) {
        Rect box{r.x+theme.padding,r.y+(r.h-side)/2,side,side};
        fill(box,value?theme.accent:theme.track);
        if(value && side>=7) {
            int mid=side/2;
            for(int i=-side/4;i<=side/3;++i)
                fill({box.x+mid+i,box.y+mid+side/5-std::abs(i+side/10),1,2},theme.background);
        }
    }
    int dx=std::max(0,side)+theme.padding;
    label({r.x+dx,r.y,r.w-dx,r.h},text);
    return changed;
}
bool UI::slider(Id id,Rect r,float& value,float low,float high,float step) {
    if(!(low<high) || !std::isfinite(high-low) || step<0 || !std::isfinite(step) || !std::isfinite(value))
        throw std::invalid_argument("Invalid slider");
    if(!widget(id,r,Kind::Slider)) return false;
    float old=value;
    int margin=std::min(theme.padding,std::max(0,(r.w-1)/2));
    int width=std::max(1,r.w-2*margin-1);
    if(interactive()) {
        if(active_==id && (in_.mouseDown || in_.clicked))
            value=std::lerp(low,high,std::clamp(float(pointer_.x-r.x-margin)/width,0.f,1.f));
        if(focus_==id) {
            value+=stepX_*(step>0?step:(high-low)*.02f);
            if(in_.pressed(Key::Home)) value=low;
            if(in_.pressed(Key::End)) value=high;
        }
        if(step>0 && value!=old && value<high)
            value=float(low+std::round((double(value)-low)/step)*step);
        value=std::clamp(value,low,high);
    }
    float amount=std::clamp((value-low)/(high-low),0.f,1.f);
    int fillWidth=int(std::round(amount*width));
    r=box(id,r);
    pushClip(r);
    fill({r.x+margin,r.y+r.h/2-1,width,3},theme.track);
    fill({r.x+margin,r.y+r.h/2-1,fillWidth,3},theme.accent);
    fill({r.x+margin+fillWidth-2,r.y+3,5,r.h-6},theme.text);
    popClip();
    return old!=value;
}
Rect UI::scroll(Rect r,float& offset,int height) {return scroll(0,r,offset,height);}
Rect UI::scroll(Id id,Rect r,float& offset,int height) {
    if(height<0 || height>10000000 || r.h<=0 || r.w<=0 || !std::isfinite(offset))
        throw std::invalid_argument("Invalid scroll region");
    if(id) reserveId(id);
    int serial=++scrollCount_;
    captureMouse(r);
    int limit=std::max(0,height-r.h);
    bool over=interactive() && hit(r);
    if(over) {
        overScroll_=true;
        offset-=in_.scroll*3*theme.fontSize;
    }
    if(interactive()) for(auto& node:last_) {
        if(node.id!=focus_ || node.scope!=scope_ || node.scroll!=serial) continue;
        if(navMoved_) {
            if(node.bounds.y<r.y) offset+=node.bounds.y-r.y;
            else if(node.bounds.y+node.bounds.h>r.y+r.h)
                offset+=node.bounds.y+node.bounds.h-r.y-r.h;
        }
        if(in_.pressed(Key::PageUp)) offset-=r.h;
        if(in_.pressed(Key::PageDown)) offset+=r.h;
    }
    offset=std::clamp(offset,0.f,float(limit));
    Rect content=r;
    if(id && limit && r.w>12 && r.h>12) {
        Rect track{r.x+r.w-8,r.y,8,r.h};
        content.w-=10;
        int size=std::clamp(int(int64_t(r.h)*r.h/height),10,r.h-1);
        int travel=r.h-size;
        int pos=int(std::round(offset/limit*travel));
        if(over && hit(track) && in_.clicked) {
            thumb_=id;
            int y=pointer_.y-track.y;
            thumbDelta_=y>=pos && y<pos+size?y-pos:size/2;
        }
        if(interactive() && thumb_==id) {
            pos=std::clamp(pointer_.y-track.y-thumbDelta_,0,travel);
            offset=float(pos)*limit/travel;
        }
        fill(track,theme.track);
        fill({track.x,track.y+pos,track.w,size},theme.accent);
    }
    pushClip(content);
    clips_.back().scroll=serial;
    return {content.x,content.y-int(std::round(offset)),content.w,height};
}
} // namespace px
