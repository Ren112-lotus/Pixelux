#include <pixelux/inspect.hpp>
#include <algorithm>
#include <climits>
#include <cmath>
#include <stdexcept>

namespace px {
namespace {
constexpr Color ink=0xff181010u,magenta=0xffff00ffu;
// Three bits per row, top row first, left pixel in the high bit.
constexpr uint16_t glyph(const char* rows) {
    uint16_t bits=0;
    for(int i=0;i<15;++i) bits=uint16_t(bits<<1 | (rows[i]=='1'));
    return bits;
}
constexpr uint16_t letters[26]={
    glyph("010101111101101"),glyph("110101110101110"),glyph("011100100100011"),glyph("110101101101110"),
    glyph("111100110100111"),glyph("111100110100100"),glyph("011100101101011"),glyph("101101111101101"),
    glyph("111010010010111"),glyph("001001001101010"),glyph("101101110101101"),glyph("100100100100111"),
    glyph("101111111101101"),glyph("110101101101101"),glyph("010101101101010"),glyph("110101110100100"),
    glyph("010101101110011"),glyph("110101110101101"),glyph("011100010001110"),glyph("111010010010010"),
    glyph("101101101101111"),glyph("101101101101010"),glyph("101101111111101"),glyph("101101010101101"),
    glyph("101101010010010"),glyph("111001010100111")};
constexpr uint16_t digits[10]={
    glyph("111101101101111"),glyph("010110010010111"),glyph("110001010100111"),glyph("110001010001110"),
    glyph("101101111001001"),glyph("111100110001110"),glyph("011100111101111"),glyph("111001010010010"),
    glyph("111101111101111"),glyph("111101111001110")};
constexpr uint16_t shape(char c) {
    if(c>='a' && c<='z') return letters[c-'a'];
    if(c>='A' && c<='Z') return letters[c-'A'];
    if(c>='0' && c<='9') return digits[c-'0'];
    switch(c) {
    case ' ': return 0;
    case '-': return glyph("000000111000000");
    case '.': return glyph("000000000000010");
    case '_': return glyph("000000000000111");
    case ':': return glyph("000010000010000");
    case '/': return glyph("001001010100100");
    case '+': return glyph("000010111010000");
    default: return glyph("111101101101111");
    }
}
// Sprites and canvases are both rows of opaque colours here.
struct Plot {
    Color* pixels;
    int w,h;
    void set(int x,int y,Color c) const {
        if(x>=0 && y>=0 && x<w && y<h) pixels[size_t(y)*w+x]=c|0xff000000u;
    }
    void fill(int x,int y,int width,int height,Color c) const {
        for(int j=0;j<height;++j) for(int i=0;i<width;++i) set(x+i,y+j,c);
    }
    void line(int x,int y,int x2,int y2,Color c) const {
        const int dx=std::abs(x2-x),dy=-std::abs(y2-y),sx=x<x2?1:-1,sy=y<y2?1:-1;
        // A stray coordinate must not turn into millions of rejected pixels.
        if(dx-dy>4*(w+h)) return;
        for(int error=dx+dy;;) {
            set(x,y,c);
            if(x==x2 && y==y2) break;
            const int twice=2*error;
            if(twice>=dy) {error+=dy;x+=sx;}
            if(twice<=dx) {error+=dx;y+=sy;}
        }
    }
    int text(Point at,std::string_view text,Color color,int scale,bool backing) const {
        const int width=int(text.size())*4*scale-scale;
        if(text.empty()) return 0;
        // Keep the whole caption on the picture.
        at.x=std::clamp(at.x,1,std::max(1,w-width-1));
        at.y=std::clamp(at.y,1,std::max(1,h-5*scale-1));
        if(backing) fill(at.x-1,at.y-1,width+2,5*scale+2,ink);
        for(size_t n=0;n<text.size();++n) {
            const auto bits=shape(text[n]);
            for(int i=0;i<15;++i) if(bits>>(14-i)&1)
                fill(at.x+(int(n)*4+i%3)*scale,at.y+(i/3)*scale,scale,scale,color);
        }
        return width;
    }
};
bool wanted(const std::vector<std::string>& only,const std::string& layer) {
    return only.empty() || std::find(only.begin(),only.end(),layer)!=only.end();
}
int place(float v,int scale) {return int(std::lround(v*scale));}
void draw(const DebugDraw& shapes,const Plot& out,int scale,const std::vector<std::string>& only,bool legend) {
    const int font=(scale+1)/2;
    std::vector<std::pair<std::string,Color>> key;
    struct Caption {Point at;const DebugDraw::Shape* shape;};
    std::vector<Caption> captions;
    // Lines stay thinner than one enlarged pixel: 1, 1, 2, 2, 3 ... wide.
    // On an enlarged picture a dark twin below and to the right keeps a pale
    // line visible against a pale sky. At 1:1 it would hide too much.
    const int thick=(scale+1)/2;
    const auto stroke=[&](int x,int y,int x2,int y2,Color color) {
        for(int i=0;i<thick;++i) for(int j=0;j<thick;++j) out.line(x+i,y+j,x2+i,y2+j,color);
    };
    for(int pass=scale>1?0:1;pass<2;++pass) for(const auto& s:shapes.shapes()) {
        if(!wanted(only,s.layer)) continue;
        const Color color=pass?s.color:ink;
        const int shift=pass?0:thick;
        const int x=place(s.a.x,scale)+shift,y=place(s.a.y,scale)+shift;
        const int x2=place(s.b.x,scale)+shift,y2=place(s.b.y,scale)+shift;
        Point label{x,y-5*font-3};
        switch(s.kind) {
        case DebugDraw::Kind::Box: {
            const int left=std::min(x,x2),top=std::min(y,y2);
            const int right=std::max(std::max(x,x2)-thick,left),bottom=std::max(std::max(y,y2)-thick,top);
            stroke(left,top,right,top,color);
            stroke(left,bottom,right,bottom,color);
            stroke(left,top,left,bottom,color);
            stroke(right,top,right,bottom,color);
            // Above the box, or below it where the picture has no room above.
            label={left,top-5*font-3>0?top-5*font-3:bottom+3};
            break;
        }
        case DebugDraw::Kind::Arrow: {
            const Vec2 along=normalized(Vec2{float(x2-x),float(y2-y)});
            const float head=3.f+scale;
            for(const float turn:{.45f,-.45f}) {
                const float c=std::cos(turn),sn=std::sin(turn);
                const Vec2 back{-(along.x*c-along.y*sn)*head,-(along.x*sn+along.y*c)*head};
                stroke(x2,y2,x2+int(std::lround(back.x)),y2+int(std::lround(back.y)),color);
            }
            [[fallthrough]];
        }
        case DebugDraw::Kind::Line:
            stroke(x,y,x2,y2,color);
            break;
        case DebugDraw::Kind::Point: {
            const int arm=1+scale;
            stroke(x-arm,y,x+arm,y,color);
            stroke(x,y-arm,x,y+arm,color);
            label={x+arm+2,y-5*font-2};
            break;
        }
        }
        if(!pass) continue;
        if(std::none_of(key.begin(),key.end(),[&](const auto& k){return k.first==s.layer;}))
            key.emplace_back(s.layer,s.color);
        if(!s.label.empty()) captions.push_back({label,&s});
    }
    // Captions go on last, each moved off the ones already placed.
    std::vector<Rect> taken;
    const int row=5*font+3;
    if(legend) taken.push_back({0,0,5*font+8+4*font*12,int(key.size())*row+2});
    for(const auto& [at,shape]:captions) {
        const int width=int(shape->label.size())*4*font-font+2;
        Point spot=at;
        for(int attempt=0;attempt<8;++attempt) {
            spot.y=at.y+((attempt+1)/2)*(attempt%2?row:-row);
            const bool clear=std::none_of(taken.begin(),taken.end(),[&](const Rect& r) {
                return spot.x<r.x+r.w && r.x<spot.x+width && spot.y<r.y+r.h && r.y<spot.y+row;});
            if(clear) break;
        }
        taken.push_back({spot.x,spot.y,width,row});
        out.text(spot,shape->label,shape->color,font,true);
    }
    if(!legend) return;
    int y=2;
    for(const auto& [name,color]:key) {
        out.fill(1,y-1,5*font+2,5*font+2,ink);
        out.fill(2,y,5*font,5*font,color);
        out.text({5*font+5,y},name,0xffffffffu,font,true);
        y+=row;
    }
}
} // namespace

void DebugDraw::add(Kind kind,std::string_view layer,Vec2 a,Vec2 b,Color color,std::string_view label) {
    if(layer.empty()) throw std::invalid_argument("Debug shape without a layer");
    if(!(std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(b.x) && std::isfinite(b.y)))
        throw std::domain_error("Non-finite debug shape in "+std::string(layer));
    shapes_.push_back({kind,std::string(layer),std::string(label),a,b,color});
}
void DebugDraw::box(std::string_view layer,Vec2 min,Vec2 max,Color color,std::string_view label) {
    add(Kind::Box,layer,{std::min(min.x,max.x),std::min(min.y,max.y)},{std::max(min.x,max.x),std::max(min.y,max.y)},color,label);
}
void DebugDraw::line(std::string_view layer,Vec2 from,Vec2 to,Color color,std::string_view label) {
    add(Kind::Line,layer,from,to,color,label);
}
void DebugDraw::arrow(std::string_view layer,Vec2 from,Vec2 to,Color color,std::string_view label) {
    add(Kind::Arrow,layer,from,to,color,label);
}
void DebugDraw::point(std::string_view layer,Vec2 at,Color color,std::string_view label) {
    add(Kind::Point,layer,at,at,color,label);
}
std::vector<std::string> DebugDraw::layers() const {
    std::vector<std::string> names;
    for(const auto& s:shapes_) if(std::find(names.begin(),names.end(),s.layer)==names.end()) names.push_back(s.layer);
    return names;
}
Json DebugDraw::json(const std::vector<std::string>& only) const {
    static constexpr const char* kinds[]={"box","line","arrow","point"};
    Json list=Json::array();
    for(const auto& s:shapes_) {
        if(!wanted(only,s.layer)) continue;
        char color[8];
        std::snprintf(color,sizeof color,"#%02x%02x%02x",unsigned(s.color&255),unsigned(s.color>>8&255),unsigned(s.color>>16&255));
        Json row={{"layer",s.layer},{"kind",kinds[int(s.kind)]},{"a",s.a},{"color",color}};
        if(s.kind!=Kind::Point) row["b"]=s.b;
        if(!s.label.empty()) row["label"]=s.label;
        list.push_back(std::move(row));
    }
    return list;
}
Sprite DebugDraw::render(const Sprite& base,int scale,const std::vector<std::string>& only,bool legend) const {
    if(scale<1 || scale>16 || base.w<1 || base.h<1 || size_t(base.w)*base.h!=base.pixels.size())
        throw std::invalid_argument("Invalid debug render");
    if(size_t(base.w)*scale*size_t(base.h)*scale>size_t(1)<<27) throw std::length_error("Debug render is too large");
    Sprite out{base.w*scale,base.h*scale,{}};
    out.pixels.resize(size_t(out.w)*out.h);
    for(int y=0;y<out.h;++y) for(int x=0;x<out.w;++x)
        out.pixels[size_t(y)*out.w+x]=base.pixels[size_t(y/scale)*base.w+x/scale];
    draw(*this,{out.pixels.data(),out.w,out.h},scale,only,legend);
    return out;
}
void DebugDraw::paint(Canvas& target,const std::vector<std::string>& only,bool legend) const {
    draw(*this,{target.data().data(),target.width(),target.height()},1,only,legend);
}
int tinyText(Sprite& target,Point at,std::string_view text,Color color,int scale,bool backing) {
    if(scale<1 || size_t(target.w)*target.h!=target.pixels.size()) throw std::invalid_argument("Invalid caption");
    return Plot{target.pixels.data(),target.w,target.h}.text(at,text,color,scale,backing);
}

ImageDiff compareImages(const Sprite& a,const Sprite& b,int tolerance) {
    if(tolerance<0 || tolerance>255) throw std::invalid_argument("Tolerance must be 0 to 255");
    if(size_t(a.w)*a.h!=a.pixels.size() || size_t(b.w)*b.h!=b.pixels.size()) throw std::invalid_argument("Invalid image");
    ImageDiff result{{a.w,a.h},{b.w,b.h}};
    const int w=std::max(a.w,b.w),h=std::max(a.h,b.h);
    // The area that either picture covers. With one wider and the other
    // taller, a corner of the bounding box belongs to neither and is left out.
    result.total=a.pixels.size()+b.pixels.size()-size_t(std::min(a.w,b.w))*std::min(a.h,b.h);
    int left=w,top=h,right=-1,bottom=-1;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        const bool inA=x<a.w && y<a.h,inB=x<b.w && y<b.h;
        if(!inA && !inB) continue;
        int delta=255;
        if(inA && inB) {
            const Color p=a.pixels[size_t(y)*a.w+x],q=b.pixels[size_t(y)*b.w+x];
            delta=0;
            for(int shift=0;shift<32;shift+=8)
                delta=std::max(delta,std::abs(int(p>>shift&255)-int(q>>shift&255)));
            if(delta<=tolerance) continue;
        }
        ++result.different;
        result.maxDelta=std::max(result.maxDelta,delta);
        left=std::min(left,x);top=std::min(top,y);right=std::max(right,x);bottom=std::max(bottom,y);
    }
    if(result.different) result.box={left,top,right-left+1,bottom-top+1};
    return result;
}
void to_json(Json& j,const ImageDiff& d) {
    j={{"same",d.same()},{"different",d.different},{"total",d.total},
       {"ratio",d.total?double(d.different)/double(d.total):0.},{"maxDelta",d.maxDelta},
       {"sizes",{{d.a.w,d.a.h},{d.b.w,d.b.h}}},
       {"box",d.different?Json{d.box.x,d.box.y,d.box.w,d.box.h}:Json(nullptr)}};
}
Sprite diffImage(const Sprite& a,const Sprite& b,int tolerance,bool panels) {
    compareImages(a,b,tolerance); // validates both
    const int w=std::max(a.w,b.w),h=std::max(a.h,b.h),gap=2;
    Sprite out{panels?3*w+2*gap:w,h,{}};
    out.pixels.assign(size_t(out.w)*out.h,ink);
    const auto at=[](const Sprite& s,int x,int y) {return x<s.w && y<s.h?s.pixels[size_t(y)*s.w+x]:Color(0);};
    const int marked=panels?2*(w+gap):0;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        const Color p=at(a,x,y),q=at(b,x,y);
        if(panels) {
            if(x<a.w && y<a.h) out.pixels[size_t(y)*out.w+x]=p|0xff000000u;
            if(x<b.w && y<b.h) out.pixels[size_t(y)*out.w+w+gap+x]=q|0xff000000u;
        }
        const bool inA=x<a.w && y<a.h,inB=x<b.w && y<b.h;
        if(!inA && !inB) continue; // in neither picture: stays dark in every panel
        bool differs=!(inA && inB);
        for(int shift=0;shift<32 && !differs;shift+=8)
            differs=std::abs(int(p>>shift&255)-int(q>>shift&255))>tolerance;
        const unsigned grey=((q&255)*77+(q>>8&255)*150+(q>>16&255)*29)>>10; // a quarter of the luminance
        out.pixels[size_t(y)*out.w+marked+x]=differs?magenta:0xff000000u|(grey+24)*0x010101u;
    }
    return out;
}
namespace {
constexpr int sheetGap=2;
struct Grid {int columns,rows;};
Grid sheetGrid(Size cell,int count,int columns) {
    if(count<1 || columns<0 || cell.w<1 || cell.h<1) throw std::invalid_argument("Invalid contact sheet");
    if(!columns) columns=int(std::ceil(std::sqrt(double(count))));
    columns=std::min(columns,count);
    const int rows=(count+columns-1)/columns;
    if(size_t(columns)*(size_t(cell.w)+sheetGap)*size_t(rows)*(size_t(cell.h)+sheetGap)>size_t(1)<<27)
        throw std::length_error("Contact sheet is too large");
    return {columns,rows};
}
}
Size contactSheetSize(Size cell,int count,int columns) {
    const auto grid=sheetGrid(cell,count,columns);
    return {grid.columns*(cell.w+sheetGap)-sheetGap,grid.rows*(cell.h+sheetGap)-sheetGap};
}
Sprite contactSheet(std::span<const Sprite> cells,std::span<const std::string> captions,int columns) {
    if(cells.empty() || cells.size()>size_t(INT_MAX) || (!captions.empty() && captions.size()!=cells.size()))
        throw std::invalid_argument("Invalid contact sheet");
    const int w=cells[0].w,h=cells[0].h,n=int(cells.size());
    for(const auto& cell:cells) if(cell.w!=w || cell.h!=h || w<1 || h<1 || size_t(w)*h!=cell.pixels.size())
        throw std::invalid_argument("Contact sheet cells must share one size");
    const auto grid=sheetGrid({w,h},n,columns);
    columns=grid.columns;
    const int rows=grid.rows,gap=sheetGap;
    Sprite out{columns*(w+gap)-gap,rows*(h+gap)-gap,{}};
    out.pixels.assign(size_t(out.w)*out.h,ink);
    for(int i=0;i<n;++i) {
        const int ox=(i%columns)*(w+gap),oy=(i/columns)*(h+gap);
        for(int y=0;y<h;++y) for(int x=0;x<w;++x)
            out.pixels[size_t(oy+y)*out.w+ox+x]=cells[i].pixels[size_t(y)*w+x]|0xff000000u;
        if(!captions.empty()) tinyText(out,{ox+3,oy+3},captions[i],0xffffffffu,std::max(1,w/320));
    }
    return out;
}
} // namespace px
