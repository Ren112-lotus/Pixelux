#include "renderer.hpp"
#include "ui_host.hpp"
#include <pixelux/tape.hpp>
#include <pixelux/headless.hpp>
#include <pixelux/capture.hpp>
#include "ticks.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace px {
namespace {
struct System {
    System() {
        glfwSetErrorCallback([](int, const char* msg){std::cerr<<"GLFW: "<<msg<<'\n';});
        if (!glfwInit()) throw std::runtime_error("GLFW failed to initialize");
    }
    ~System() { glfwTerminate(); }
};
Input& input(GLFWwindow* window) {
    return *static_cast<Input*>(glfwGetWindowUserPointer(window));
}
void bindInput(GLFWwindow* window, Input& state) {
    glfwSetWindowUserPointer(window,&state);
    glfwSetKeyCallback(window,[](GLFWwindow* w,int key,int,int action,int){
        auto& in=input(w);
        if (unsigned(key)>=in.held.size()) return;
        if (action==GLFW_PRESS) in.edge[key]=true;
        if (action==GLFW_REPEAT) in.repeat[key]=true;
        in.held[key]=action!=GLFW_RELEASE;
    });
    glfwSetMouseButtonCallback(window,[](GLFWwindow* w,int button,int action,int){
        auto& in=input(w);
        if(unsigned(button)>=in.buttons.size()) return;
        in.buttons[button]=action==GLFW_PRESS;
        in.clicks[button]|=in.buttons[button];
        if (button!=GLFW_MOUSE_BUTTON_LEFT) return;
        in.mouseDown=action==GLFW_PRESS;
        in.clicked|=in.mouseDown;
    });
    glfwSetCharCallback(window,[](GLFWwindow* w,unsigned int codepoint){
        input(w).typed.push_back(char32_t(codepoint));
    });
    glfwSetScrollCallback(window,[](GLFWwindow* w,double,double dy) {
        input(w).scroll+=float(dy);
    });
    glfwSetWindowFocusCallback(window,[](GLFWwindow* w,int focused){
        if (!focused) {
            auto services=input(w).textServices;
            input(w)={};
            input(w).textServices=std::move(services);
            input(w).cancelled=true;
        }
    });
}
void gamepads(Input& input,bool active) {
    for(int i=0;i<int(input.pads.size());++i) {
        auto& pad=input.pads[i];
        GLFWgamepadstate state{};
        if(!active || !glfwGetGamepadState(GLFW_JOYSTICK_1+i,&state)) { pad={}; continue; }
        pad.connected=true;
        for(size_t j=0;j<pad.held.size();++j) {
            bool down=state.buttons[j]==GLFW_PRESS;
            pad.edge[j]|=down && !pad.held[j];
            pad.held[j]=down;
        }
        for(size_t j=0;j<pad.axes.size();++j) {
            float axis=std::clamp(state.axes[j],-1.f,1.f);
            pad.axes[j]=j>=GLFW_GAMEPAD_AXIS_LEFT_TRIGGER?.5f+.5f*axis:axis;
        }
    }
}
void cursor(GLFWwindow* window, Context& c) {
    double x,y;
    Size windowSize, fb;
    glfwGetCursorPos(window,&x,&y);
    glfwGetWindowSize(window,&windowSize.w,&windowSize.h);
    glfwGetFramebufferSize(window,&fb.w,&fb.h);
    Rect r=viewport(fb,c.resolution,c.integerScale);
    if (r.w==0 || r.h==0 || !windowSize.w || !windowSize.h) { c.input.inside=false; return; }
    x=(x*fb.w/windowSize.w-r.x)/r.w;
    y=(y*fb.h/windowSize.h-r.y)/r.h;
    c.input.inside=x>=0 && x<1 && y>=0 && y<1;
    c.input.cursor={float(x),float(y)};
    c.input.mouse={int(std::floor(x*c.resolution.w)),int(std::floor(y*c.resolution.h))};
}
void toggleScreen(GLFWwindow* window, bool fullscreen, Rect& restore) {
    if (fullscreen) {
        glfwGetWindowPos(window,&restore.x,&restore.y);
        glfwGetWindowSize(window,&restore.w,&restore.h);
        auto* monitor=glfwGetPrimaryMonitor();
        const auto* m=glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(window,monitor,0,0,m->width,m->height,m->refreshRate);
    } else glfwSetWindowMonitor(window,nullptr,restore.x,restore.y,restore.w,restore.h,GLFW_DONT_CARE);
}
std::filesystem::path captureName() {
    using namespace std::chrono;
    return std::filesystem::path("captures")/("Pixelux-"+std::to_string(
        duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count())+".png");
}
} // namespace

std::function<Sprite(Game&,const Context&)> vulkanCapture() {
    struct Capture {
        System system;
        std::unique_ptr<GLFWwindow,decltype(&glfwDestroyWindow)> window{nullptr,glfwDestroyWindow};
        std::unique_ptr<Renderer> renderer;
        Capture() {
            glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
            glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
            window.reset(glfwCreateWindow(640,360,"Pixelux capture",nullptr,nullptr));
            if(!window) throw std::runtime_error("Cannot open capture window");
            renderer=std::make_unique<Renderer>(window.get());
        }
    };
    return [state=std::shared_ptr<Capture>{}](Game& game,const Context& context) mutable {
        if(!state) state=std::make_shared<Capture>();
        Frame frame;
        frame.begin(context.resolution,float(context.time));
        game.draw(frame,context);
        frame.flushLayers();
        frame.fx.resetHistory=true;
        Sprite result;
        auto read=[&](Size size,std::span<const Color> pixels) {
            result={size.w,size.h,{pixels.begin(),pixels.end()}};
        };
        for(int attempt=0;attempt<3;++attempt) {
            glfwPollEvents();
            if(state->renderer->present(frame,context.integerScale,context.pixelPerfect,{},read)) return result;
        }
        throw std::runtime_error("Could not acquire a Vulkan capture frame");
    };
}

