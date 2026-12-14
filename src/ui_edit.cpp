#include "ui_internal.hpp"

namespace px {
using namespace ui_detail;
namespace {
bool continuation(char32_t c) {
    return (c>=0x300&&c<=0x36f) || (c>=0xfe00&&c<=0xfe0f) ||
        (c>=0x1f3fb&&c<=0x1f3ff) || c==0x3099 || c==0x309a || c==0x200d;
}
bool boundary(std::u32string_view text,size_t at) {
    return !at || at>=text.size() || (!continuation(text[at]) && text[at-1]!=0x200d);
}
bool space(char32_t c) {return c==' '||c==0x3000||c=='\t';}
size_t step(std::u32string_view text,size_t pos,bool right,bool word) {
    if(right) {
        if(pos>=text.size()) return text.size();
        if(word) {
            while(pos<text.size()&&!space(text[pos])) ++pos;
            while(pos<text.size()&&space(text[pos])) ++pos;
        } else ++pos;
        while(!boundary(text,pos)) ++pos;
    } else {
        if(!pos) return 0;
        if(word) {
            while(pos&&space(text[pos-1])) --pos;
            while(pos&&!space(text[pos-1])) --pos;
        } else --pos;
        while(!boundary(text,pos)) --pos;
    }
    return pos;
}
}
std::pair<size_t,size_t> UI::selection() const {
    return std::minmax(editor_.caret,editor_.anchor);
}
void UI::selectAll() {
    if(editor_.id && editor_.id==focus_) {
        editor_.anchor=0;
        editor_.caret=decodeUtf8(editor_.previous).size();
    }
}
bool UI::field(Id id,Rect r,std::string& utf8,size_t limit) {
    if(!widget(id,r,Kind::Field)) return false;
    auto text=decodeUtf8(utf8);
    if(text.size()>100000 || text.find_first_of(U"\r\n")!=text.npos)
        throw std::invalid_argument("UI field requires a single line up to 100000 code points");
    limit=std::min<size_t>(limit,100000);
    bool changed=false;
    auto& e=editor_;
    int margin=theme.padding;
    Rect inner=inset(r,{margin,0,margin,0});
    if(interactive() && focus_==id) {
        editing_=consumed_=true;
        bool ctrl=in_.down(Key::Control)||in_.down(Key::RightControl)||in_.down(Key::Super)||in_.down(Key::RightSuper);
        bool shift=in_.down(Key::Shift)||in_.down(Key::RightShift);
        if(id!=e.id || e.previous!=utf8) {
            e={};e.id=id;e.caret=e.anchor=text.size();e.previous=utf8;
        }
        if(active_==id && (in_.clicked||in_.mouseDown)) {
            int x=pointer_.x-inner.x+e.offset;
            auto positions=font_.carets(utf8,theme.fontSize);
            size_t index=0;
            while(index<text.size() && positions[index]+positions[index+1]<x*2) ++index;
            while(!boundary(text,index)) ++index;
            e.caret=index;
            if(in_.clicked && !shift) e.anchor=index;
        }
        auto move=[&](size_t to) {
            e.caret=to;
            if(!shift) e.anchor=to;
        };
        auto snapshot=[&](){return EditState{text,e.caret,e.anchor};};
        auto storeUndo=[&] {
            if(e.undo.size()>=48) e.undo.erase(e.undo.begin());
            e.undo.push_back(snapshot());
            e.redo.clear();
        };
        auto restore=[&](auto& from,auto& to) {
            if(from.empty() || from.back().text.size()>limit) return;
            to.push_back(snapshot());
            auto entry=std::move(from.back());from.pop_back();
            e.caret=entry.caret;e.anchor=entry.anchor;text=std::move(entry.text);
        };
        auto replace=[&](size_t first,size_t last,std::u32string_view add) {
            size_t left=text.size()-(last-first);
            size_t count=std::min(add.size(),limit>left?limit-left:0);
            while(!boundary(add,count)) --count;
            if((!count && !add.empty()) || (!count && first==last)) return;
            storeUndo();
            text.replace(first,last-first,add.substr(0,count));
            e.caret=first+count;
            while(!boundary(text,e.caret)) ++e.caret;
            e.anchor=e.caret;
        };
        bool composing=!in_.preedit.empty();
        if(!composing) {
            if(ctrl && in_.pressed(Key::A)) selectAll();
            if(ctrl && in_.pressed(Key::Z) && !shift) restore(e.undo,e.redo);
            if(ctrl && (in_.pressed(Key::Y)||(shift&&in_.pressed(Key::Z)))) restore(e.redo,e.undo);
            if(in_.editingKey(Key::Home)) move(0);
            if(in_.editingKey(Key::End)) move(text.size());
            if(in_.editingKey(Key::Left)||in_.editingKey(Key::Right)) {
                bool right=in_.editingKey(Key::Right);
                auto [a,b]=selection();
                move(!shift && a!=b?(right?b:a):step(text,e.caret,right,ctrl));
            }
        }
        auto [a,b]=selection();
        bool cut=ctrl && in_.pressed(Key::X);
        bool paste=ctrl && in_.pressed(Key::V);
        auto& service=in_.textServices;
        if(!composing && a!=b && (cut||(ctrl && in_.pressed(Key::C)))) {
            clipboard_=encodeUtf8(std::u32string_view(text).substr(a,b-a));
            if(service && service->writeClipboard) service->writeClipboard(clipboard_);
            if(cut) replace(a,b,U"");
        } else if(!composing && (in_.editingKey(Key::Backspace)||in_.editingKey(Key::Delete))) {
            if(a==b) {
                if(in_.editingKey(Key::Backspace)) a=step(text,a,false,ctrl);
                else b=step(text,b,true,ctrl);
            }
            replace(a,b,U"");
        } else {
            std::u32string add=in_.typed;
            if(paste && !composing) add=decodeUtf8(service && service->readClipboard?service->readClipboard():clipboard_);
            std::erase_if(add,[](char32_t c){return c<32 || c==127;});
            if(!add.empty()) replace(a,b,add);
        }
        e.previous=encodeUtf8(text);
        changed=e.previous!=utf8;
        if(changed) utf8=e.previous;
        if(!composing && (in_.pressed(Key::Enter)||pad().pressed(PadButton::B))) focus(0);
    }
    r=box(id,r);
    inner=inset(r,{margin,0,margin,0});
    Rect area=intersect(clip(),inner);
    if(!area.w || !area.h) return changed;
    bool focused=interactive() && focus_==id && e.id==id;
    auto [a,b]=selection();
    size_t caret=focused?e.caret:text.size();
    size_t preStart=caret;
    bool preview=focused && !in_.preedit.empty();
    if(preview) {
        preStart=a;
        auto pre=in_.preedit.substr(0,100000-(text.size()-(b-a)));
        std::erase_if(pre,[](char32_t c){return c<32||c==127;});
        text.replace(a,b-a,pre);
        caret=a+pre.size();
    }
    std::string display=preview?encodeUtf8(text):utf8;
    auto positions=font_.carets(display,theme.fontSize);
    int y=r.y+(r.h-theme.fontSize)/2;
    int shift=0;
    if(focused) {
        e.offset=std::clamp(e.offset,positions[caret]-inner.w+1,positions[caret]);
        shift=e.offset=std::clamp(e.offset,0,std::max(0,positions.back()-inner.w+1));
    }
    int x=inner.x-shift;
    pushClip(inner);
    if(focused && a!=b && !preview)
        fill({x+positions[a],y,positions[b]-positions[a],theme.fontSize},fade(theme.accent,.4f));
    font_.draw(*dest_,{x,y},display,{theme.fontSize,fade(enabled?theme.text:theme.muted,opacity())},area);
    if(focused) {
        if(preview) fill({x+positions[preStart],y+theme.fontSize-1,
                          positions[caret]-positions[preStart],1},theme.accent);
        int cx=x+positions[caret];
        fill({cx,y,1,theme.fontSize},theme.accent);
        if(in_.textServices && in_.textServices->placeIme)
            in_.textServices->placeIme({float(cx-viewport_.x)/viewport_.w,
                                         float(y+theme.fontSize-viewport_.y)/viewport_.h});
    }
    popClip();
    return changed;
}
} // namespace px
