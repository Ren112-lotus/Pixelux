#include "ui_internal.hpp"
#include <stb_truetype.h>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

namespace px {
std::u32string decodeUtf8(std::string_view s) {
    std::u32string result;
    for(size_t i=0;i<s.size();) {
        uint8_t a=uint8_t(s[i++]);
        if(a<128) {result.push_back(a);continue;}
        int n=a>=194 && a<=223?1:a>=224 && a<=239?2:a>=240 && a<=244?3:0;
        if(!n || i+n>s.size()) {result.push_back(0xfffd);continue;}
        char32_t value=a&(0x7fu>>(n+1));
        int j=0;
        for(;j<n && (uint8_t(s[i])&192)==128;++j) value=(value<<6)|(s[i++]&63);
        if(j!=n || (n==2 && value<2048) || (n==3 && value<65536) ||
           value>0x10ffff || (value>=0xd800 && value<=0xdfff)) value=0xfffd;
        result.push_back(value);
    }
    return result;
}
std::string encodeUtf8(std::u32string_view s) {
    std::string result;
    for(auto v:s) {
        if(v>0x10ffff || (v>=0xd800 && v<=0xdfff)) v=0xfffd;
        if(v<=127) {result.push_back(char(v));continue;}
        int n=v<=2047?1:v<65536?2:3;
        result.push_back(char((n==1?192:n==2?224:240)|(v>>(6*n))));
        while(n--) result.push_back(char(128|((v>>(6*n))&63)));
    }
    return result;
}
namespace {
struct Glyph {
    int x=0,y=0,w=0,h=0;
    std::vector<unsigned char> alpha;
};
struct Letter {
    char32_t ch;
    int x,y;
    const RichText::Span* run=nullptr;
    const Sprite* icon=nullptr;
    Size size{};
    Color color=0;
    size_t face=0;
};
struct Typeset {
    TextMetrics metrics;
    std::vector<Letter> letters;
};
void validate(TextStyle style) {
    if(style.size<1 || style.size>512 || style.outline<0 || style.outline>8 ||
       style.wrap<0 || style.wrap>10000000 || style.leading < -style.size+1 ||
       style.leading>4096 || style.spacing<-512 || style.spacing>512) throw std::invalid_argument("Invalid text style");
}
}
struct Font::Impl {
    std::vector<unsigned char> bytes;
    stbtt_fontinfo info{};
    std::unordered_map<uint64_t,Glyph> cache;
    size_t bitmapBytes=0;
    int ascent=0;
    Glyph& glyph(int size,char32_t code) {
        uint64_t key=(uint64_t(size)<<32)|code;
        if(auto it=cache.find(key);it!=cache.end()) return it->second;
        if(bitmapBytes>=16*1024*1024 || cache.size()>16384) {cache.clear();bitmapBytes=0;}
        float scale=stbtt_ScaleForPixelHeight(&info,float(size));
        auto& g=cache[key];
        int x1,y1;
        stbtt_GetCodepointBitmapBox(&info,int(code),scale,scale,&g.x,&g.y,&x1,&y1);
        g.w=x1-g.x;g.h=y1-g.y;
        if(g.w>0 && g.h>0) {
            g.alpha.resize(size_t(g.w)*g.h);
            stbtt_MakeCodepointBitmap(&info,g.alpha.data(),g.w,g.h,g.w,scale,scale,int(code));
            bitmapBytes+=g.alpha.size();
        }
        return g;
    }
    using Faces=std::span<const std::shared_ptr<Impl>>;
    Typeset layout(Faces faces,std::string_view text,TextStyle style,const RichText* rich=nullptr) const {
        validate(style);
        Typeset result;
        auto& letters=result.letters;
        auto& metrics=result.metrics;
        float scale=stbtt_ScaleForPixelHeight(&info,float(style.size));
        float pen=0;
        int y=0,lineHeight=style.size;
        char32_t prev=0;
        size_t first=0,units=0;
        auto finish=[&] {
            int width=int(std::round(pen));
            int space=std::max(0,style.wrap-width);
            int shift=style.align==Align::Center?space/2:style.align==Align::End?space:0;
            for(size_t j=first;j<letters.size();++j) {
                auto& l=letters[j];
                l.x+=shift;
                l.y+=y+(lineHeight-(l.icon?l.size.h:style.size))/2;
            }
            metrics.width=std::max(metrics.width,width);
            metrics.height=y+lineHeight;
            y+=lineHeight+style.leading;
            pen=0;first=letters.size();prev=0;lineHeight=style.size;
        };
        auto append=[&](char32_t ch,const RichText::Span* run) {
            if(++units>100000) throw std::length_error("Text exceeds layout limit");
            if(ch=='\r') return;
            if(ch=='\n') {finish();return;}
            if(ch=='\t') ch=' ';
            auto icon=run?run->icon.get():nullptr;
            size_t face=0;
            if(!icon && !faces.empty() && !stbtt_FindGlyphIndex(&info,int(ch))) {
                for(size_t i=0;i<faces.size();++i)
                    if(stbtt_FindGlyphIndex(&faces[i]->info,int(ch))) {face=i+1;break;}
            }
            auto* font=face?faces[face-1].get():this;
            float height=face?stbtt_ScaleForPixelHeight(&font->info,float(style.size)):scale;
            Size size{};
            float width=0;
            if(icon) {
                size=run->size;
                if(!size.h) size.h=style.size;
                if(!size.w) size.w=std::max(1,int(std::round(float(icon->w)*size.h/icon->h)));
                if(size.w>4096 || size.h>4096) throw std::invalid_argument("Inline icon too large");
                width=float(size.w);
            } else {
                int advance;
                stbtt_GetCodepointHMetrics(&font->info,int(ch),&advance,nullptr);
                width=height*advance;
            }
            float kern=letters.size()>first?float(style.spacing):0.f;
            if(prev && !icon && letters.back().face==face)
                kern+=height*stbtt_GetCodepointKernAdvance(&font->info,int(prev),int(ch));
            if(style.wrap && pen>0 && pen+kern+width>style.wrap+.001f) {
                finish();kern=0;
            }
            pen+=kern;
            lineHeight=std::max(lineHeight,size.h);
            letters.push_back({ch,int(std::round(pen)),icon?0:int(std::round(font->ascent*height)),run,icon,size,0,face});
            pen+=width;
            prev=icon?0:ch;
        };
        if(!rich) {
            for(auto ch:decodeUtf8(text)) append(ch,nullptr);
        } else for(auto& run:rich->spans()) {
            if(run.icon) {
                ui_detail::validateSprite(*run.icon);
                append(0,&run);
            } else for(auto ch:decodeUtf8(run.text)) append(ch,&run);
        }
        finish();
        metrics.characters=letters.size();
        return result;
    }
    TextMetrics render(Faces,Canvas&,Point,Typeset,TextStyle,Rect,const RichText*,float);
};
Font::Font(const std::filesystem::path& file,int face):p_(std::make_shared<Impl>()) {
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if(!in) throw std::runtime_error("Cannot open font");
    auto size=in.tellg();
    if(size<12 || size>128*1024*1024) throw std::runtime_error("Invalid font size");
    p_->bytes.resize(size_t(size));
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(p_->bytes.data()),size)) throw std::runtime_error("Cannot read font");
    auto* bytes=p_->bytes.data();
    if(face<0 || face>=stbtt_GetNumberOfFonts(bytes)) throw std::out_of_range("Missing font face");
    int offset=stbtt_GetFontOffsetForIndex(bytes,face);
    if(offset<0 || offset>=size || !stbtt_InitFont(&p_->info,bytes,offset)) throw std::runtime_error("Invalid font");
    stbtt_GetFontVMetrics(&p_->info,&p_->ascent,nullptr,nullptr);
}
Font Font::system() {
    std::vector<std::filesystem::path> paths;
#ifdef _WIN32
    auto base=std::getenv("WINDIR");
    auto dir=std::filesystem::path(base?base:"C:/Windows")/"Fonts";
    for(auto name:{"meiryo.ttc","YuGothM.ttc","msgothic.ttc","NotoSansJP-VF.ttf","segoeui.ttf"}) paths.push_back(dir/name);
#else
    paths={"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc","/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc",
           "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/System/Library/Fonts/Helvetica.ttc"};
#endif
    for(auto& path:paths) if(std::filesystem::exists(path)) return Font(path);
    throw std::runtime_error("Provide a TTF, OTF or TTC font");
}
void Font::fallback(const Font& face) {
    if(p_!=face.p_ && std::find(fallback_.begin(),fallback_.end(),face.p_)==fallback_.end())
        fallback_.push_back(face.p_);
}
bool Font::supports(char32_t code) const {
    if(stbtt_FindGlyphIndex(&p_->info,int(code))) return true;
    for(auto& f:fallback_) if(stbtt_FindGlyphIndex(&f->info,int(code))) return true;
    return false;
}
TextMetrics Font::measure(std::string_view text,TextStyle style) const {return p_->layout(fallback_,text,style).metrics;}
void Font::clearCache() {
    p_->cache.clear();p_->bitmapBytes=0;
    for(auto& f:fallback_) {f->cache.clear();f->bitmapBytes=0;}
}
TextMetrics Font::draw(Canvas& c,Point p,std::string_view text,TextStyle style,Rect clip) const {
    return p_->render(fallback_,c,p,p_->layout(fallback_,text,style),style,clip,nullptr,0);
}
TextMetrics Font::measureRich(const RichText& text,TextStyle style) const {
    return p_->layout(fallback_,{},style,&text).metrics;
}
TextMetrics Font::drawRich(Canvas& c,Point p,const RichText& text,TextStyle style,float seconds,Rect clip) const {
    if(!std::isfinite(seconds)) throw std::invalid_argument("Invalid rich text time");
    return p_->render(fallback_,c,p,p_->layout(fallback_,{},style,&text),style,clip,&text,seconds);
}
std::vector<int> Font::carets(std::string_view text,int size) const {
    auto line=p_->layout(fallback_,text,{.size=size});
    std::vector<int> result;
    result.reserve(line.letters.size()+1);
    for(auto& l:line.letters) result.push_back(l.x);
    result.push_back(line.metrics.width);
    return result;
}
TextMetrics Font::Impl::render(Faces faces,Canvas& target,Point at,Typeset typeset,TextStyle style,Rect clip,
                               const RichText* rich,float seconds) {
    clip=ui_detail::canvasClip(target,clip);
    auto paint=[&](const Letter& l,int dx,int dy,Color color) {
        auto& g=(l.face?faces[l.face-1].get():this)->glyph(style.size,l.ch);
        int x=at.x+l.x+g.x+dx,y=at.y+l.y+g.y+dy;
        int beginX=std::max(0,clip.x-x),endX=std::min(g.w,clip.x+clip.w-x);
        int beginY=std::max(0,clip.y-y),endY=std::min(g.h,clip.y+clip.h-y);
        for(int row=beginY;row<endY;++row) for(int col=beginX;col<endX;++col) {
            unsigned coverage=g.alpha[row*g.w+col];
            if(style.crisp) coverage=coverage>=128?255:0;
            if(coverage) target.pixel(x+col,y+row,alpha(color,(coverage*(color>>24)+127)/255));
        }
    };
    size_t n=std::min(typeset.letters.size(),style.reveal);
    for(size_t i=0;i<n;++i) {
        auto& l=typeset.letters[i];
        l.color=style.color;
        if(!l.run) continue;
        const Ink& ink=l.run->ink;
        GlyphPose pose{{},ink.color.value_or(l.icon?rgb(0xffffff):style.color)};
        float t=float(std::fmod(double(seconds)*ink.speed,6.283185307179586))-.68f*float(i);
        switch(ink.effect) {
        case TextEffect::Wave: pose.offset.y=int(std::round(std::sin(t)*ink.amplitude)); break;
        case TextEffect::Shake:
            pose.offset=snap(Vec2{std::cos(11*t),std::sin(17*t)}*ink.amplitude);break;
        case TextEffect::Pulse: pose.color=ui_detail::fade(pose.color,.65f+.35f*std::sin(t));break;
        case TextEffect::None: break;
        }
        if(rich->animate) rich->animate(i,seconds,pose);
        l.x+=std::clamp(pose.offset.x,-1000000,1000000);
        l.y+=std::clamp(pose.offset.y,-1000000,1000000);
        l.color=ui_detail::fade(pose.color,float(style.color>>24)/255.f);
        if(!ink.color && !l.icon) l.color=pose.color;
    }
    int r=style.outline;
    if(r) for(size_t i=0;i<n;++i) {
        auto& l=typeset.letters[i];
        if(l.icon) continue;
        for(int y=-r;y<=r;++y) for(int x=-r;x<=r;++x)
            if((x || y) && x*x+y*y<=r*r+r) paint(l,x,y,style.edge);
    }
    for(size_t i=0;i<n;++i) {
        auto& l=typeset.letters[i];
        if(l.icon) ui_detail::blit(target,*l.icon,{0,0,l.icon->w,l.icon->h},
                                  {at.x+l.x,at.y+l.y,l.size.w,l.size.h},clip,l.color);
        else paint(l,0,0,l.color);
    }
    return typeset.metrics;
}
TextMetrics Font::ruby(Canvas& target,Point at,std::string_view base,std::string_view reading,
                       TextStyle style,Rect clip) const {
    style.wrap=0;
    auto b=measure(base,style);
    auto small=style;
    small.size=std::max(1,style.size/2);
    small.outline=style.outline/2;
    auto t=measure(reading,small);
    int width=std::max(t.width,b.width);
    if(b.characters && small.reveal<b.characters) small.reveal=small.reveal*t.characters/b.characters;
    draw(target,{at.x+(width-t.width)/2,at.y},reading,small,clip);
    draw(target,{at.x+(width-b.width)/2,at.y+t.height},base,style,clip);
    return {width,t.height+b.height,b.characters};
}
} // namespace px
