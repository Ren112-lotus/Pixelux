#include "check.hpp"
#include <pixelux/animation.hpp>
#include <numbers>
using namespace px;
using test::near;
namespace {
void events() {
    Motion m;m.events={{0,"loop"},{.25f,"foot","left"},{.75f,"foot","right"},{1,"end"}};
    MotionCursor player;
    auto e=player.advance(m,2.25);
    CHECK(e.size()==9 && e[0].payload=="left" && e[2].name=="end" && e[3].name=="loop");
    CHECK(e[8].payload=="left" && player.time()==.25);
    e=player.advance(m,-.5);
    CHECK(e.size()==3 && e[0].name=="loop" && e[1].name=="end" && e[2].payload=="right");
    CHECK(player.time()==.75 && player.advance(m,0).empty());
    m.loop=false;
    player.seek(m,-1);CHECK(player.time()==0);
    CHECK(player.advance(m,6).size()==3 && player.time()==1);
    CHECK(player.advance(m,6).empty());
    CHECK(player.advance(m,-6).back().name=="loop");
    m.loop=true; REJECTS(player.advance(m,1.e10));
    m.events.push_back({.1f,"back"});REJECTS(player.advance(m,1));
}
void ik() {
    Skeleton s;
    s.add({});s.add({0,{{6,0}}});s.add({1,{{4,0}}});
    auto p=s.sample({},0);
    auto initial=p;
    auto r=s.solveIK(p,2,{3,7});
    CHECK(r.reached && r.error<.001 && p[1].rotation>0);
    auto second=s.solveIK(p,2,{3,7},-1);
    CHECK(second.reached && p[1].rotation<0);
    r=s.solveIK(p,2,{0,20});CHECK(!r.reached && near(r.tip.y,10) && near(r.error,10));
    r=s.solveIK(p,2,{0,0});CHECK(!r.reached && near(length(r.tip),2));
    Affine m=Transform{{100,60},.71f,{-2,3}}.matrix();
    auto target=m.point({-4,2});
    r=s.solveIK(p,2,target,-1,1,m);CHECK(r.reached);
    auto a=p[0].rotation;
    s.solveIK(p,2,{2,7},1,0);CHECK(p[0].rotation==a);
    p[1].scale={1,2};REJECTS(s.solveIK(p,2,{2,2}));
    p=initial;REJECTS(s.solveIK(p,1,{2,2}));
    auto cc=s.solveChain(p,0,2,{3,7},{},64,.001f);
    CHECK(cc.reached && cc.error<=.001f);
    p=initial;
    std::array<JointLimit,1> locked{{{1,0,0}}};
    auto clamped=s.solveChain(p,0,2,{3,7},locked);
    CHECK(!clamped.reached && near(p[1].rotation,0));
    CHECK(near(length(clamped.tip),10));
    p=initial;
    p[1].position={0,5};p[2].position={-7,0};
    CHECK(s.solveIK(p,2,{-4,5}).reached);
    auto layer=s.layer(initial,p,std::array{0.f,.5f,1.f});
    CHECK(layer[0].rotation==0 && near(layer[1].position.y,2.5f) && layer[2].position.x==-7);
    REJECTS(s.layer(initial,p,std::array{1.f}));
}
void blends() {
    Skeleton s;s.add({});
    auto motion=[](float distance,float seconds,float r) {
        Motion m;m.duration=seconds;
        m.tracks={{{0,{{0,0},r}},{seconds,{{distance,0},r}}}};
        return m;
    };
    BlendTree b;
    b.add({2,0},motion(20,2,-3.1f));b.add({0,0},motion(10,1,3.1f));
    auto p=b.sample(s,{1,0},1.5f).front();
    CHECK(near(p.position.x,7.5f) && near(std::abs(p.rotation),std::numbers::pi_v<float>));
    CHECK(near(b.sample(s,{-3,0},.5f)[0].position.x,5));
    CHECK(near(b.sample(s,{9,0},.5f)[0].position.x,10));
    REJECTS(b.add({0,15},{}));
    BlendTree grid(BlendTree::Mode::Directional);
    grid.add({-1,0},motion(1,2,0));grid.add({1,0},motion(4,1,0));grid.add({0,1},motion(7,2,0));
    auto w=grid.weights({0,0});CHECK(near(w[0],1.f/3)&&near(w[1],w[2]));
    CHECK(near(grid.sample(s,{0,1},.5f)[0].position.x,3.5f));
    CHECK(near(grid.sample(s,{0,0},.5f)[0].position.x,2));
}
}
int main(){return test::run([]{events();ik();blends();});}
