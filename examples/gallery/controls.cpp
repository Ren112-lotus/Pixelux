#include "controls.hpp"
#include <stdexcept>

namespace gallery {
using namespace px;
using namespace ui;

Controls::Controls(Options start) : options(start) {
    if(!valid(int(start.feature))) throw std::invalid_argument("Expected effect ID 1-154");
    rebuild();
    if(start.starred && !item(start.feature).star) options.feature=list.front();
    reveal(true);
}
void Controls::rebuild() {
    list.clear();
    for(auto& entry:catalog) if(!options.starred || entry.star) list.push_back(entry.id);
}
int Controls::selected() const {
    return int(std::find(list.begin(),list.end(),options.feature)-list.begin());
}
bool Controls::hasGroup(int group) const {
    return std::any_of(list.begin(),list.end(),[group](Id id){return item(id).group==group;});
}
void Controls::reveal(bool center) {
    int active=selected();
    if(center) first=active-rowCount/2;
    else first=std::clamp(first,active-rowCount+1,active);
    first=std::clamp(first,0,std::max(0,int(list.size())-rowCount));
}
void Controls::cancel() {
    digits.clear();
    jumping=menu=false;
}
void Controls::choose(Id id,bool center) {
    if(!valid(int(id))) return;
    if(options.starred && !item(id).star) {
        options.starred=false;
        rebuild();
        center=true;
    }
    options.feature=id;
    tourTime_=0;
    reveal(center);
    cancel();
}
void Controls::filter(bool starred) {
    if(options.starred!=starred) {
        options.starred=starred;
        rebuild();
        auto current=std::lower_bound(list.begin(),list.end(),options.feature);
        choose(current==list.end()?list.front():*current,true);
    } else choose(options.feature,true);
}
void Controls::step(int delta) {
    int size=int(list.size());
    int index=(selected()+delta%size+size)%size;
    choose(list[index]);
}
void Controls::goToGroup(int group) {
    auto firstMatch=std::find_if(list.begin(),list.end(),[&](Id id){return item(id).group==group;});
    if(firstMatch!=list.end()) {
        choose(*firstMatch);
        first=std::min(selected(),std::max(0,int(list.size())-rowCount));
    }
}
void Controls::category(int delta) {
    int group=item(options.feature).group;
    for(int i=0;i<groupCount;++i) {
        group=(group+delta+groupCount)%groupCount;
        if(hasGroup(group)) {goToGroup(group);break;}
    }
}
int Controls::hit(Point p) const {
    if(!options.panel) return Image;
    if(contains(all,p)) return All;
    if(contains(starsOnly,p)) return Stars;
    if(contains(prevGroup,p)) return PrevGroup;
    if(contains(nextGroup,p)) return NextGroup;
    if(contains(groupMenu,p)) return Menu;
    if(contains(jumpBox,p)) return Jump;
    if(contains(pause,p)) return Pause;
    if(contains(toggle,p)) return Toggle;
    if(contains(expand,p)) return Expand;
    if(contains(compareMode,p)) return Split;
    if(contains(autoAdvance,p)) return Tour;
    if(contains(prev,p)) return Prev;
    if(contains(next,p)) return Next;
    if(contains(preview,p)) return Image;
    for(int i=0;i<rowCount;++i) {
        if(!contains(row(i),p)) continue;
        if(menu) return i<groupCount && hasGroup(i)?groupBase+i:Nothing;
        if(first+i<int(list.size())) return int(list[first+i]);
    }
    return Nothing;
}
void Controls::click(int target) {
    if(target>=groupBase) {goToGroup(target-groupBase);return;}
    if(valid(target)) {choose(Id(target));return;}
    bool wasMenu=menu;
    cancel();
    switch(target) {
    case All: filter(false);break;
    case Stars: filter(true);break;
    case PrevGroup: category(-1);break;
    case NextGroup: category(1);break;
    case Menu: menu=!wasMenu; break;
    case Jump: jumping=true;break;
    case Pause: options.paused=!options.paused; break;
    case Tour:
        tourTime_=0;
        options.tour=!options.tour;
        if(options.tour) options.paused=false;
        break;
    case Toggle: case Image: options.enabled=!options.enabled;break;
    case Split:
        options.split=!options.split;
        if(options.split) options.enabled=true;
        break;
    case Expand: options.panel=!options.panel;break;
    case Prev: step(-1);break;
    case Next: step(1);break;
    default: break;
    }
}
void Controls::enterNumber() {
    if(digits.empty()) {cancel();return;}
    int number=std::stoi(digits);
    if(valid(number)) choose(Id(number),true);
}
bool Controls::update(const Input& in,float dt) {
    if(in.pressed(Key::Escape)) {
        if(menu || jumping) cancel(); else return true;
    }
    if(in.pressed(Key::F)) filter(!options.starred);
    if(in.pressed(Key::Tab)) click(Expand);
    if(in.pressed(Key::P)) click(Pause);
    if(in.pressed(Key::C)) click(Split);
    if(in.pressed(Key::T)) click(Tour);
    if(in.pressed(Key::Space)) click(Toggle);
    if(in.pressed(Key::PageUp)) category(-1);
    if(in.pressed(Key::PageDown)) category(1);
    if(in.pressed(Key::Home)) choose(list.front());
    if(in.pressed(Key::End)) choose(list.back());
    int dir=(in.down(Key::Down)||in.down(Key::Right))-(in.down(Key::Up)||in.down(Key::Left));
    int edge=(in.pressed(Key::Down)||in.pressed(Key::Right))-(in.pressed(Key::Up)||in.pressed(Key::Left));
    if(edge) {
        step(edge);
        repeat_=.38f;
    } else if(dir && (repeat_-=dt)<=0) {
        step(dir);
        repeat_=.085f;
    }
    if(in.pressed(Key::G)) {options.panel=true; click(Jump);}
    for(int digit=0;digit<10;++digit) {
        if(!in.pressed(Key(int(Key::Num0)+digit)) && !in.edge[320+digit]) continue;
        menu=false;
        options.panel=true;
        jumping=true;
        if(digits.size()==3) digits.clear();
        digits+=char('0'+digit);
    }
    if(in.pressed(Key::Backspace) && !digits.empty()) digits.pop_back();
    if(in.pressed(Key::Enter) || in.edge[335]) {
        if(jumping) enterNumber();
        else if(menu) cancel();
        else click(Toggle);
    }
    compare=in.down(Key::B);
    Point p{int(in.cursor.x*dashboard.w),int(in.cursor.y*dashboard.h)};
    if(in.inside && in.scroll!=0) {
        wheel_+=in.scroll;
        int distance=std::clamp(int(wheel_),-12,12);
        wheel_-=int(wheel_);
        if(options.panel && p.x<392 && !menu)
            first=std::clamp(first-distance*3,0,std::max(0,int(list.size())-rowCount));
        else if(distance) step(-distance);
    }
    hover=in.inside?hit(p):Nothing;
    if(in.clicked && in.inside && hover==Image && options.split && on()) {
        dragging_=true;
        cancel();
    } else if(in.clicked && in.inside) {
        click(hover);
        hover=hit(p);
    }
    if(dragging_) {
        float u=options.panel?float(p.x-preview.x)/preview.w:in.cursor.x;
        options.divider=std::clamp(u,.01f,.99f);
        if(!in.mouseDown || !options.split) dragging_=false;
    }
    if(!atStart_ && !options.paused) {
        options.time+=dt;
        if(options.tour && !menu && !jumping && !compare && !dragging_) {
            tourTime_+=dt;
            if(tourTime_>=4.f) step(1);
        }
    }
    atStart_=false;
    return false;
}
} // namespace gallery
