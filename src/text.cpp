#include <pixelux/ui.hpp>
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
struct Letter {char32_t ch; int x,y;};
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
    Typeset layout(std::string_view text,TextStyle style) const {
        validate(style);
        auto code=decodeUtf8(text);
        if(code.size()>100000) throw std::length_error("Text exceeds layout limit");
        Typeset result;
        auto& letters=result.letters;
        auto& metrics=result.metrics;
        float scale=stbtt_ScaleForPixelHeight(&info,float(style.size));
        float pen=0;
        int y=0;
        char32_t prev=0;
        size_t first=0;
        auto finish=[&] {
            int width=int(std::round(pen));
            int space=std::max(0,style.wrap-width);
            int shift=style.align==Align::Center?space/2:style.align==Align::End?space:0;
            for(size_t j=first;j<letters.size();++j) letters[j].x+=shift;
            metrics.width=std::max(metrics.width,width);
            metrics.height=y+style.size;
            y+=style.size+style.leading;
            pen=0; first=letters.size(); prev=0;
        };
        for(auto ch:code) {
            if(ch=='\r') continue;
            if(ch=='\n') {finish();continue;}
            if(ch=='\t') ch=' ';
            int advance;
            stbtt_GetCodepointHMetrics(&info,int(ch),&advance,nullptr);
            float width=scale*advance;
            float kern=prev?style.spacing+scale*stbtt_GetCodepointKernAdvance(&info,int(prev),int(ch)):0.f;
            if(style.wrap && pen>0 && pen+kern+width>style.wrap+.001f) {
                finish();
                kern=0;
            }
            pen+=kern;
            letters.push_back({ch,int(std::round(pen)),y+int(std::round(ascent*scale))});
            pen+=width;
            prev=ch;
        }
        finish();
        metrics.characters=letters.size();
        return result;
    }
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
bool Font::supports(char32_t code) const {return stbtt_FindGlyphIndex(&p_->info,int(code))!=0;}
TextMetrics Font::measure(std::string_view text,TextStyle style) const {return p_->layout(text,style).metrics;}
void Font::clearCache() {p_->cache.clear();p_->bitmapBytes=0;}
TextMetrics Font::draw(Canvas& target,Point at,std::string_view text,TextStyle style,Rect clip) const {
    auto layout=p_->layout(text,style);
    if(clip.w==0 && clip.h==0) clip={0,0,target.width(),target.height()};
    auto paint=[&](const Letter& l,int dx,int dy,Color color) {
        auto& g=p_->glyph(style.size,l.ch);
        int x=at.x+l.x+g.x+dx,y=at.y+l.y+g.y+dy;
        int beginX=std::max(0,clip.x-x),endX=std::min(g.w,clip.x+clip.w-x);
        int beginY=std::max(0,clip.y-y),endY=std::min(g.h,clip.y+clip.h-y);
        for(int row=beginY;row<endY;++row) for(int col=beginX;col<endX;++col) {
            unsigned coverage=g.alpha[row*g.w+col];
            if(style.crisp) coverage=coverage>=128?255:0;
            if(coverage) target.pixel(x+col,y+row,alpha(color,(coverage*(color>>24)+127)/255));
        }
    };
    size_t n=std::min(layout.letters.size(),style.reveal);
    int r=style.outline;
    if(r) for(size_t i=0;i<n;++i) for(int y=-r;y<=r;++y) for(int x=-r;x<=r;++x)
        if((x || y) && x*x+y*y<=r*r+r) paint(layout.letters[i],x,y,style.edge);
    for(size_t i=0;i<n;++i) paint(layout.letters[i],0,0,style.color);
    return layout.metrics;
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
