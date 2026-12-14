#include <pixelux/procedural.hpp>
#include <climits>
#include <stdexcept>

namespace px {
namespace {
int cell(double x) {
    if(!(x>INT_MIN+8. && x<INT_MAX-8.)) throw std::out_of_range("Procedural coordinate");
    return int(std::floor(x));
}
double unit(uint32_t h) {return h*(1./4294967296.);}
double fade(double t) {return t*t*t*(t*(6*t-15)+10);}
}
uint32_t Generator::hash(int x,int y,uint32_t channel) const {
    uint32_t v=uint32_t(x)*0x09e3779bu ^ uint32_t(y)*0x85ebca77u ^ (seed_+channel*0xc2b2ae3du);
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;
    return v^(v>>16);
}
float Generator::gradient(double x,double y) const {
    int u=cell(x),v=cell(y);
    constexpr float k=.70710678f;
    constexpr Vec2 vectors[]={{1,0},{0,1},{-1,0},{0,-1},{k,k},{-k,k},{k,-k},{-k,-k}};
    auto grad=[&](int i,int j) {
        Vec2 d=vectors[hash(i,j)&7];
        return d.x*(x-i)+d.y*(y-j);
    };
    auto a=fade(x-u),b=fade(y-v);
    return std::clamp(float(1.414213562*std::lerp(std::lerp(grad(u,v),grad(u+1,v),a),
        std::lerp(grad(u,v+1),grad(u+1,v+1),a),b)),-1.f,1.f);
}
float Generator::cellular(double x,double y) const {
    int u=cell(x),v=cell(y);
    double nearest=4;
    for(int i=u-2;i<=u+2;++i) for(int j=v-2;j<=v+2;++j) {
        double dx=i+unit(hash(i,j))-x,dy=j+unit(hash(i,j,1))-y;
        nearest=std::min(nearest,dx*dx+dy*dy);
    }
    return float(std::sqrt(nearest));
}
float Generator::fractal(double x,double y,Fractal f) const {
    if(f.octaves<1 || f.octaves>20 || !(f.gain>=0 && f.gain<=1 && f.lacunarity>=1 && f.frequency>0))
        throw std::invalid_argument("Invalid fractal");
    double amplitude=1,total=0,sum=0;
    for(int k=0;k<f.octaves;++k) {
        auto n=gradient(x*f.frequency+7.21*k,y*f.frequency-1.77*k);
        sum+=amplitude*(f.ridged?1-std::abs(n):.5+.5*n);
        total+=amplitude;
        amplitude*=f.gain;
        f.frequency*=f.lacunarity;
    }
    return float(sum/total);
}
std::vector<Vec2> Generator::scatter(Rect r,float minDistance) const {
    if(!(minDistance>0 && std::isfinite(minDistance)) || r.w<0 || r.h<0)
        throw std::invalid_argument("Invalid scatter region");
    std::vector<Vec2> result;
    double size=minDistance*.707106781;
    int x0=cell(r.x/size),x1=cell((double(r.x)+r.w)/size);
    int y0=cell(r.y/size),y1=cell((double(r.y)+r.h)/size);
    if((double(x1)-x0+1)*(double(y1)-y0+1)>16000000.) throw std::length_error("Limit scatter to a smaller area");
    auto candidate=[&](int x,int y){
        return Vec2{float((x+unit(hash(x,y,1)))*size),float((y+unit(hash(x,y,2)))*size)};
    };
    for(int j=y0;j<=y1;++j) for(int i=x0;i<=x1;++i) {
        auto p=candidate(i,j);
        if(p.x<r.x || p.y<r.y || p.x>=double(r.x)+r.w || p.y>=double(r.y)+r.h) continue;
        auto priority=std::tuple{hash(i,j),i,j};
        bool accept=true;
        for(int y=j-2;y<=j+2 && accept;++y) for(int x=i-2;x<=i+2;++x)
            if(std::tuple{hash(x,y),x,y}<priority && length(p-candidate(x,y))<minDistance) {
                accept=false;
                break;
            }
        if(accept) result.push_back(p);
    }
    return result;
}
TileChunk Generator::tiles(ChunkKey key,Fractal noise,const std::function<Tile(int,int,float)>& choose) const {
    constexpr int n=TileChunk::side;
    if(key.x<INT_MIN/n || key.x>INT_MAX/n || key.y<INT_MIN/n || key.y>INT_MAX/n)
        throw std::out_of_range("Chunk coordinates");
    TileChunk chunk;
    for(int j=0;j<n;++j) for(int i=0;i<n;++i) {
        int x=key.x*n+i,y=key.y*n+j;
        chunk.at(i,j)=choose(x,y,fractal(x,y,noise));
    }
    return chunk;
}
} // namespace px
