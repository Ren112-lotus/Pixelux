#include "ui_host.hpp"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <commctrl.h>
#include <imm.h>
#endif

namespace px {
#ifdef _WIN32
namespace {
constexpr UINT_PTR subclassId=0x50585549;
struct Composition {
    HWND hwnd;
    HIMC handle;
    explicit Composition(HWND window):hwnd(window),handle(ImmGetContext(hwnd)) {}
    ~Composition() {if(handle) ImmReleaseContext(hwnd,handle);}
};
std::u32string readPreedit(HWND hwnd) {
    Composition ime(hwnd);
    if(!ime.handle) return {};
    LONG len=ImmGetCompositionStringW(ime.handle,GCS_COMPSTR,nullptr,0);
    if(len<=0 || len>65536 || len%2) return {};
    std::wstring data(size_t(len)/sizeof(wchar_t),0);
    if(ImmGetCompositionStringW(ime.handle,GCS_COMPSTR,data.data(),DWORD(len))!=len) return {};
    std::u32string result;
    for(size_t i=0;i<data.size();++i) {
        char32_t c=data[i];
        if(c>=0xd800 && c<=0xdbff && i+1<data.size() && data[i+1]>=0xdc00 && data[i+1]<=0xdfff)
            c=0x10000+((c-0xd800)<<10)+data[++i]-0xdc00;
        result.push_back(c>=0xd800 && c<=0xdfff?0xfffd:c);
    }
    return result;
}
LRESULT CALLBACK compositionProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR ptr) {
    auto& host=*reinterpret_cast<UIHost*>(ptr);
    auto& preview=host.context.input.preedit;
    if(message==WM_IME_ENDCOMPOSITION || message==WM_KILLFOCUS) preview.clear();
    if(host.editing) {
        if(message==WM_IME_SETCONTEXT) lp&=~LPARAM(ISC_SHOWUICOMPOSITIONWINDOW);
        if(message==WM_IME_COMPOSITION) {
            // Let DefWindowProc deliver committed text via GLFW's WM_CHAR.
            // Never insert GCS_RESULTSTR into Input::typed a second time.
            if(lp&GCS_RESULTSTR) preview.clear();
            if(lp&GCS_COMPSTR) {
                try {preview=readPreedit(window);} catch(...) {preview.clear();}
                if(!(lp&GCS_RESULTSTR)) return 0;
            }
        }
    }
    return DefSubclassProc(window,message,wp,lp);
}
void placeCandidate(UIHost& host,Vec2 normalized) {
    auto window=glfwGetWin32Window(host.window);
    if(!window) return;
    Composition ime(window);
    if(!ime.handle) return;
    auto& c=host.context;
    Rect area=viewport(c.framebuffer,c.resolution,c.integerScale);
    CANDIDATEFORM position{};
    position.dwStyle=CFS_CANDIDATEPOS;
    position.ptCurrentPos={LONG(area.x+normalized.x*area.w),LONG(area.y+normalized.y*area.h)};
    ImmSetCandidateWindow(ime.handle,&position);
}
}
#endif
UIHost::~UIHost() {
#ifdef _WIN32
    if(auto win=glfwGetWin32Window(window)) RemoveWindowSubclass(win,compositionProc,subclassId);
#endif
}
std::shared_ptr<UIHost> connectUI(GLFWwindow* window,Context& context) {
    auto host=std::shared_ptr<UIHost>(new UIHost{window,context});
    std::weak_ptr<UIHost> weak=host;
    auto services=std::make_shared<TextServices>();
    services->readClipboard=[weak]() -> std::string {
        if(auto app=weak.lock()) if(auto* str=glfwGetClipboardString(app->window)) return str;
        return {};
    };
    services->writeClipboard=[weak](std::string_view s) {
        if(auto app=weak.lock()) glfwSetClipboardString(app->window,std::string(s).c_str());
    };
    services->placeIme=[weak](Vec2 normalized) {
        if(auto app=weak.lock()) {
            app->editing=true;
#ifdef _WIN32
            placeCandidate(*app,normalized);
#else
            (void)normalized;
#endif
        }
    };
    context.input.textServices=std::move(services);
#ifdef _WIN32
    if(auto win=glfwGetWin32Window(window))
        SetWindowSubclass(win,compositionProc,subclassId,reinterpret_cast<DWORD_PTR>(host.get()));
#endif
    return host;
}
} // namespace px
