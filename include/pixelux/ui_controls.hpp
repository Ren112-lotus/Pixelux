#pragma once
#include <pixelux/devices.hpp>
#include <map>
#include <pixelux/ui_text.hpp>
#include <unordered_map>
#include <unordered_set>

namespace px {
struct DragData {
    uint64_t type=0,value=0;
    std::shared_ptr<const Sprite> preview;
    Size previewSize{};
};
struct Drop {
    uint64_t source;
    DragData data;
};
enum class Popup { Menu, Modal };
struct Neighbors { uint64_t left=0,right=0,up=0,down=0; };
struct WidgetState {
    bool hovered=false,focused=false,pressed=false,enabled=true;
    float highlight=0,hold=0;
};

// Immediate-mode UI. Use unique, stable, nonzero IDs. Keep UI alive between
// frames and call begin/end once per draw with Context::frameInput.
class UI {
public:
    using Id=uint64_t;
    explicit UI(Font font):font_(std::move(font)) {}
    Theme theme;
    bool enabled=true;
    int player=0;
    void begin(Canvas&,const Input&,Rect viewport={},float dt=1.f/60);
    void end();
    void panel(Rect,Color);
    void panel(Rect,const NineSlice&);
    void image(Rect,const Sprite&,Color tint=rgb(0xffffff));
    void label(Rect,std::string_view,Align=Align::Start);
    TextMetrics rich(Rect,const RichText&,TextStyle style={});
    void pushOpacity(float opacity);
    void popOpacity();
    void pushClip(Rect);
    void popClip();
    // Region for custom controls. Consumes input and participates in navigation.
    bool interact(Id,Rect);
    bool button(Id,Rect,std::string_view);
    bool imageButton(Id,Rect,const Sprite&,bool selected=false,const UISkin* skin=nullptr);
    bool checkbox(Id,Rect,std::string_view,bool& value);
    bool slider(Id,Rect,float& value,float low=0,float high=1,float step=0);
    bool field(Id,Rect,std::string& utf8,size_t maxLength=128);
    Rect scroll(Rect viewport,float& offset,int contentHeight);
    // Supply an ID for a draggable scrollbar. Pair either overload with popClip().
    Rect scroll(Id,Rect viewport,float& offset,int contentHeight);
    void focus(Id id);
    Id focused() const {return focus_;}
    void neighbors(Id,Neighbors);
    WidgetState state(Id) const;
    Point pointer() const {return pointer_;}
    // Reserve empty space between controls too, e.g. an inventory window.
    void captureMouse(Rect);
    bool capturesMouse() const;
    bool capturesKeyboard() const;
    bool editing() const {return editing_;}
    Input gameInput(const Input&) const;
    void blockInput() {blocked_=true;}
    // Call immediately after the source widget. The payload is copied at press.
    void dragSource(Id,DragData,float threshold=4);
    // Start a keyboard/controller drag on the focused widget. Drop via
    // Enter/Space/A at a matching focused target. Escape/B cancels.
    bool carry(Id,DragData);
    bool dragging() const {return drag_ && drag_->started;}
    Id dragId() const {return dragging()?drag_->source:0;}
    std::optional<Drop> dropTarget(Rect,uint64_t type,Id slot=0);
    void tooltip(Id,std::string_view,float delay=.45f,int maxWidth=260);
    // Open popups before the background pass, or from an activating widget.
    // Draw open popups back-to-front after the background widgets.
    void openPopup(Id,Popup kind=Popup::Menu);
    bool isOpen(Id) const;
    bool beginPopup(Id,Rect);
    void endPopup();
    void closePopup();
    Id topPopup() const {return popups_.empty()?0:popups_.back().id;}
    std::pair<size_t,size_t> selection() const;
    void selectAll();
private:
    enum class Kind { Button, Slider, Field };
    struct Node {
        Id id,scope;
        Rect bounds;
        Kind kind;
        int scroll=0;
        Neighbors links{};
        Rect hitBox{};
    };
    struct Clip {Rect bounds;int scroll=0;};
    struct Dialog {Id id,saved; Popup kind;};
    struct Drag {
        Id source;
        DragData data;
        Point origin;
        float threshold;
        bool started=false,keyboard=false,release=false;
    };
    struct Motion {float highlight=0,hold=0; uint64_t frame=0;bool enabled=true;};
    struct Tip {std::string text;int width;Point at;};
    struct EditState {std::u32string text;size_t caret=0,anchor=0;};
    struct Editor {
        Id id=0;
        size_t caret=0,anchor=0;
        int offset=0;
        std::vector<EditState> undo,redo;
        std::string previous;
    };
    Font font_;
    Canvas* dest_=nullptr;
    Rect viewport_{};
    Point pointer_{};
    Input in_{};
    bool inside_=false,editing_=false,blocked_=false,consumed_=false,overScroll_=false;
    bool navMoved_=false,dropTaken_=false,mouseUsed_=false;
    bool usingKeys_=false;
    int axisX_=0,axisY_=0,stepX_=0,scrollCount_=0,thumbDelta_=0;
    float dt_=0,time_=0,hoverTime_=0,focusTime_=0,repeatDelay_=0;
    Id focus_=0,hot_=0,active_=0,scope_=0,lastHot_=0,thumb_=0;
    uint64_t frame_=0;
    std::vector<Node> nodes_,last_;
    std::unordered_set<Id> seen_;
    std::vector<Clip> clips_;
    std::vector<Rect> captureAreas_;
    std::vector<float> opacity_;
    std::vector<Dialog> popups_;
    std::unordered_map<Id,Motion> motion_;
    std::optional<Drag> drag_;
    std::optional<Tip> tip_;
    Editor editor_;
    std::string clipboard_;
    const Gamepad& pad() const {return in_.pads.at(size_t(player));}
    Rect clip() const;
    bool hit(Rect) const;
    bool interactive() const {return enabled && !blocked_ && scope_==topPopup();}
    bool widget(Id,Rect,Kind=Kind::Button);
    bool confirm(Id) const;
    void navigate();
    void cancelPointer();
    void fill(Rect,Color);
    void border(Rect,Color);
    Rect box(Id,Rect,bool selected=false,const UISkin* skin=nullptr);
    void drawTop();
    void reserveId(Id);
    float opacity() const {return opacity_.empty()?1:opacity_.back();}
};
} // namespace px
