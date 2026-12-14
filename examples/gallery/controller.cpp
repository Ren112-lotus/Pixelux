#include "controls.hpp"
#include <optional>
#include <stdexcept>

namespace gallery {
namespace {
using namespace px;

// Time is intentionally absent. Re-rasterize the opaque control panel only on
// a change to its visible state. The preview itself can contain game UI.
struct Appearance {
    Id id;
    int first,hover;
    bool active,paused,stars,menu,jump,split,tour;
    std::string number;
    bool operator==(const Appearance&) const=default;
};
class Panel {
    Canvas image_;
    std::optional<Appearance> shown_;
public:
    void draw(Canvas& target,const Controls& controls) {
        const auto& o=controls.options;
        Appearance current{o.feature,controls.first,controls.hover,controls.on(),o.paused,
                           o.starred,controls.menu,controls.jumping,o.split,o.tour,controls.digits};
        if(!shown_ || *shown_!=current) {
            image_.resize(dashboard);
            drawPanel(image_,controls);
            shown_=std::move(current);
        }
        auto src=image_.data(),dst=target.data();
        int w=dashboard.w;
        std::copy_n(src.begin(),preview.y*w,dst.begin());
        for(int row=preview.y;row<preview.y+preview.h;row++) {
            int a=row*w,b=a+preview.x+preview.w;
            std::copy_n(src.begin()+a,preview.x,dst.begin()+a);
            std::copy_n(src.begin()+b,w-preview.w-preview.x,dst.begin()+b);
        }
        int offset=(preview.y+preview.h)*w;
        std::copy(src.begin()+offset,src.end(),dst.begin()+offset);
    }
};

class Gallery final : public Game {
    Controls controls_;
    Exhibits scenes_;
    Panel panel_;
    bool reset_=true;
    int rewind_=0;
public:
    explicit Gallery(Options options) : controls_(options) {}
    void resume() { reset_=true; }
    void update(Context& context,float dt) override {
        auto previous=controls_.options.feature;
        bool active=controls_.on();
        if(controls_.update(context.input,dt)) context.quit=true;
        auto extent=controls_.options.feature==Id::IntegerScaling?integerStage:stage;
        if(context.resolution!=extent) context.setResolution(extent.w,extent.h);
        if(previous!=controls_.options.feature || active!=controls_.on()) reset_=true;
    }
    void draw(Frame& frame,const Context&) override {
        auto& o=controls_.options;
        if(reset_) rewind_=o.paused?historyFrames(o.feature)-1:0;
        if(!o.paused) rewind_=0;
        float t=o.time-float(rewind_)/60.f;
        scenes_.paint(frame,o.feature,controls_.on(),t,o.panel,reset_);
        frame.fx.holdHistory=o.paused && !reset_ && lastTime_==t;
        lastTime_=t;
        if(o.split && controls_.on()) {
            auto size=frame.outputSize();
            Rect r=o.panel?preview:Rect{0,0,size.w,size.h};
            auto& before=frame.view(stage,r,o.divider,rgb(0xf1fffb));
            scenes_.paint(before,o.feature,false,t,false,reset_);
        }
        if(rewind_>0) --rewind_;
        if(o.panel) panel_.draw(frame.overlay(dashboard),controls_);
        reset_=false;
    }
private:
    float lastTime_=-1;
};

// Keep the lake object and its simulation intact while the gallery is open.
class WithGallery final : public Game {
    std::unique_ptr<Game> original_;
    Gallery gallery_{{}};
    bool open_=false,reset_=false,oldScale_=false,oldFilter_=false;
    Size oldSize_{};
    void swapMode(Context& c) {
        open_=!open_;
        if(open_) {
            oldSize_=c.resolution;
            oldScale_=c.integerScale;oldFilter_=c.pixelPerfect;
            c.setResolution(stage.w,stage.h);
            c.integerScale=false;c.pixelPerfect=true;
            gallery_.resume();
        } else {
            c.setResolution(oldSize_.w,oldSize_.h);
            c.integerScale=oldScale_;c.pixelPerfect=oldFilter_;
        }
        reset_=true;
    }
public:
    explicit WithGallery(std::unique_ptr<Game> game) : original_(std::move(game)) {
        if(!original_) throw std::invalid_argument("withGallery requires a game");
    }
    void update(Context& c,float dt) override {
        if(c.input.pressed(Key::F3)) {swapMode(c);return;}
        if(!open_) {original_->update(c,dt);return;}
        gallery_.update(c,dt);
        if(c.quit) {c.quit=false;swapMode(c);}
    }
    void draw(Frame& frame,const Context& c) override {
        if(open_) gallery_.draw(frame,c);
        else original_->draw(frame,c);
        if(reset_) {frame.fx.resetHistory=true;reset_=false;}
    }
};
} // namespace

std::unique_ptr<px::Game> create(Options options) {return std::make_unique<Gallery>(options);}
std::unique_ptr<px::Game> withGallery(std::unique_ptr<px::Game> original) {
    return std::make_unique<WithGallery>(std::move(original));
}
} // namespace gallery
