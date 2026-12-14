#include "ui_internal.hpp"

namespace px {
using namespace ui_detail;

void UI::begin(Canvas& dest,const Input& in,Rect area,float dt) {
    if(dest_) throw std::logic_error("UI frame already open");
    duration(dt);
    if(player<0 || player>=int(in.pads.size())) throw std::invalid_argument("Invalid UI gamepad");
    if(theme.fontSize<1 || theme.fontSize>512 || theme.padding<0 || theme.padding>4096 ||
       !std::isfinite(theme.response) || !std::isfinite(theme.pulse) ||
       std::abs(double(theme.lift))>4096 || std::abs(double(theme.press))>4096)
        throw std::invalid_argument("Invalid UI theme");
    if(area.w==0 && area.h==0) area={0,0,dest.width(),dest.height()};
    if(area.w<=0 || area.h<=0) throw std::invalid_argument("Invalid UI area");
    dest_=&dest;
    viewport_=area;
    clips_.push_back({canvasClip(dest,area)});
    in_=in;
    ++frame_;
    dt_=dt;
    time_+=dt;
    Point previous=pointer_;
    pointer_={area.x+int(std::floor(in.cursor.x*area.w)),area.y+int(std::floor(in.cursor.y*area.h))};
    if(previous.x!=pointer_.x || previous.y!=pointer_.y || in.clicked) usingKeys_=false;
    focusTime_+=dt;
    inside_=in.inside;
    lastHot_=hot_;hot_=0;
    editing_=blocked_=consumed_=overScroll_=mouseUsed_=false;
    navMoved_=dropTaken_=false;
    scope_=0;scrollCount_=0;stepX_=0;
    seen_.clear();tip_.reset();captureAreas_.clear();
    last_.swap(nodes_);nodes_.clear();
    const bool cancel=in.pressed(Key::Escape)||pad().pressed(PadButton::B);
    if(in.cancelled) {
        cancelPointer();focus(0);blocked_=true;
    } else if(cancel && (drag_||thumb_)) {
        cancelPointer();blocked_=true;
    } else if(cancel && focus_ && focus_==editor_.id) {
        if(in.preedit.empty()) {focus(0);blocked_=true;}
    } else if(cancel && topPopup()) {
        closePopup();
    }
    if(in.clicked) {
        cancelPointer();
        // Preserve the editor selection on a click inside the same field.
        focus_=0;
    }
    if(drag_ && !drag_->started) {
        float dx=float(pointer_.x-drag_->origin.x),dy=float(pointer_.y-drag_->origin.y);
        if(std::hypot(dx,dy)>=drag_->threshold) drag_->started=true;
    }
    if(!blocked_ && !in.clicked && in.preedit.empty() && (!dragging() || drag_->keyboard)) navigate();
    if(drag_ && drag_->keyboard)
        drag_->release=in_.pressed(Key::Enter)||in_.pressed(Key::Space)||pad().pressed(PadButton::A);
}
void UI::end() {
    if(!dest_) throw std::logic_error("Missing begin()");
    bool invalid=clips_.size()!=1 || !opacity_.empty() || scope_!=0;
    if(!invalid) drawTop();
    clips_.clear();opacity_.clear();scope_=0;
    dest_=nullptr;
    auto found=[&](Id id){
        return std::any_of(nodes_.begin(),nodes_.end(),[&](auto& n){return n.id==id && n.scope==topPopup();});
    };
    mouseUsed_|=active_ || thumb_ || drag_ || overScroll_ || hot_;
    if(drag_ && drag_->keyboard) {
        if(dropTaken_ || !found(focus_)) cancelPointer();
    } else if(!in_.mouseDown || (active_ && !found(active_) && !dragging()) ||
              (thumb_ && !seen_.contains(thumb_))) cancelPointer();
    if(focus_ && !found(focus_) && !blocked_) focus(0);
    if(focus_!=editor_.id) {editing_=false;editor_={};}
    if(!hot_) hoverTime_=0;
    if(frame_%60==0) std::erase_if(motion_,[&](auto& pair){return pair.second.frame+60<frame_;});
    if(invalid) throw std::logic_error("Unbalanced UI clip, opacity or popup");
}
void UI::cancelPointer() {
    active_=thumb_=0;
    drag_.reset();
}
void UI::focus(Id id) {
    if(focus_!=id) {navMoved_=true;focusTime_=0;}
    focus_=id;
    if(editor_.id!=id) {editor_={};editing_=false;}
}
void UI::navigate() {
    auto& p=pad();
    bool tab=in_.pressed(Key::Tab);
    bool reverse=in_.down(Key::Shift)||in_.down(Key::RightShift);
    auto dir=[&](Key neg,Key pos,PadButton a,PadButton b,PadAxis axis) {
        float stick=p.axis(axis);
        return int(in_.down(pos)||p.down(b)||stick>.6f)-int(in_.down(neg)||p.down(a)||stick<-.6f);
    };
    int x=dir(Key::Left,Key::Right,PadButton::Left,PadButton::Right,PadAxis::LeftX);
    int y=dir(Key::Up,Key::Down,PadButton::Up,PadButton::Down,PadAxis::LeftY);
    int dx=int(in_.pressed(Key::Right)||p.pressed(PadButton::Right))-
           int(in_.pressed(Key::Left)||p.pressed(PadButton::Left));
    int dy=int(in_.pressed(Key::Down)||p.pressed(PadButton::Down))-
           int(in_.pressed(Key::Up)||p.pressed(PadButton::Up));
    if(x!=axisX_ || y!=axisY_) {
        repeatDelay_=.35f;
        if(x) dx=x;
        if(y) dy=y;
    } else if((x||y) && (repeatDelay_-=dt_)<=0) {
        dx=x;dy=y;repeatDelay_=.09f;
    }
    axisX_=x;axisY_=y;
    if(!tab && !dx && !dy) return;
    usingKeys_=true;
    std::vector<const Node*> group;
    int current=-1;
    for(auto& n:last_) if(n.scope==topPopup()) {
        if(n.id==focus_) current=int(group.size());
        group.push_back(&n);
    }
    if(group.empty()) return;
    if(tab || current<0) {
        int count=int(group.size());
        bool back=tab?reverse:(dy<0||dx<0);
        int index=current<0?(back?count-1:0):(current+(back?-1:1)+count)%count;
        focus(group[index]->id);
        return;
    }
    auto& src=*group[current];
    if(dx && src.kind==Kind::Slider) {stepX_=dx;return;}
    if(src.kind==Kind::Field && (dx || !in_.preedit.empty())) return;
    if(dy) dx=0;
    auto& links=src.links;
    Id requested=dx<0?links.left:dx>0?links.right:dy<0?links.up:links.down;
    if(requested) for(auto* n:group) if(n->id==requested) {focus(requested);return;}
    auto center=[](Rect r){return Vec2{r.x+r.w*.5f,r.y+r.h*.5f};};
    float best=std::numeric_limits<float>::max();
    Id target=0;
    for(auto* n:group) {
        Vec2 d=center(n->bounds)-center(src.bounds);
        float forward=dx*d.x+dy*d.y;
        if(forward<=0) continue;
        float lateral=std::abs(dx?d.y:d.x);
        float score=forward+2*lateral+lateral*lateral/forward;
        if(score<best) {best=score;target=n->id;}
    }
    if(target) focus(target);
}
void UI::neighbors(Id id,Neighbors links) {
    for(auto& node:nodes_) if(node.id==id) {node.links=links;return;}
    if(!seen_.contains(id)) throw std::logic_error("Set neighbors after drawing the widget");
}
void UI::captureMouse(Rect r) {
    auto area=intersect(r,clip());
    if(area.w && area.h) {
        captureAreas_.push_back(area);
        if(inside_ && contains(area,pointer_)) mouseUsed_=true;
    }
}
bool UI::capturesMouse() const {
    return topPopup()||blocked_||hot_||active_||thumb_||drag_||overScroll_||mouseUsed_;
}
bool UI::capturesKeyboard() const {return topPopup()||blocked_||editing_||focus_||consumed_;}
Input UI::gameInput(const Input& raw) const {
    if(blocked_||topPopup()) return {};
    Input out=raw;
    bool over=false;
    if(raw.inside) {
        Point q{viewport_.x+int(std::floor(raw.cursor.x*viewport_.w)),
                viewport_.y+int(std::floor(raw.cursor.y*viewport_.h))};
        for(auto r:captureAreas_) if(contains(r,q)) {over=true;break;}
        for(auto& n:nodes_) if(n.scope==0 && contains(n.hitBox,q)) {over=true;break;}
    }
    if(capturesMouse()||over) {
        out.buttons.fill(false);out.clicks.fill(false);
        out.clicked=out.mouseDown=out.inside=false;
        out.scroll=0;
    }
    if(capturesKeyboard() || (over&&raw.clicked)) {
        out.edge.fill(false);out.held.fill(false);out.repeat.fill(false);
        out.typed.clear();out.preedit.clear();
        out.pads.at(size_t(player))={};
    }
    return out;
}
Rect UI::clip() const {
    if(!dest_) throw std::logic_error("UI requires an active frame");
    return clips_.back().bounds;
}
bool UI::hit(Rect r) const {return inside_ && contains(clip(),pointer_) && contains(r,pointer_);}
void UI::pushClip(Rect r) {
    Rect area=intersect(clip(),r);
    clips_.push_back({area,clips_.back().scroll});
}
void UI::popClip() {
    if(clips_.size()<=1) throw std::logic_error("No matching clip");
    clips_.pop_back();
}
void UI::pushOpacity(float value) {
    if(!dest_ || !(value>=0 && value<=1)) throw std::invalid_argument("Invalid UI opacity");
    opacity_.push_back(opacity()*value);
}
void UI::popOpacity() {
    if(opacity_.empty()) throw std::logic_error("No matching opacity");
    opacity_.pop_back();
}
void UI::reserveId(Id id) {
    if(!id || !seen_.insert(id).second)
        throw std::invalid_argument("Widget IDs must be unique and nonzero");
}
bool UI::widget(Id id,Rect r,Kind kind) {
    Rect area=intersect(r,clip());
    reserveId(id);
    int scroll=clips_.back().scroll;
    if(!scroll && (!area.w || !area.h)) return false;
    if(enabled && r.w>0 && r.h>0) nodes_.push_back({id,scope_,r,kind,scroll,{},area});
    if(!area.w || !area.h) return false;
    if(interactive()) {
        // Finishing a text field must not confirm the next button in a dialog.
        if(scope_ && !focus_ && !in_.clicked && !consumed_) focus(id);
        if(hit(r) && !thumb_ && !usingKeys_) {
            hot_=id;
            hoverTime_=lastHot_==id?hoverTime_+dt_:0;
            if(in_.clicked) {
                active_=id;
                focus(id);
                navMoved_=false;
            }
        }
    }
    auto& m=motion_[id];
    m.frame=frame_;m.enabled=interactive();
    float rate=theme.response>0?std::min(1.f,dt_/theme.response):1;
    auto approach=[&](float from,bool on){return std::clamp(from+(on?rate:-rate),0.f,1.f);};
    m.highlight=approach(m.highlight,interactive() && (hot_==id || focus_==id));
    m.hold=approach(m.hold,interactive() && active_==id && in_.mouseDown);
    return true;
}
WidgetState UI::state(Id id) const {
    auto it=motion_.find(id);
    if(it==motion_.end() || it->second.frame!=frame_) return {.enabled=false};
    auto& m=it->second;
    return {hot_==id,focus_==id,active_==id&&in_.mouseDown,m.enabled,m.highlight,m.hold};
}
bool UI::confirm(Id id) const {
    return interactive() && !dragging() && ((active_==id && !in_.mouseDown && hot_==id) ||
        (focus_==id && (in_.pressed(Key::Enter) || in_.pressed(Key::Space) || pad().pressed(PadButton::A))));
}
bool UI::interact(Id id,Rect r) {return widget(id,r) && confirm(id);}

void UI::openPopup(Id id,Popup kind) {
    if(!id) throw std::invalid_argument("Invalid popup ID");
    if(isOpen(id)) return;
    popups_.push_back({id,focus_,kind});
    focus(0);cancelPointer();hot_=0;tip_.reset();
    if(dest_) blocked_=true;
}
bool UI::isOpen(Id id) const {
    return std::any_of(popups_.begin(),popups_.end(),[&](auto& p){return id==p.id;});
}
bool UI::beginPopup(Id id,Rect r) {
    if(!isOpen(id)) return false;
    if(!dest_ || scope_ || clips_.size()!=1) throw std::logic_error("Draw popups after the main UI");
    reserveId(id);
    auto& popup=*std::find_if(popups_.begin(),popups_.end(),[&](auto& p){return id==p.id;});
    if(topPopup()==id && !blocked_ && popup.kind==Popup::Menu && in_.clicked && !hit(r)) {
        closePopup();
        return false;
    }
    if(popup.kind==Popup::Modal) fill(viewport_,theme.scrim);
    pushClip(r);scope_=id;
    return true;
}
void UI::endPopup() {
    if(!scope_ || clips_.size()!=2) throw std::logic_error("Unbalanced popup");
    popClip();scope_=0;
}
void UI::closePopup() {
    if(popups_.empty()) return;
    Id saved=popups_.back().saved;
    popups_.pop_back();
    cancelPointer();tip_.reset();hot_=0;
    focus(saved);
    if(dest_) blocked_=true;
}
void UI::dragSource(Id id,DragData data,float threshold) {
    if(!dest_||!seen_.contains(id)) throw std::logic_error("Drag source needs a widget");
    if(!(threshold>=0 && std::isfinite(threshold))) throw std::invalid_argument("Invalid drag threshold");
    if(!interactive() || id!=active_ || !in_.clicked || !in_.mouseDown) return;
    if(data.preview) {
        validateSprite(*data.preview);
        if(data.previewSize.w<=0 || data.previewSize.h<=0)
            data.previewSize={data.preview->w,data.preview->h};
    }
    drag_=Drag{id,std::move(data),pointer_,threshold};
}
bool UI::carry(Id id,DragData data) {
    if(!dest_||!seen_.contains(id)) throw std::logic_error("Carry needs a widget");
    if(!interactive() || dragging() || focus_!=id) return false;
    if(data.preview) {
        validateSprite(*data.preview);
        if(data.previewSize.w<=0 || data.previewSize.h<=0)
            data.previewSize={data.preview->w,data.preview->h};
    }
    usingKeys_=true;
    drag_=Drag{id,std::move(data),{},0,true,true};
    return true;
}
std::optional<Drop> UI::dropTarget(Rect r,uint64_t type,Id slot) {
    if(!interactive()||!dragging()||dropTaken_||drag_->data.type!=type) return {};
    if(drag_->keyboard?(!slot||focus_!=slot):!hit(r)) return {};
    fill(r,fade(theme.accent,.16f));border(r,theme.accent);
    if(drag_->keyboard?!drag_->release:in_.mouseDown) return {};
    dropTaken_=true;
    return Drop{drag_->source,drag_->data};
}
void UI::tooltip(Id id,std::string_view text,float delay,int maxWidth) {
    duration(delay);
    if(!dest_||!seen_.contains(id)||maxWidth<=0) throw std::invalid_argument("Invalid tooltip");
    if(!interactive()||drag_||text.empty()) return;
    if(hot_==id && hoverTime_>=delay) tip_=Tip{std::string(text),maxWidth,pointer_};
    else if(focus_==id && (usingKeys_||!inside_) && focusTime_>=delay && !nodes_.empty()) {
        for(auto& n:nodes_) if(n.id==id) tip_=Tip{std::string(text),maxWidth,{n.bounds.x,n.bounds.y+n.bounds.h}};
    }
}
void UI::drawTop() {
    if(dragging() && !dropTaken_ && (in_.mouseDown || drag_->keyboard)) {
        auto& d=drag_->data;
        Point point=pointer_;
        if(drag_->keyboard) for(auto& n:nodes_) if(n.id==focus_)
            point={n.bounds.x+n.bounds.w/2,n.bounds.y+n.bounds.h/2};
        if(d.preview) image({point.x-d.previewSize.w/2,point.y-d.previewSize.h/2,
                              d.previewSize.w,d.previewSize.h},*d.preview,rgb(0xffffff,200));
        return;
    }
    if(!tip_ || blocked_) return;
    Rect vp=clip();
    int pad=theme.padding;
    if(vp.w<=2*pad || vp.h<=2*pad) return;
    TextStyle style{.size=theme.fontSize,.color=theme.text,.wrap=std::min(tip_->width,vp.w-2*pad)};
    auto size=font_.measure(tip_->text,style);
    int w=std::min(vp.w,size.width+2*pad),h=std::min(vp.h,size.height+2*pad);
    int x=std::clamp(tip_->at.x+12,vp.x,vp.x+vp.w-w),y=tip_->at.y+16;
    if(y+h>vp.y+vp.h) y=std::max(vp.y,tip_->at.y-h-8);
    Rect box{x,y,w,h};
    fill(box,theme.tip);border(box,theme.accent);
    font_.draw(*dest_,{x+pad,y+pad},tip_->text,style,box);
}
} // namespace px
