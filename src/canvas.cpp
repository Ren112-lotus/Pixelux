#include <pixelux/canvas.hpp>
#include <lodepng.h>
#include <bit>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace px {
static_assert(std::endian::native == std::endian::little);
namespace {
constexpr uint32_t mul255(uint32_t v, uint32_t a) {
    return (v * a + 127) / 255;
}
constexpr Color scale(Color c, unsigned k) {
    return mul255(c & 255, k) | (mul255((c >> 8) & 255, k) << 8)
        | (mul255((c >> 16) & 255, k) << 16) | (mul255(c >> 24, k) << 24);
}
constexpr Color premul(Color c) {
    return (c >> 24) == 255 ? c : alpha(scale(c, c >> 24), c >> 24);
}
inline void over(Color& dst, Color src) {
    if (src >= 0xff000000u) dst = src;
    else if (src >> 24) dst = premul(src) + scale(dst, 255 - (src >> 24));
}
void pngCheck(unsigned err) {
    if (err) throw std::runtime_error(std::string("PNG: ") + lodepng_error_text(err));
}
} // namespace

Color mix(Color a, Color b, float t) {
    unsigned f = unsigned(std::clamp(t, 0.f, 1.f)*255.f + .5f);
    return scale(a, 255-f) + scale(b, f);
}
Point Camera::screen(Vec2 p, float parallax) const {
    return {int(std::round((p.x-origin.x*parallax)*zoom)),
            int(std::round((p.y-origin.y*parallax)*zoom))};
}
bool validResolution(Size s) {
    return s.w > 0 && s.h > 0 && s.w <= 4096 && s.h <= 4096 && s.w * s.h <= 8388608;
}
Rect viewport(Size window, Size logical, bool integerScale) {
    if (window.w < 1 || window.h < 1 || !validResolution(logical)) return {};
    double s = std::min(double(window.w) / logical.w, double(window.h) / logical.h);
    if (integerScale && s >= 1) s = std::floor(s);
    int w = std::max(1, int(std::round(s*logical.w)));
    int h = std::max(1, int(std::round(s*logical.h)));
    return {(window.w-w)/2, (window.h-h)/2, w, h};
}
Sprite Sprite::load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not open PNG: " + path.string());
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), {});
    std::vector<unsigned char> decoded;
    unsigned width, height;
    pngCheck(lodepng::decode(decoded, width, height, bytes));
    Sprite image{int(width),int(height),{}};
    image.pixels.resize(size_t(width)*height);
    std::memcpy(image.pixels.data(), decoded.data(), decoded.size());
    return image;
}
void Sprite::save(const std::filesystem::path& path) const {
    if (w <= 0 || h <= 0 || pixels.size() != size_t(w)*h)
        throw std::invalid_argument("Invalid image dimensions");
    std::vector<unsigned char> bytes;
    pngCheck(lodepng::encode(bytes, reinterpret_cast<const unsigned char*>(pixels.data()), w, h));
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    if (!file) throw std::runtime_error("Could not save PNG: " + path.string());
}
Canvas::Canvas(Size size) { resize(size); }
void Canvas::resize(Size s) {
    if (!validResolution(s)) throw std::invalid_argument("Invalid canvas dimensions");
    if (size_ == s) return;
    pixels_.assign(size_t(s.w)*s.h, 0);
    size_ = s;
}
void Canvas::clear(Color c) { std::fill(pixels_.begin(),pixels_.end(),premul(c)); }
Color Canvas::get(int x, int y) const {
    if (unsigned(x) >= unsigned(width()) || unsigned(y) >= unsigned(height())) return 0;
    Color c = pixels_[y*width()+x];
    unsigned a = c >> 24;
    if (!a || a == 255) return c;
    auto channel = [&](unsigned n){ return (((c >> n) & 255)*255 + a/2)/a; };
    return channel(0) | (channel(8)<<8) | (channel(16)<<16) | (a<<24);
}
void Canvas::pixel(int x, int y, Color c) {
    if (unsigned(x) < unsigned(width()) && unsigned(y) < unsigned(height()))
        over(pixels_[y*width()+x],c);
}
void Canvas::rect(int x, int y, int w, int h, Color c) {
    int x0 = std::max(0,x), y0 = std::max(0,y);
    int xe = int(std::min<int64_t>(width(),int64_t(x)+w));
    int ye = int(std::min<int64_t>(height(),int64_t(y)+h));
    if (x0 >= xe || y0 >= ye || !(c >> 24)) return;
    if ((c >> 24) == 255) {
        for (int j=y0; j<ye; ++j) std::fill_n(pixels_.data()+j*width()+x0,xe-x0,c);
    } else {
        Color src = premul(c);
        unsigned k = 255 - (c>>24);
        for (int j=y0; j<ye; ++j) {
            auto* p = pixels_.data()+j*width();
            for (int i=x0; i<xe; ++i) p[i] = src + scale(p[i],k);
        }
    }
}
void Canvas::line(int x, int y, int x2, int y2, Color c) {
    if (y == y2) { rect(std::min(x,x2),y,std::abs(x2-x)+1,1,c); return; }
    if (x == x2) { rect(x,std::min(y,y2),1,std::abs(y2-y)+1,c); return; }
    int dx = std::abs(x2-x), dy = -std::abs(y2-y);
    int sx = x < x2 ? 1 : -1, sy = y < y2 ? 1 : -1, e = dx+dy;
    for (;;) {
        pixel(x,y,c);
        if (x == x2 && y == y2) break;
        int d = e*2;
        if (d >= dy) { e += dy; x += sx; }
        if (d <= dx) { e += dx; y += sy; }
    }
}
void Canvas::ellipse(int x, int y, int rx, int ry, Color c) {
    if (rx < 0 || ry < 0) return;
    if (ry == 0) { rect(x-rx,y,rx*2+1,1,c); return; }
    for (int j=std::max(-ry,-y); j<=std::min(ry,height()-y-1); ++j) {
        float z = j/(ry+.35f);
        int half = int((rx+.45f)*std::sqrt(1-z*z));
        rect(x-half,y+j,half*2+1,1,c);
    }
}
void Canvas::polygon(std::initializer_list<Point> points, Color c) {
    if (points.size()<3) return;
    auto [lo,hi] = std::minmax_element(points.begin(),points.end(),[](Point a,Point b){return a.y<b.y;});
    std::vector<int> nodes;
    nodes.reserve(points.size());
    for (int y=std::max(0,lo->y); y<std::min(height(),hi->y); ++y) {
        nodes.clear();
        Point a = *(points.end()-1);
        for (Point b: points) {
            if ((a.y<=y) != (b.y<=y)) {
                double t = (y+.5-a.y)/(b.y-a.y);
                nodes.push_back(int(std::ceil(a.x+(b.x-a.x)*t-.5)));
            }
            a=b;
        }
        std::sort(nodes.begin(),nodes.end());
        for (size_t n=1; n<nodes.size(); n+=2)
            rect(nodes[n-1],y,nodes[n]-nodes[n-1],1,c);
    }
}
void Canvas::gradient(int y, int h, Color top, Color bottom) {
    for (int j=std::max(0,-y); j<std::min(h,height()-y); ++j)
        rect(0,y+j,width(),1,mix(top,bottom,float(j)/std::max(1,h-1)));
}
void Canvas::sprite(const Sprite& img, int x, int y, int scale, bool mirror) {
    blit(img,{0,0,img.w,img.h},{x,y,img.w*scale,img.h*scale},mirror);
}
void Canvas::blit(const Sprite& img, Rect s, Rect d, bool flip, unsigned opacity) {
    if (d.w<1 || d.h<1 || s.w<1 || s.h<1 || img.w<1 || img.h<1 ||
        img.pixels.size() < size_t(img.w)*img.h) return;
    opacity=std::min(255u,opacity);
    for (int j=std::max(0,-d.y); j<std::min(d.h,height()-d.y); ++j) {
        int v = s.y+int(int64_t(j)*s.h/d.h);
        if (v < 0 || v >= img.h) continue;
        for (int i=std::max(0,-d.x); i<std::min(d.w,width()-d.x); ++i) {
            int u = int(int64_t(i)*s.w/d.w);
            u = s.x + (flip ? s.w-1-u : u);
            if (u < 0 || u >= img.w) continue;
            Color c = img.pixels[v*img.w+u];
            pixel(d.x+i,d.y+j,alpha(c,mul255(c>>24,opacity)));
        }
    }
}
int Tilemap::at(int col, int row) const {
    if (row<0 || col<0 || col>=columns) return -1;
    size_t index=size_t(row)*columns+col;
    return index<cells.size()?cells[index]:-1;
}
void Tilemap::draw(Canvas& target, const Sprite& atlas, Point offset, int scale) const {
    if (columns<1 || tileSize<1 || atlas.w<tileSize || scale<1) return;
    int step=tileSize*scale, stride=atlas.w/tileSize;
    int rows=int((cells.size()+columns-1)/columns);
    for (int y=std::max(0,-offset.y/step); y<rows && offset.y+y*step<target.height(); ++y)
        for (int x=std::max(0,-offset.x/step); x<columns && offset.x+x*step<target.width(); ++x) {
            int id=at(x,y);
            if (id<0 || id/stride>=atlas.h/tileSize) continue;
            target.blit(atlas,{(id%stride)*tileSize,(id/stride)*tileSize,tileSize,tileSize},
                        {offset.x+x*step,offset.y+y*step,step,step});
        }
}
} // namespace px
