#include "type.hpp"
#include "art.hpp"
#include <cctype>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace gallery::ui {
using namespace px;
namespace {
#ifdef _WIN32
struct Device {
    HDC dc=CreateCompatibleDC(nullptr);
    HFONT font=nullptr;
    HGDIOBJ original=nullptr;
    ~Device() {
        if(original) SelectObject(dc,original);
        if(font) DeleteObject(font);
        if(dc) DeleteDC(dc);
    }
    bool select(int size,Face face,bool japanese) {
        if(!dc) return false;
        auto typeface=japanese?L"Yu Gothic UI":(
            face==Face::Mono || face==Face::Code?L"Consolas":L"Segoe UI");
        auto weight=face==Face::Bold || face==Face::Code?FW_BOLD:FW_NORMAL;
        font=CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,typeface);
        if(!font) return false;
        original=SelectObject(dc,font);
        return original!=nullptr;
    }
};
bool supportsJapanese() {
    Device d;
    WORD glyph=0xffff;
    return d.select(18,Face::Body,true) &&
        GetGlyphIndicesW(d.dc,L"光",1,&glyph,GGI_MARK_NONEXISTING_GLYPHS)!=GDI_ERROR && glyph!=0xffff;
}
Sprite rasterize(std::string_view label,int size,Face face,Color tint) {
    bool japanese=std::any_of(label.begin(),label.end(),[](unsigned char c){return c>=128;});
    int len=MultiByteToWideChar(CP_UTF8,0,label.data(),int(label.size()),nullptr,0);
    std::wstring str(len,L' ');
    MultiByteToWideChar(CP_UTF8,0,label.data(),int(label.size()),str.data(),len);
    Device d;
    if(!d.select(size,face,japanese)) throw std::runtime_error("Could not initialize gallery font");
    SIZE extent{};
    if(!GetTextExtentPoint32W(d.dc,str.data(),len,&extent) || !extent.cx || !extent.cy) return {};
    int w=extent.cx+2,h=extent.cy+2;
    Sprite image{w,h,std::vector<Color>(w*h)};
    BITMAPINFO bi{};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=w;
    bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;
    void* bits=nullptr;
    HBITMAP bmp=CreateDIBSection(d.dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bmp) throw std::runtime_error("Could not rasterize gallery text");
    auto prev=SelectObject(d.dc,bmp);
    auto* pixels=static_cast<uint32_t*>(bits);
    std::fill_n(pixels,w*h,0u);
    SetTextColor(d.dc,RGB(255,255,255));
    SetBkMode(d.dc,TRANSPARENT);
    TextOutW(d.dc,1,1,str.data(),len);
    GdiFlush();
    for(int i=0;i<w*h;i++) image.pixels[i]=alpha(tint,(pixels[i]>>8)&255u);
    SelectObject(d.dc,prev);
    DeleteObject(bmp);
    return image;
}
#else
bool supportsJapanese() {return false;}
Sprite rasterize(std::string_view label,int size,Face,Color tint) {
    // Portable fallback reuses the five-row font of Lumen Lake.
    std::string caps(label);
    for(char& c:caps) c=char(std::toupper(static_cast<unsigned char>(c)));
    int scale=std::max(1,(size+2)/7);
    Frame frame;
    frame.begin({std::max(1,int(label.size())*5*scale),5*scale},0);
    frame.canvas.clear();
    lake::Art art(frame,0,0,0,0);
    art.scale=float(scale);art.offset=0;
    lake::signText(art,0,0,caps,tint);
    return frame.canvas.snapshot();
}
#endif
} // namespace

std::string_view localized(std::string_view japanese,std::string_view english) {
    static const bool jp=supportsJapanese();
    return jp?japanese:english;
}
int text(Canvas& c,int x,int centerY,std::string_view label,int size,Color tint,
         Face face,Align align,int maxWidth) {
    if(label.empty() || maxWidth<1) return 0;
    auto image=rasterize(label,size,face,tint);
    if(!image.w || !image.h) return 0;
    if(image.w>maxWidth && size>13)
        image=rasterize(label,std::max(13,size*maxWidth/image.w),face,tint);
    int w=std::min(maxWidth,image.w);
    if(align==Align::Center) x-=w/2;
    if(align==Align::Right) x-=w;
    c.blit(image,{0,0,image.w,image.h},{x,centerY-image.h/2,w,image.h});
    return w;
}
} // namespace gallery::ui
