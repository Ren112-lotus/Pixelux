#include "../examples/cli_help.hpp"
#include "gallery/controls.hpp"
#include "gallery/artifacts.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace gallery;
using namespace px;
constexpr int fps=30;
constexpr int perEffect=3*fps;
constexpr Id order[]={
    Id::WaterReflection,Id::PixelDistortion,Id::PixelAwareLighting,Id::Dynamic2DShadow,Id::PixelatedShadow,
    Id::VolumetricLighting,Id::VolumetricFog,Id::Bloom,Id::Halation,Id::PixelatedBloom,
    Id::PixelPerfectRendering,Id::DualResolutionRendering,Id::ColorGrading,Id::LUT,Id::PaletteQuantization,
    Id::OrderedDithering,Id::BlueNoiseDithering,Id::PaletteMapping,Id::PaletteCycling
};
static_assert(std::size(order)==stars);

class Reel final:public Game {
    std::unique_ptr<Game> gallery_;
public:
    int index=0;
    // Drive mouse gestures through the real controller at a fixed recording rate.
    void update(Context&,float) override {}
    void draw(Frame& frame,const Context& context) override {
        int j=index%perEffect;
        Id id=order[index/perEffect];
        if(!j) {
            Options o;
            o.feature=id;o.time=.34f;o.starred=true;
            gallery_=create(o);
            std::cerr<<int(id)<<" "<<item(id).name<<'\n';
        }
        Context sample=context;
        sample.input={};
        auto& in=sample.input;
        // Show ON, wipe to the unprocessed side, then return to ON.
        if(j==12 || j==68) in.edge[int(Key::C)]=true;
        if(j>=12 && j<68) {
            float phase=float(j-12)/55;
            float u=.5f-.49f*std::cos(6.2831853f*phase);
            in.inside=true;in.clicked=j==12;in.mouseDown=j<67;
            in.cursor={float(preview.x+u*preview.w)/dashboard.w,.5f};
        }
        gallery_->update(sample,1.f/fps);
        gallery_->draw(frame,sample);
    }
    void save(Size size,std::span<const Color> pixels) {
        if(size!=dashboard || std::fwrite(pixels.data(),sizeof(Color),pixels.size(),stdout)!=pixels.size())
            throw std::runtime_error("Cannot write raw frames to encoder");
        ++index;
    }
};
void saveBranding(const std::filesystem::path& directory) {
    auto& image=moth();
    image.save(directory/"moth.png");
    for(int n:{16,24,32,48,64,128,256}) {
        Canvas c({n,n});
        int h=std::max(1,n*image.h/image.w);
        c.blit(image,{0,0,image.w,image.h},{0,(n-h)/2,n,h});
        c.snapshot().save(directory/("icon-"+std::to_string(n)+".png"));
    }
}
}

int main(int argc,char** argv) try {
    constexpr std::string_view usage=
        "pixelux_gallery_reel --rgba | --icons folder\n";
    if(argc==2 && px::cli::help(argv[1],usage)) return 0;
    if(argc==3 && std::string_view(argv[1])=="--icons") {saveBranding(argv[2]);return 0;}
    if(argc!=2 || std::string_view(argv[1])!="--rgba") {
        std::cerr<<"Use tools/record-gallery.ps1 to pipe RGBA video into ffmpeg.\n";
        return 2;
    }
    std::set<Id> included(std::begin(order),std::end(order));
    for(const auto& entry:catalog)
        if(included.contains(entry.id)!=entry.star) throw std::logic_error("Incorrect starred tour");
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    std::cout.rdbuf(std::cerr.rdbuf());
    Reel reel;
    Config c;
    c.hidden=true;c.integerScale=false;
    c.window=solo;c.resolution=stage;
    c.limitFrames=perEffect*stars;
    c.readback=[&](Size size,std::span<const Color> pixels) {reel.save(size,pixels);};
    px::run(reel,c);
    return reel.index==c.limitFrames?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