int run(Game& game,const Config& config) {
    if(config.headless) return runHeadless(game,config);
    FixedClock clock(config.timing,config.startTime);
    Context context{};
    detail::beginRun(context,config);
    System system;
    glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    Size size=config.window;
    int left,top,width,height;
    glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(),&left,&top,&width,&height);
    size.w=std::min(size.w,std::max(320,width-48));
    size.h=std::min(size.h,std::max(180,height-80));
    std::unique_ptr<GLFWwindow,decltype(&glfwDestroyWindow)> holder(
        glfwCreateWindow(size.w,size.h,config.title.c_str(),nullptr,nullptr),glfwDestroyWindow);
    GLFWwindow* w=holder.get();
    if (!w) throw std::runtime_error("Cannot create a GLFW window");
    glfwSetWindowPos(w,left+(width-size.w)/2,top+(height-size.h)/2);
    bindInput(w,context.input);
    auto uiHost=connectUI(w,context);
    Renderer renderer(w);
    if(config.deviceReady) config.deviceReady(renderer.deviceInfo());
    // Games can reserve stdout for JSONL, including rendered replay reports.
    std::clog<<"Pixelux / Vulkan / "<<renderer.gpu()<<'\n';
    Frame frame;
    Rect restore{};
    Size lastSize{};
    bool lastScale=false,fullscreen=false;
    double last=glfwGetTime();
    bool first=true,finishing=false;
    int frames=0;
    while (!glfwWindowShouldClose(w) && !context.quit) {
        FrameStats stats{};
        glfwPollEvents();
        int fw,fh;
        glfwGetFramebufferSize(w,&fw,&fh);
        context.framebuffer={fw,fh};
        if (!fw || !fh || glfwGetWindowAttrib(w,GLFW_ICONIFIED)) {
            glfwWaitEventsTimeout(.1);
            last=glfwGetTime();
            continue;
        }
        double now=glfwGetTime();
        if(first) {clock.prime();first=false;}
        else if(config.limitFrames>0 || config.virtualTime) clock.advanceCapture();
        else clock.advance(std::max(0.,now-last));
        context.frameDelta=clock.frameDelta();
        context.droppedSeconds=clock.droppedSeconds();
        last=now;
        cursor(w,context);
        double updateStart=glfwGetTime();
        gamepads(context.input,glfwGetWindowAttrib(w,GLFW_FOCUSED)==GLFW_TRUE);
        if(!context.replaying) context.frameInput=context.input;
        if(!clock.ready()) detail::clearEdges(context.frameInput);
        while (clock.ready() && !context.quit && !finishing) {
            auto& in=context.input;
            if(context.replaying && (in.pressed(Key::Escape) || context.tick>=config.replay->size())) {
                context.replaying=false;
                in.edge[size_t(Key::Escape)]=false;
                if(config.quitAfterReplay) {finishing=true;break;}
            }
            if(config.shortcuts && !context.replaying) {
                if(in.pressed(Key::F11)) context.fullscreen=!context.fullscreen;
                if(in.pressed(Key::F12)) context.capture=captureName();
                if(!uiHost->editing && in.pressed(Key::I)) context.integerScale=!context.integerScale;
            }
            if(!detail::updateTick(game,context,config,stats.updateSteps==0)) {finishing=true;break;}
            clock.consume();
            ++stats.updateSteps;
            finishing=detail::finished(context,config);
        }
        if (context.quit) break;
        context.interpolation=clock.interpolation();
        stats.updateMs=(glfwGetTime()-updateStart)*1000;
        if (fullscreen!=context.fullscreen) {
            fullscreen=context.fullscreen;
            toggleScreen(w,fullscreen,restore);
        }
        if (lastSize!=context.resolution || lastScale!=context.integerScale) {
            lastSize=context.resolution; lastScale=context.integerScale;
            auto title=config.title+"  |  "+std::to_string(lastSize.w)+" x "+std::to_string(lastSize.h)
                        +(lastScale?"  [Integer]":"  [Fit]")+"  |  Vulkan";
            glfwSetWindowTitle(w,title.c_str());
        }
        const bool last=finishing || (config.limitFrames && frames+1>=config.limitFrames);
        if (last && !config.capture.empty()) context.capture=config.capture;
        if (!config.drawOnDemand || !context.capture.empty() || config.readback) {
            double drawStart=glfwGetTime();
            frame.begin(context.resolution,float(context.time));
            uiHost->editing=false;
            game.draw(frame,context);
            frame.flushLayers();
            stats.drawMs=(glfwGetTime()-drawStart)*1000;
            stats.frame=uint64_t(frames);
            stats.tick=clock.tick();
            stats.droppedSeconds=clock.droppedSeconds();
            if (!renderer.present(frame,context.integerScale,context.pixelPerfect,context.capture,
                                  config.readback,config.profile?&stats:nullptr)) continue;
            if(config.profile) config.profile(stats);
            context.capture.clear();
            if (frames==0 && !config.hidden) glfwShowWindow(w);
        }
        if (last) break;
        ++frames;
    }
    return 0;
}
} // namespace px
