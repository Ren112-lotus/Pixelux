#include "check.hpp"
#include <pixelux/ai.hpp>
using namespace px;
int main(){return test::run([]{
    auto grid=[](Point p){return p.y==0 && p.x==1?100.f:1.f;};
    auto path=astar({0,0},{2,0},{-1,0,5,4},grid);
    CHECK(path.reached && path.points.size()==5 && test::near(path.cost,4));
    auto diagonal=astar({0,0},{2,0},{0,0,3,2},grid,true);
    CHECK(diagonal.reached && diagonal.points.size()==3 && test::near(diagonal.cost,2.828427f));
    auto blocked=astar({0,0},{1,1},{0,0,2,2},[](Point p){return p.x==p.y?1.f:0.f;},true);
    CHECK(!blocked.reached);
    auto budget=astar({0,0},{100,100},{0,0,101,101},grid,false,5);
    CHECK(!budget.reached && budget.visited==5);
    Canvas view({48,32});
    drawPath(view,path,8);
    CHECK(view.get(4,4)!=0);
    World w;
    auto first=w.create("first",{{-10,10}});
    auto second=w.create("second",{{2,0}},first);
    SpatialIndex index(4);
    index.rebuild(w);
    CHECK(index.nearby({-8,10},4)==std::vector<Entity>{second,first});
    index.set(first,{92,0},1);
    CHECK(index.nearby({-8,10},5).size()==1);
    CHECK(index.nearby({92,0},3,2).empty());
    index.erase(first);
    CHECK(index.nearby({0,0},200).size()==1);
    int tries=0,actions=0;
    auto tree=Behavior::selector({
        Behavior::check([&]{++tries;return false;}),
        Behavior::sequence({Behavior::wait(.5f),
            Behavior::task([&](float){++actions;return Status::Success;})})
    });
    CHECK(tree.tick(.25f)==Status::Running && tries==1 && actions==0);
    CHECK(tree.tick(.25f)==Status::Success && tries==1 && actions==1);
    CHECK(tree.tick(.25f)==Status::Running && tries==2);
    tree.reset();
    CHECK(tree.tick(.25f)==Status::Running && tries==3);
    CHECK(Behavior::invert(Behavior::check([]{return false;})).tick(0)==Status::Success);
});}
