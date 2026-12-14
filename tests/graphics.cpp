#include <pixelux/vfx.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <limits>

using namespace px;
namespace {
void expect(bool test,const char* name) {
    if(!test) throw std::runtime_error(name);
}
template<class F> void rejects(F fn,const char* name) {
    try {fn();}
    catch(const std::exception&) {return;}
    throw std::runtime_error(name);
}
bool near(float a,float b,float tolerance=.005f) {return std::abs(a-b)<tolerance;}
constexpr Color red=rgb(0xff0000),white=rgb(0xffffff),black=rgb(0),blue=rgb(0x0000ff);
void layers() {
    Frame frame;
    frame.begin({12,8},1);
    frame.layer(7).image.pixel(3,3,blue);
    frame.layer(-1).image.clear(red);
    frame.layer(8).image.clear(white);
    frame.layer(8).visible=false;
    frame.layer(2).image.rect(0,0,1,1,white);
    frame.layer(2).position={3,4};
    frame.flushLayers();
    auto& c=frame.canvas;
    expect(c.get(3,3)==blue && c.get(3,4)==white && c.get(3,2)==red,"layer order, visibility and offsets");
    auto image=c.snapshot();
    c.clear();
    expect(image.pixels[39]==blue,"render texture snapshot owns data");
    c.subpixel({1,1,{red}},{1.5f,2.5f});
    for(int y=2;y<=3;++y) for(int x=1;x<=2;++x)
        expect(c.get(x,y)==alpha(red,64),"bilinear alpha weights");
    expect(c.get(3,2)==0,"subpixel coverage");
    c.clear();
    c.pixel(0,0,red);
    composite(c,c,{1,0});
    expect(c.get(1,0)==red && c.get(2,0)==0,"overlapping self-composite snapshot");
    expect(blend(red,blue,Blend::Screen)==rgb(0xff00ff) && blend(red,blue,Blend::Multiply)==black,
           "blend channels");
    Composite op;
    Sprite mask{2,1,{white,alpha(white,128)}};
    op.mask=&mask;op.maskOrigin={5,2};
    op.custom=[](Color,Color) {return blue;};
    c.clear(black);
    composite(c,image,{},op);
    expect(c.get(4,2)==black && c.get(5,2)==blue && c.get(6,2)==rgb(0x000080) && c.get(7,2)==black,
           "soft sprite mask, origin and custom callback");
    Stencil stencil({12,8});
    stencil.stamp(mask,{2,1},0xb3,129);
    expect(stencil.at(2,1)==0xb3 && !stencil.at(3,1),"stencil alpha cutoff");
    StencilState state;
    state.reference=3;state.readMask=15;state.writeMask=15;
    state.pass=StencilOp::Increment;state.fail=StencilOp::Invert;
    expect(stencil.test(2,1,state) && stencil.at(2,1)==0xb4,"masked increment");
    expect(!stencil.test(2,1,state) && stencil.at(2,1)==0xbb,"masked fail op");
    stencil.clear();
    stencil.rect({-3,-2,7,4},1);
    op={};op.stencil=&stencil;
    c.clear();
    decal(c,Sprite{1,1,{white}},{0,0,8,8},op);
    expect(c.get(3,1)==white && !c.get(4,1) && !c.get(3,2),"clipped decal");
    auto& v=frame.view({4,4},{0,0,12,8},.5f);
    v.layer(1).image.clear(blue);
    frame.flushLayers();
    expect(v.canvas.get(2,2)==blue && frame.viewWidth()==6 && v.fx.time==1,"child view layers");
    rejects([&]{frame.view({4,4},{0,0,4,4});},"duplicate view");
    frame.overlay({23,19}).clear(white);
    frame.surface().set(1,1,Surface{});
    frame.begin({5,4},2);
    expect(!frame.viewImage() && !frame.materials() && !frame.overlayImage() && frame.outputSize()==Size{5,4},
           "clear optional scene state");
    frame.layer(2).image.clear(red);frame.reflect({2});
    expect(frame.background().get(1,1)==red,"reflect flushes layers");
    rejects([&]{frame.reflect({2});},"reject double reflection");
}
void materials() {
    SurfaceMap map;
    map.reset({9,7});
    Surface mat;
    mat.normal={-.64f,.51f};mat.height=.12f;mat.depth=.7867f;mat.lightMask=0x56ef;
    mat.specular=.59f;mat.occlusion=.95f;mat.transmission=red;mat.emission=blue;mat.radiance=7.4f;
    map.fill({-2,1,5,8},mat);
    auto m=map.get(2,6);
    expect(near(m.normal.x,-.64f) && near(m.normal.y,.51f) && near(m.depth,.7867f,.00002f) &&
           near(m.height,.12f) && near(m.specular,.59f) && near(m.occlusion,.95f) && m.transmission==red &&
           m.emission==blue && near(m.radiance,7.4f,.04f) && m.lightMask==0x56ef,"material packing");
    expect(map.get(3,6).lightMask==0xffff && !map.get(-1,0).height,"clipped material region");
    Sprite a{2,1,{white,0}},b{1,1,{rgb(0x80ff00)}},emission{1,1,{alpha(red,128)}};
    mat.radiance=2;
    map.stamp({3,2,4,1},{&b,&emission,&b,&b,&b,&a},mat);
    m=map.get(4,2);
    expect(near(m.normal.x,0) && near(m.normal.y,1) && near(m.specular,.5f) && near(m.height,.5f)
        && near(m.depth,.5f) && near(m.radiance,1,.04f) && map.get(5,2).radiance==0,"mapped surface samples");
    Sprite invalid{2,2,{white}};
    rejects([&]{map.stamp({0,0,3,3},{&invalid});},"invalid surface sprite");
    Canvas c({16,16});
    Sprite dot{1,1,{red}};
    SpriteStyle style;style.outline=1;style.outlineColor=blue;
    styledSprite(c,dot,{4,4,5,5},style);
    expect(c.get(4,4)==red && c.get(3,5)==blue && c.get(2,5)==0,"outline distance");
    style={};style.dissolve=1;c.clear();
    styledSprite(c,dot,{0,0,16,16},style);
    expect(std::all_of(c.data().begin(),c.data().end(),[](auto p){return p==0;}),"full dissolve");
    float n=noise({.25f,-.91f},457);
    expect(n>=0 && n<=1 && n==noise({.25f,-.91f},457),"deterministic value noise");
}
void color() {
    Curve curve{{{0,.2f},{.5f,.7f},{1,.8f}}};
    expect(near(curve.evaluate(.25f),.45f) && near(curve.evaluate(1.4f),.8f),"linear tone curve");
    rejects([]{Curve{{{0,1},{0,1}}}.evaluate(.5f);},"invalid curve");
    Lut3D cube=Lut3D::generate(2,[](Vec3 v){return Vec3{v.z,v.y,1-v.x};});
    expect(cube.values[1].z==0 && cube.values[2].y==1 && cube.values[4].x==1,"red-major .cube ordering");
    auto path=std::filesystem::path("pixelux-test-graphics.cube");
    {
        std::ofstream out(path);
        out<<"\xef\xbb\xbf# sample LUT\nTITLE \"unit\"\nLUT_3D_SIZE 2\nDOMAIN_MIN -1 0 0\nDOMAIN_MAX 2 1 1\n";
        for(auto v:cube.values) out<<v.x<<" "<<v.y<<" "<<v.z<<" # data\n";
    }
    auto disk=Lut3D::load(path);
    expect(disk.edge==2 && disk.values[6].y==1 && disk.minimum.x==-1 && disk.maximum.x==2,".cube parser");
    std::ofstream(path)<<"LUT_3D_SIZE 2\n0 0 1\n";
    rejects([&]{Lut3D::load(path);},"truncated LUT");
    std::ofstream(path)<<"LUT_3D_SIZE 66\n";
    rejects([&]{Lut3D::load(path);},"oversized LUT");
    std::ofstream(path)<<"LUT_3D_SIZE 2\n1 0 3 bad\n";
    rejects([&]{Lut3D::load(path);},"extra values in LUT");
    std::filesystem::remove(path);
    cube.values.front().x=std::numeric_limits<float>::infinity();
    rejects([&]{cube.validate();},"nonfinite LUT");
}
void environment() {
    DayCycle cycle;
    expect(cycle.sample(0).night==1 && cycle.sample(60).day==1 && cycle.sample(30).dusk>.99f &&
           cycle.sample(120).night==1,"day cycle periodicity");
    Wind wind;
    auto root=Vec2{12,29};
    auto tip=wind.bend(root,{12,9},.53f);
    expect(near(length(tip-root),20) && tip.x>root.x,"wind preserves stalk length");
    Weather weather;
    weather.transition({1,0,0},0);
    weather.transition({0,1,0},2);
    weather.update(1);
    expect(near(weather.current().rain,.5f) && near(weather.current().snow,.5f),"weather tween");
    weather.transition({0,0,1},2);
    weather.update(3);
    expect(weather.current().dust==1 && weather.current().rain==0,"retarget and finish transition");
    WaveField waves({41,41});
    int center=41*20+20;
    waves.disturb({20,20},2,3);
    expect(waves.samples()[center]==3 && waves.samples()[center+3]==0,"local wave impulse");
    waves.advance(.2f,33);
    expect(std::abs(waves.samples()[center+5])>.01f && waves.samples()[center-20]==0,"wave propagation and boundary");
    for(int j=0;j<120;++j) waves.advance(.05f,47,3);
    expect(std::all_of(waves.samples().begin(),waves.samples().end(),[](float v){return std::abs(v)<.01f;}),
        "damped stable wave equation");
}
void particles() {
    ParticleSystem p(2);
    Particle drop;
    drop.position={11,0};drop.velocity={0,50};drop.bounce=.6f;drop.lifetime=.4f;
    p.collider=ParticleSystem::floor(8);
    p.field=[](Vec2,float){return Vec2{20,0};};
    expect(p.emit(drop) && p.emit(drop) && !p.emit(drop),"particle cap");
    p.update(.25f);
    auto hit=p.particles()[0];
    expect(hit.position.x>11 && near(hit.position.y,8) && near(hit.velocity.y,-30),"vector field and bounce");
    p.onDeath=[](const Particle& parent,ParticleSystem& sys) {
        Particle child;
        child.generation=parent.generation+1;
        sys.emit(child);
    };
    p.update(.2f);
    expect(p.size()==2 && p.particles()[1].generation==1 && p.particles()[0].age==0,"safe sub-emitters");
    p.clear();
    p.fragment({2,2,{0,red,white,0}},{5,5},1,10);
    expect(p.size()==2 && length(p.particles()[0].velocity)>0,"opaque fragments");
    Frame frame;
    frame.begin({32,32},0);
    p.lit=false;p.draw(frame);
    auto pos=snap(p.particles()[0].position);
    expect(frame.materials() && !frame.materials()->get(pos.x,pos.y).lightMask,"particle lighting mask");
    Trail path(1);
    path.push({4,20},.2f);path.push({23,20},.6f);
    path.draw(frame.canvas,.7f,5,white,red);
    expect(frame.canvas.get(10,20)!=black,"trail strip");
    Afterimages ghosts;
    ghosts.push({1,1,{white}},{20,3},0);
    ghosts.draw(frame.canvas,.1f);
    expect(frame.canvas.get(20,3)!=black && frame.canvas.get(20,3)!=white,"fading sprite copy");
    lightning(frame,{1,1},{26,25},5,white);
    expect(!frame.lights().empty(),"lightning emission");
    shockwave(frame,{12,15},8,3,blue);
    expect(frame.fx.warp.shockwave>0,"shockwave distortion");
}
} // namespace

int main() try {
    layers();materials();color();environment();particles();
    std::cout<<"Compositing, material, color, wave and VFX checks passed\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
