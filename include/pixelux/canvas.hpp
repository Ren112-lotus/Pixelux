#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <vector>

namespace px {
using Color = uint32_t; // 0xAABBGGRR, straight alpha at the drawing API boundary.
constexpr Color rgb(uint32_t hex, unsigned a = 255) {
    return (a << 24) | ((hex & 255) << 16) | (hex & 0xff00) | ((hex >> 16) & 255);
}
constexpr Color alpha(Color c, unsigned a) { return (c & 0xffffffu) | (a << 24); }
Color mix(Color a, Color b, float t);
struct Point { int x, y; };
struct Rect { int x, y, w, h; };
struct Size { int w, h; bool operator==(const Size&) const = default; };
struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };
constexpr Vec2 operator+(Vec2 a,Vec2 b) { return {a.x+b.x,a.y+b.y}; }
constexpr Vec2 operator-(Vec2 a,Vec2 b) { return {a.x-b.x,a.y-b.y}; }
constexpr Vec2 operator*(Vec2 a,float k) { return {a.x*k,a.y*k}; }
constexpr Vec2 operator/(Vec2 a,float k) { return {a.x/k,a.y/k}; }
constexpr float dot(Vec2 a,Vec2 b) { return a.x*b.x+a.y*b.y; }
inline float length(Vec2 v) { return std::sqrt(dot(v,v)); }
inline Vec2 normalized(Vec2 v) { float n=length(v); return n>1e-6f?v/n:Vec2{}; }
inline Point snap(Vec2 v) { return {int(std::round(v.x)),int(std::round(v.y))}; }
struct Camera {
    Vec2 origin{};
    float zoom = 1;
    Point screen(Vec2 world, float parallax = 1) const;
    Vec2 project(Vec2 world, float parallax = 1) const { return (world-origin*parallax)*zoom; }
};
Rect viewport(Size window, Size logical, bool integerScale);
bool validResolution(Size s);

struct Sprite {
    int w = 0, h = 0;
    std::vector<Color> pixels;
    static Sprite load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;
};

class Canvas {
public:
    explicit Canvas(Size size = {1,1});
    void resize(Size size);
    int width() const { return size_.w; }
    int height() const { return size_.h; }
    Size size() const { return size_; }
    // Premultiplied RGBA8. Opaque colors can be written directly.
    std::span<Color> data() { return pixels_; }
    std::span<const Color> data() const { return pixels_; }
    void clear(Color color = 0);
    Sprite snapshot() const;
    void subpixel(const Sprite& image, Vec2 position, float opacity=1);
    Color get(int x, int y) const;
    void pixel(int x, int y, Color color);
    void rect(int x, int y, int w, int h, Color color);
    void line(int x, int y, int x2, int y2, Color color);
    void ellipse(int cx, int cy, int rx, int ry, Color color);
    void polygon(std::initializer_list<Point> points, Color color);
    void gradient(int y, int height, Color top, Color bottom);
    void sprite(const Sprite& image, int x, int y, int scale = 1, bool mirror = false);
    void blit(const Sprite& image, Rect source, Rect dest, bool mirror = false, unsigned opacity = 255);
private:
    Size size_{};
    std::vector<Color> pixels_;
};

// Row-major tile indices. Negative indices are empty.
struct Tilemap {
    int columns, tileSize;
    std::vector<int> cells;
    int at(int col, int row) const;
    void draw(Canvas& target, const Sprite& atlas, Point offset = {}, int scale = 1) const;
};
} // namespace px
