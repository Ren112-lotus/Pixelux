#include <pixelux/ui.hpp>
#include <stdexcept>

namespace px {
namespace {
Rect intersect(Rect a,Rect b) {
    int x=std::max(a.x,b.x),y=std::max(a.y,b.y);
    return {x,y,std::max(0,std::min(a.x+a.w,b.x+b.w)-x),std::max(0,std::min(a.y+a.h,b.y+b.h)-y)};
}
bool contains(Rect r,Point p) {
    return p.x>=r.x && p.x<r.x+r.w && p.y>=r.y && p.y<r.y+r.h;
}
}
Layout::Layout(Rect area,Axis axis,int gap):area_(area),axis_(axis),gap_(gap) {
    if(gap<0 || area.w<0 || area.h<0) throw std::invalid_argument("Invalid layout");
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
void UI::begin(Canvas& dest,const Input& in,Rect area) {
    if(dest_) throw std::logic_error("UI frame already open");
    if(area.w==0 && area.h==0) area={0,0,dest.width(),dest.height()};
    if(area.w<=0 || area.h<=0) throw std::invalid_argument("Invalid UI area");
    dest_=&dest;
    clips_.push_back(intersect({0,0,dest.width(),dest.height()},area));
    in_=in;
    pointer_={area.x+int(std::floor(in.cursor.x*area.w)),area.y+int(std::floor(in.cursor.y*area.h))};
    inside_=in.inside;
    hot_=0; editing_=false;
    if(in.clicked) {focus_=0;active_=0;}
    auto& pad=in.pads[0];
    bool back=(in.pressed(Key::Tab) && (in.down(Key::Shift)||in.down(Key::RightShift))) || pad.pressed(PadButton::Up);
    bool next=in.pressed(Key::Tab) || pad.pressed(PadButton::Down);
    if((back || next) && !order_.empty()) {
        auto it=std::find(order_.begin(),order_.end(),focus_);
        if(back) focus_=it==order_.end() || it==order_.begin()?order_.back():*(it-1);
        else focus_=it==order_.end() || ++it==order_.end()?order_.front():*it;
    }
    order_.clear();
}
void UI::end() {
    if(!dest_) throw std::logic_error("Missing begin()");
    bool unbalanced=clips_.size()!=1;
    clips_.clear();
    dest_=nullptr;
    if(!in_.mouseDown || std::find(order_.begin(),order_.end(),active_)==order_.end()) active_=0;
    if(std::find(order_.begin(),order_.end(),focus_)==order_.end()) focus_=0;
    if(unbalanced) throw std::logic_error("Missing popClip()");
}
Rect UI::clip() const {
    if(!dest_) throw std::logic_error("UI requires an active frame");
    return clips_.back();
}
bool UI::hit(Rect r) const {return inside_ && contains(clip(),pointer_) && contains(r,pointer_);}
bool UI::widget(Id id,Rect r) {
    if(!id || std::find(order_.begin(),order_.end(),id)!=order_.end())
        throw std::invalid_argument("Widget IDs must be unique and nonzero");
    auto area=intersect(r,clip());
    if(!area.w || !area.h) return false;
    order_.push_back(id);
    if(hit(r)) {
        hot_=id;
        if(in_.clicked) active_=focus_=id;
    }
    return true;
}
bool UI::confirm(Id id) const {
    return (active_==id && !in_.mouseDown && hot_==id) ||
           (focus_==id && (in_.pressed(Key::Enter) || in_.pressed(Key::Space) || in_.pads[0].pressed(PadButton::A)));
}
void UI::fill(Rect r,Color color) {
    auto a=intersect(r,clip());
    if(a.w && a.h) dest_->rect(a.x,a.y,a.w,a.h,color);
}
void UI::box(Id id,Rect r) {
    if(focus_==id) {
        fill(r,theme.accent);
        r={r.x+1,r.y+1,r.w-2,r.h-2};
    }
    fill(r,active_==id?theme.active:hot_==id?theme.hover:theme.background);
}
void UI::panel(Rect r,Color color) {fill(r,color);}
void UI::label(Rect r,std::string_view text,Align align) {
    auto area=intersect(r,clip());
    if(!area.w || !area.h) return;
    TextStyle style{theme.fontSize,theme.text};
    int w=font_.measure(text,style).width;
    int dx=align==Align::Center?(r.w-w)/2:align==Align::End?r.w-w-theme.padding:theme.padding;
    font_.draw(*dest_,{r.x+dx,r.y+(r.h-theme.fontSize)/2},text,style,area);
}
bool UI::button(Id id,Rect r,std::string_view text) {
    if(!widget(id,r)) return false;
    box(id,r);
    label(r,text,Align::Center);
    return confirm(id);
}
bool UI::checkbox(Id id,Rect r,std::string_view text,bool& value) {
    if(!widget(id,r)) return false;
    bool changed=confirm(id);
    if(changed) value=!value;
    box(id,r);
    int side=std::min({r.w-2,r.h-2,theme.fontSize});
    if(side>0) fill({r.x+theme.padding,r.y+(r.h-side)/2,side,side},value?theme.accent:theme.track);
    label({r.x+side+theme.padding,r.y,r.w-side-theme.padding,r.h},text);
    return changed;
}
bool UI::slider(Id id,Rect r,float& value,float low,float high,float step) {
    if(!(low<high) || step<0 || !std::isfinite(value)) throw std::invalid_argument("Invalid slider");
    if(!widget(id,r)) return false;
    float old=value;
    int margin=std::min(theme.padding,std::max(0,(r.w-1)/2));
    int width=std::max(1,r.w-2*margin-1);
    if(active_==id && (in_.mouseDown || in_.clicked))
        value=std::lerp(low,high,std::clamp(float(pointer_.x-r.x-margin)/width,0.f,1.f));
    if(focus_==id) {
        auto& pad=in_.pads[0];
        int d=int(in_.pressed(Key::Right)||pad.pressed(PadButton::Right))
             -int(in_.pressed(Key::Left)||pad.pressed(PadButton::Left));
        value+=d*(step>0?step:(high-low)*.02f);
    }
    if(step>0 && value!=old) value=low+std::round((value-low)/step)*step;
    value=std::clamp(value,low,high);
    int fillWidth=int(std::round((value-low)/(high-low)*width));
    box(id,r);
    fill({r.x+margin,r.y+r.h/2-1,width,3},theme.track);
    fill({r.x+margin,r.y+r.h/2-1,fillWidth,3},theme.accent);
    fill(intersect(r,{r.x+margin+fillWidth-2,r.y+3,5,r.h-6}),theme.text);
    return old!=value;
}
bool UI::field(Id id,Rect r,std::string& utf8,size_t limit) {
    if(!widget(id,r)) return false;
    bool changed=false;
    if(focus_==id) {
        auto text=decodeUtf8(utf8);
        if(in_.pressed(Key::Backspace) && !text.empty()) {text.pop_back();changed=true;}
        for(char32_t ch:in_.typed) if(ch>=32 && ch!=127 && text.size()<limit) {
            text.push_back(ch);
            changed=true;
        }
        if(changed) utf8=encodeUtf8(text);
        if(in_.pressed(Key::Escape) || in_.pressed(Key::Enter)) focus_=0;
        editing_=focus_==id;
    }
    box(id,r);
    auto content=focus_==id?utf8+"|":utf8;
    label(r,content,font_.measure(content,{theme.fontSize}).width>r.w-2*theme.padding?Align::End:Align::Start);
    return changed;
}
Rect UI::scroll(Rect r,float& offset,int height) {
    if(height<0 || r.h<=0 || r.w<=0) throw std::invalid_argument("Invalid scroll region");
    if(hit(r)) offset-=in_.scroll*3*theme.fontSize;
    offset=std::clamp(offset,0.f,float(std::max(0,height-r.h)));
    clips_.push_back(intersect(clip(),r));
    return {r.x,r.y-int(std::round(offset)),r.w,height};
}
void UI::popClip() {
    if(clips_.size()<=1) throw std::logic_error("No scroll clip");
    clips_.pop_back();
}
} // namespace px
