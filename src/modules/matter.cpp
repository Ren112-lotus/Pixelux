#include <pixelux/matter.hpp>
#include <stdexcept>

namespace px {
MatterGrid::MatterGrid(Size size,uint32_t seed):size_(size),state_(seed) {
    if(!validResolution(size)) throw std::invalid_argument("Invalid matter grid");
    size_t n=size_t(size.w)*size.h;
    cells_.resize(n); reacted_.resize(n); moved_.resize(n);
    known_[0]=true;
    table_[0].density=0;
}
void MatterGrid::define(uint8_t id,Substance s) {
    if(!id || !(s.density>=0 && std::isfinite(s.density) && s.mobility>=0 && s.mobility<=1 &&
                s.flammability>=0 && s.flammability<=1)) throw std::invalid_argument("Invalid substance");
    table_[id]=s;
    known_[id]=true;
}
size_t MatterGrid::index(int x,int y) const {
    if(unsigned(x)>=unsigned(size_.w) || unsigned(y)>=unsigned(size_.h))
        throw std::out_of_range("Matter cell outside grid");
    return size_t(y)*size_.w+x;
}
void MatterGrid::set(int x,int y,uint8_t type) {
    if(!known_[type]) throw std::invalid_argument("Undefined substance");
    cells_[index(x,y)]={type,0};
}
Grain MatterGrid::get(int x,int y) const { return cells_[index(x,y)]; }
bool MatterGrid::ignite(int x,int y) {
    auto& cell=cells_[index(x,y)];
    if(cell.burning || !table_[cell.type].burnTicks) return false;
    cell.burning=table_[cell.type].burnTicks;
    return true;
}
float MatterGrid::random() {
    state_=state_*1664525u+1013904223u;
    return float(state_>>8)/16777216.f;
}
size_t MatterGrid::count(uint8_t type) const {
    return std::count_if(cells_.begin(),cells_.end(),[type](auto c){return c.type==type;});
}
void MatterGrid::tick() {
    auto inside=[&](int x,int y){return unsigned(x)<unsigned(size_.w) && unsigned(y)<unsigned(size_.h);};
    // Evaluate contact reactions from the previous state so propagation
    // speed is independent of scan direction.
    reacted_=cells_;
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        auto i=index(x,y);
        auto& c=reacted_[i];
        auto& s=table_[c.type];
        if(!s.burnTicks && !c.burning) continue;
        bool wet=false,hot=false;
        for(auto d:{Point{-1,0},Point{1,0},Point{0,-1},Point{0,1}}) if(inside(x+d.x,y+d.y)) {
            auto n=cells_[index(x+d.x,y+d.y)];
            hot|=n.burning!=0; wet|=table_[n.type].extinguishes;
        }
        if(wet) c.burning=0;
        else if(c.burning) {
            if(!--c.burning) {
                if(!known_[s.residue]) throw std::logic_error("Undefined residue");
                c.type=s.residue;
            }
        } else if(hot && random()<s.flammability) c.burning=s.burnTicks;
    }
    cells_.swap(reacted_);
    std::fill(moved_.begin(),moved_.end(),0);
    reverse_=!reverse_;
    // Falling materials process bottom first. Rising material processes
    // top first. Swapped cells may not move a second time this tick.
    for(int dy:{1,-1}) for(int row=0;row<size_.h;++row) for(int col=0;col<size_.w;++col) {
        int y=dy>0?size_.h-1-row:row,x=reverse_?size_.w-1-col:col;
        auto i=index(x,y);
        auto& cell=cells_[i];
        if(!cell.type || moved_[i]) continue;
        auto& material=table_[cell.type];
        if(material.phase==Phase::Solid || (dy<0)!=(material.phase==Phase::Gas)) continue;
        if(random()>=material.mobility) continue;
        auto move=[&](int nx,int ny) {
            if(!inside(nx,ny)) return false;
            size_t j=index(nx,ny);
            auto& other=cells_[j];
            if(moved_[j]) return false;
            if(other.type) {
                auto& target=table_[other.type];
                if(ny==y || target.phase==Phase::Solid || target.phase==Phase::Powder) return false;
                if(dy>0 ? target.density>=material.density : target.density<=material.density) return false;
            }
            std::swap(cell,other);
            moved_[i]=moved_[j]=1;
            return true;
        };
        if(move(x,y+dy)) continue;
        int step=random()<.5f?-1:1;
        if(move(x+step,y+dy) || move(x-step,y+dy)) continue;
        if(material.phase!=Phase::Powder && !move(x+step,y)) move(x-step,y);
    }
}
void MatterGrid::draw(Frame& f,Point at,bool emission) const {
    for(int y=0;y<size_.h;++y) for(int x=0;x<size_.w;++x) {
        auto c=cells_[index(x,y)];
        if(!c.type) continue;
        Color color=table_[c.type].color;
        if(c.burning) {
            color=(c.burning+x+y)%3==0?rgb(0xffce65):rgb(0xff702f);
            if(emission) {
                Surface s;
                s.emission=color;s.radiance=2;
                f.surface().set(x+at.x,y+at.y,s);
            }
        }
        f.canvas.pixel(x+at.x,y+at.y,color);
    }
}
} // namespace px
