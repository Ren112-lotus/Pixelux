#include "gallery/exhibits.hpp"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>

namespace {
using namespace px;
using namespace gallery;
enum class Mode { Off, On, Split, Panel };

struct Scan final : Game {
    int id=1,frame=0,warmup=0,failures=0,panelFailures=0;
    Mode mode=Mode::Off;
    std::unique_ptr<Game> demo=create({Id::PixelPerfectRendering,.86f,false,false,false,true});
    std::vector<Color> reference,enabled;
    std::filesystem::path output;
    std::ofstream csv;

    int totalFrames() const {
        int n=0;
        for(auto& entry:catalog) n+=2*historyFrames(entry.id)+2;
        return n;
    }
    int divider() const { return (id%2?1:3)*preview.w/4; }
    void update(Context&,float) override {}
    void draw(Frame& f,const Context& context) override {
        // Drive the same controller as the executable. Send one event per
        // rendered frame, independent of the engine's fixed-step accumulator.
        Context c=context;
        auto& in=c.input;
        in={};
        if(warmup==0) {
            if(mode==Mode::Off && id>1) {
                in.edge[int(Key::Tab)]=true;
                in.edge[int(Key::Right)]=true;
                in.edge[int(Key::C)]=true;
                in.edge[int(Key::Space)]=true;
            }
            if(mode==Mode::On) in.edge[int(Key::Space)]=true;
            if(mode==Mode::Split) {
                in.edge[int(Key::C)]=true;
                in.inside=in.clicked=true;
                in.cursor={.5f,.5f};
            }
            if(mode==Mode::Panel) {
                in.edge[int(Key::Tab)]=true;
                in.inside=in.clicked=true;
                in.cursor={(preview.x+divider()+.5f)/dashboard.w,.5f};
            }
        }
        demo->update(c,1.f/120);
        demo->draw(f,c);
        if(mode!=Mode::Panel && f.overlayImage() && !scaledOutput(Id(id)))
            throw std::runtime_error("Unexpected panel");
    }
    void save(Size size,std::span<const Color> pixels) {
        if(output.empty()) return;
        std::ostringstream name;
        name<<std::setfill('0')<<std::setw(3)<<id<<(mode==Mode::On?"-on.png":"-off.png");
        Sprite shot{size.w,size.h,{pixels.begin(),pixels.end()}};
        shot.save(output/name.str());
    }
    // Verify the visible dashboard too. Its preview alternates between two
    // mouse-selected divider positions, with the exact raw images as the oracle.
    void checkPanel(Size size,std::span<const Color> pixels) {
        if(size!=dashboard) throw std::runtime_error("Missing dashboard");
        const int scale=scaledOutput(Id(id))?1:2;
        const int split=divider();
        size_t incorrect=0;
        for(int y=0;y<preview.h;++y) {
            for(int x=0;x<preview.w;++x) {
                auto n=(y/scale)*(preview.w/scale)+x/scale;
                Color expected=x<split?reference[n]:x==split?rgb(0xf1fffb):enabled[n];
                incorrect+=pixels[(y+preview.y)*size.w+x+preview.x]!=expected;
            }
        }
        if(incorrect) {
            std::cerr<<"ERR dashboard "<<id<<": "<<incorrect<<" mismatches\n";
            ++panelFailures;
        }
    }
    void readback(Size size,std::span<const Color> pixels) {
        ++frame;
        if(mode==Mode::Panel) {
            checkPanel(size,pixels);
            mode=Mode::Off;
            ++id;
            return;
        }
        if(mode!=Mode::Split && ++warmup<historyFrames(Id(id))) return;
        warmup=0;
        if(size!=(scaledOutput(Id(id))?solo:stage)) throw std::runtime_error("Unexpected output size");
        if(mode!=Mode::Split) {
            save(size,pixels);
            auto& target=mode==Mode::Off?reference:enabled;
            target.assign(pixels.begin(),pixels.end());
            mode=mode==Mode::Off?Mode::On:Mode::Split;
            return;
        }
        if(reference.size()!=pixels.size() || enabled.size()!=pixels.size())
            throw std::runtime_error("Mismatched ON and OFF sizes");
        size_t changed=0,incorrect=0;
        uint64_t error=0;
        int maxDelta=0;
        for(size_t n=0;n<pixels.size();++n) {
            int delta=0;
            int x=int(n%size.w);
            Color expected=x<size.w/2?reference[n]:x==size.w/2?rgb(0xf1fffb):enabled[n];
            incorrect+=pixels[n]!=expected;
            for(unsigned shift:{0u,8u,16u}) {
                int d=std::abs(int((enabled[n]>>shift)&255)-int((reference[n]>>shift)&255));
                error+=d;
                delta=std::max(delta,d);
            }
            if(delta>=3) ++changed;
            maxDelta=std::max(delta,maxDelta);
        }
        const auto& entry=item(Id(id));
        auto average=double(error)/(3*pixels.size());
        if(csv) csv<<id<<','<<entry.name<<','<<size.w<<','<<size.h<<','<<changed<<','<<average
                   <<','<<maxDelta<<','<<incorrect<<'\n';
        bool pass=changed>=32 && maxDelta>=8 && !incorrect;
        std::cout<<(pass?"OK  ":"ERR ")<<std::setw(3)<<id<<" "<<entry.name<<"  "<<changed
                 <<" pixels, diff "<<average<<", split mismatches "<<incorrect<<"\n";
        if(!pass) failures++;
        mode=Mode::Panel;
    }
};
}
int main(int argc,char** argv) try {
    Scan scan;
    if(argc==3 && std::string_view(argv[1])=="--export") {
        scan.output=argv[2];
        std::filesystem::create_directories(scan.output);
        scan.csv.open(scan.output/"comparison.csv");
        if(!scan.csv) throw std::runtime_error("Cannot write gallery report");
        scan.csv<<"id,name,width,height,pixels_changed,mean_channel_difference,maximum_difference,split_mismatches\n";
    }
    px::Config config;
    config.hidden=true;
    config.resolution=stage;
    config.window=solo;
    config.limitFrames=scan.totalFrames();
    config.readback=[&](px::Size s,std::span<const px::Color> data){scan.readback(s,data);};
    px::run(scan,config);
    std::cout<<count-scan.failures<<"/"<<count<<" ON/OFF + split checks passed. "
             <<count-scan.panelFailures<<"/"<<count<<" dashboard checks passed. "<<scan.frame<<" frames.\n";
    return scan.id==count+1 && !scan.failures && !scan.panelFailures?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
