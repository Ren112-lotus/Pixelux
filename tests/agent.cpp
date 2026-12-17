#include "check.hpp"
#include <pixelux/agent.hpp>
#include <pixelux/frame.hpp>
#include <pixelux/performance.hpp>
#include <sstream>
using namespace px;
namespace fs=std::filesystem;

namespace {
struct Counter:Game {
    int x=0,jumps=0,speed=1;
    void update(Context& c,float) override {
        if(c.input.down(Key::D)) x+=speed;
        if(c.input.pressed(Key::Space)) ++jumps;
        if(c.input.pressed(Key::Escape)) c.quit=true;
    }
    void draw(Frame& f,const Context&) override {f.canvas.pixel(x,0,rgb(0x33bbdd));}
};
AgentGame make(const Fields& args,uint32_t) {
    if(!args.empty()) throw std::invalid_argument("Unexpected argument");
    AgentGame g;
    auto counter=std::make_unique<Counter>();
    auto* c=counter.get();
    g.game=std::move(counter);
    g.config.resolution={64,32};
    g.state.field("x",[c]{return c->x;});
    g.state.field("jumps",[c]{return c->jumps;});
    g.parameters["speed"]=[c](const Json& v) {
        if(!v.is_number_integer() || v<1 || v>4) throw std::invalid_argument("Bad speed");
        c->speed=v.get<int>();
    };
    g.controls["jump"]=[](Input& in,const Json& value){in.edge[32]=value.get<bool>();};
    g.commands["echo"]=[](const Json& args){return args;};
    g.state.field("box",[c]{return Json{{"left",c->x},{"lit",c->x>=10},{"corner",{c->x,0}}};});
    g.notes={{"jump","press on the first update"}};
    g.debugLayers={{"body","the counted pixel"},{"aim","where it goes"}};
    g.debug=[c](DebugDraw& d) {
        d.box("body",{float(c->x),20},{float(c->x)+4,24},rgb(0xff0000),"x");
        d.arrow("aim",{float(c->x),28},{float(c->x)+8,28},rgb(0x00ff00));
    };
    return g;
}
void conditions() {
    {
        // The state before may lack what a guard protects in the present one.
        const Json none={{"reach",nullptr}},some={{"reach",{{"kind","blade"}}}};
        const Condition guarded("reach != null && changed(reach.kind)");
        CHECK(!guarded.test(none,&none) && guarded.test(some,&none) && !guarded.test(some,&some));
        CHECK(Condition("reach != null && rose(reach.kind)").test(some,&none));
        CHECK(!Condition("fell(reach)").test(none,&none) && Condition("fell(reach)").test(none,&some));
        REJECTS(Condition("changed(reach.kind)").test(none,&some));
        for(const char* bad:{"x == -inf","x == -nan","x == +-3","x == -","x == +"}) REJECTS(Condition{bad});
        CHECK(Condition("x == -.5").test({{"x",-.5}}) && Condition("x == +2").test({{"x",2}}));
    }
    const Json state={{"hits",3},{"pose","pile08"},{"speed",-2.5},{"flags",{{"hit",true},{"down",false}}},
                      {"tip",{12,40.5}},{"target",nullptr},{"name",""}};
    const Json before={{"hits",2},{"pose","pile07"},{"speed",-2.5},{"flags",{{"hit",false},{"down",true}}},
                       {"tip",{12,40.5}},{"target",nullptr},{"name",""}};
    auto holds=[&](const char* text) {return Condition(text).test(state,&before);};
    CHECK(holds("hits == 3") && holds("hits>=3&&hits<4") && !holds("hits != 3") && holds("3 == hits"));
    CHECK(holds("pose == 'pile08'") && holds("pose != \"pile07\"") && holds("pose > 'pile07'"));
    CHECK(holds("flags.hit") && holds("flags.hit == true") && !holds("flags.down") && holds("!flags.down"));
    CHECK(holds("tip[1] > 40 && tip[0] == 12") && holds("speed < -2") && holds("speed == -2.5"));
    CHECK(holds("target == null") && !holds("target") && !holds("target > 3") && !holds("name") && holds("tip"));
    CHECK(holds("changed(hits)") && !holds("changed(speed)") && holds("rose(flags.hit)") && holds("fell(flags.down)"));
    CHECK(!holds("rose(flags.down)") && holds("changed(pose) && (hits == 9 || !target)"));
    CHECK(holds("hits == 9 || hits == 3 && speed < 0") && !holds("(hits == 9 || hits == 3) && speed > 0"));
    CHECK(!Condition("changed(hits)").test(state) && !Condition("rose(flags.hit)").test(state));
    CHECK(Condition("flags.hit && tip[0] > hits && flags.down == false").fields()==Fields({"flags","tip","hits"}));
    for(const char* bad:{"","hits ==","== 3","hits = 3","(hits == 3","hits == 3)","hits && && pose","flags.",
                         "tip[x]","tip[1","'open","changed(3)","changed(hits","hits == 3 pose","1.2.3 == hits"})
        REJECTS(Condition(bad));
    REJECTS(holds("flags.missing")); // a typo must not read as "never"
    REJECTS(holds("tip[2] == 1"));
    REJECTS(holds("target.x == 1"));
    REJECTS(holds("hits < 'three'"));
    REJECTS(holds("flags < 3"));
}
void pictures() {
    Sprite a{4,2,std::vector<Color>(8,rgb(0x102030))},b=a;
    CHECK(compareImages(a,b).same() && compareImages(a,b).box.w==0);
    b.pixels[1]=rgb(0x102032);
    b.pixels[6]=rgb(0xffffff);
    auto diff=compareImages(a,b);
    CHECK(!diff.same() && diff.different==2 && diff.total==8 && diff.maxDelta==239);
    CHECK(diff.box.x==1 && diff.box.y==0 && diff.box.w==2 && diff.box.h==2);
    CHECK(compareImages(a,b,2).different==1 && Json(compareImages(a,b,2)).at("box")==Json({2,1,1,1}));
    const auto marked=diffImage(a,b,0,false),panels=diffImage(a,b);
    CHECK(marked.w==4 && marked.pixels[1]==0xffff00ffu && marked.pixels[0]!=0xffff00ffu && marked.pixels[6]==0xffff00ffu);
    CHECK(panels.w==16 && panels.h==2 && panels.pixels[0]==rgb(0x102030) && panels.pixels[6]==rgb(0x102030));
    CHECK(panels.pixels[16+6+2]==rgb(0xffffff) && panels.pixels[12+1]==0xffff00ffu);
    Sprite wide{5,2,std::vector<Color>(10,rgb(0x102030))};
    diff=compareImages(a,wide);
    CHECK(!diff.same() && diff.different==2 && diff.total==10 && diff.box.x==4 && diff.box.h==2);
    CHECK(diffImage(a,wide).w==19);
    REJECTS(compareImages(a,b,256));
    {
        // One wider, one taller: the corner that neither covers is not compared.
        Sprite wide{5,2,std::vector<Color>(10,rgb(0x204060))},tall{3,4,std::vector<Color>(12,rgb(0x204060))};
        tall.pixels[4]=rgb(0x214060);
        for(const auto& [first,second]:{std::pair{&wide,&tall},std::pair{&tall,&wide}}) {
            const auto d=compareImages(*first,*second);
            CHECK(d.total==16 && d.different==2*2+3*2+1 && d.box.x==0 && d.box.y==0 && d.box.w==5 && d.box.h==4 && d.maxDelta==255 && !d.same());
            CHECK(compareImages(*first,*second,1).different==10 && compareImages(*first,*second,255).different==10);
            const auto marked=diffImage(*first,*second,0,false);
            CHECK(marked.w==5 && marked.h==4 && marked.pixels[1*5+1]==0xffff00ffu && marked.pixels[0*5+4]==0xffff00ffu);
            CHECK(marked.pixels[3*5+0]==0xffff00ffu && marked.pixels[0]!=0xffff00ffu);
            CHECK(marked.pixels[2*5+3]==marked.pixels[3*5+4] && marked.pixels[3*5+4]!=0xffff00ffu && marked.pixels[3*5+4]!=marked.pixels[0]);
            const auto panels=diffImage(*first,*second);
            CHECK(panels.w==3*5+4 && panels.pixels[3*panels.w+4]==marked.pixels[3*5+4] && panels.pixels[3*panels.w+7+4]==marked.pixels[3*5+4]);
        }
        const auto inside=compareImages(wide,Sprite{2,1,std::vector<Color>(2,rgb(0x204060))});
        CHECK(inside.total==10 && inside.different==8);
    }

    const Sprite base{16,10,std::vector<Color>(160,rgb(0x808080))};
    DebugDraw shapes;
    shapes.box("hurt",{2,2},{6,5},rgb(0xff0000));
    shapes.line("hit",{0,7},{7,7},rgb(0x00ff00));
    shapes.point("tip",{10,3},rgb(0x0000ff));
    CHECK(shapes.layers()==Fields({"hurt","hit","tip"}) && shapes.json().size()==3 && shapes.json({"hit"}).size()==1);
    CHECK(shapes.json().at(0)==Json({{"layer","hurt"},{"kind","box"},{"a",{2,2}},{"b",{6,5}},{"color","#ff0000"}}));
    DebugDraw named;
    named.point("tip",{8,8},rgb(0x123456),"stake");
    CHECK(named.json()==Json::array({{{"layer","tip"},{"kind","point"},{"a",{8,8}},{"color","#123456"},{"label","stake"}}}));
    CHECK(named.render(base,2,{},false).pixels!=DebugDraw().render(base,2).pixels);
    auto plain=shapes.render(base,1,{},false);
    CHECK(plain.w==16 && plain.pixels[2*16+2]==rgb(0xff0000) && plain.pixels[4*16+5]==rgb(0xff0000));
    CHECK(plain.pixels[3*16+3]==rgb(0x808080) && plain.pixels[5*16+2]==rgb(0x808080) && plain.pixels[7*16+7]==rgb(0x00ff00));
    CHECK(plain.pixels[3*16+10]==rgb(0x0000ff) && plain.pixels[3*16+12]==rgb(0x0000ff) && plain.pixels[3*16+13]==rgb(0x808080));
    auto big=shapes.render(base,3,{"hurt"},false);
    CHECK(big.w==48 && big.h==30 && big.pixels[6*48+6]==rgb(0xff0000) && big.pixels[14*48+17]==rgb(0xff0000));
    CHECK(big.pixels[7*48+7]==rgb(0xff0000) && big.pixels[8*48+8]!=rgb(0x808080) && big.pixels[10*48+10]==rgb(0x808080) && big.pixels[21*48+10]==rgb(0x808080));
    CHECK(shapes.render(base,2).pixels!=shapes.render(base,2,{},false).pixels); // the legend
    Canvas canvas({16,10});
    shapes.paint(canvas,{},false);
    CHECK(canvas.get(2,2)==rgb(0xff0000) && canvas.get(7,7)==rgb(0x00ff00));
    REJECTS(shapes.render(base,0));
    REJECTS(shapes.box("",{0,0},{1,1},0));
    REJECTS(shapes.point("tip",{NAN,0},0));
    Sprite label{12,8,std::vector<Color>(96,0)};
    CHECK(tinyText(label,{1,1},"T1",rgb(0xffffff))==7 && label.pixels[1*12+1]==rgb(0xffffff) && label.pixels[2*12+1]!=rgb(0xffffff));
    std::vector<Sprite> cells(5,base);
    const Fields names{"a","b","c","d","e"};
    const auto sheet=contactSheet(cells,names);
    CHECK(sheet.w==3*18-2 && sheet.h==2*12-2 && contactSheet(cells,{},5).h==10);
    cells[1].w=8;
    REJECTS(contactSheet(cells));
    CHECK(contactSheetSize({64,32},6)==Size{196,66} && contactSheetSize({64,32},6,6)==Size{394,32});
    REJECTS(contactSheetSize({8192,8192},4));
    REJECTS(contactSheetSize({0,8},4));
}
void inspection() {
    test::Sandbox box("agent-inspect");
    Agent a(make,{.directory=box.path,.maxTicks=200,.maxSamples=40,.maxEvents=8,.maxFrames=8});
    auto query=[&](Json command) {
        auto result=a.request(command);
        if(!result.at("ok").get<bool>()) throw std::runtime_error(result.dump());
        return result;
    };
    auto refused=[&](const char* text) {
        const auto before=query({{"cmd","query"}}).at("tick");
        const auto response=a.request(Json::parse(text));
        return !response.at("ok") && response.at("tick")==before;
    };
    const auto info=query({{"cmd","info"}});
    CHECK(info.at("notes").at("jump")=="press on the first update" && info.at("debugLayers").contains("aim"));
    CHECK(info.at("t").is_null() && info.at("maxEvents")==8);

    // Names for keys, and a stop at the first match.
    auto hit=query({{"cmd","until"},{"condition","box.lit"},{"maxTicks",50},{"input",{{"held",{"d"}},{"edge",{"Space"}}}},{"fields",{"x","jumps"}}});
    CHECK(hit.at("matched")==true && hit.at("tick")==10 && hit.at("t")==9 && hit.at("advanced")==10);
    CHECK(hit.at("match")==Json({{"tick",10},{"t",9},{"state",{{"x",10},{"jumps",1}}}}) && hit.at("state")==Json({{"x",10},{"jumps",1}}) && !hit.contains("capture"));
    auto miss=query({{"cmd","until"},{"condition","x >= 1000"},{"maxTicks",5},{"capture","never.png"}});
    CHECK(miss.at("matched")==false && miss.at("advanced")==5 && miss.at("state").at("x")==10 && !miss.contains("capture"));
    CHECK(!fs::exists(box.path/"never.png"));
    CHECK(query({{"cmd","step"},{"to",20},{"input",{{"held",{68}}}}}).at("state").at("x")==15);
    CHECK(refused(R"({"cmd":"step","to":20})") && refused(R"({"cmd":"step","to":19})") && refused(R"({"cmd":"step","to":21,"ticks":1})"));
    CHECK(refused(R"({"cmd":"step","input":{"edge":["Spacebar"]}})") && refused(R"({"cmd":"step","input":{"clicks":["Up"]}})"));
    CHECK(query({{"cmd","step"},{"input",{{"clicks",{"Right"}},{"pads",{{{"slot",0},{"edge",{"LB"}}}}}}}}).at("tick")==21);

    // Only the updates that match, with both numbers for the moment.
    query({{"cmd","reset"}});
    auto log=query({{"cmd","events"},{"ticks",30},{"condition","x == 4 || x == 9 || changed(jumps)"},
                    {"input",{{"held",{"D"}},{"jump",true}}},{"fields",{"x"}}});
    CHECK(log.at("advanced")==30 && log.at("matches")==3 && log.at("truncated")==false && log.at("events").size()==3);
    CHECK(log.at("events").at(0)==Json({{"tick",1},{"t",0},{"state",{{"x",1}}}}));
    CHECK(log.at("events").at(2)==Json({{"tick",9},{"t",8},{"state",{{"x",9}}}}) && log.at("state").at("x")==30);
    query({{"cmd","reset"}});
    log=query({{"cmd","events"},{"ticks",40},{"condition","x > 30"},{"input",{{"held",{"Right","D"}}}},{"limit",2},{"capture","e.png"},{"scale",2}});
    CHECK(log.at("matches")==10 && log.at("truncated")==true && log.at("events").size()==2);
    CHECK(log.at("events").at(1).at("capture").at("path")=="e-000032.png" && log.at("events").at(1).at("capture").at("width")==128);
    CHECK(Sprite::load(box.path/"e-000031.png").pixels[62]==rgb(0x33bbdd) && !fs::exists(box.path/"e.png"));
    CHECK(refused(R"({"cmd":"events","ticks":5})") && refused(R"({"cmd":"events","ticks":5,"condition":"y > 1"})"));
    CHECK(refused(R"({"cmd":"events","ticks":5,"condition":"box.right > 1"})") && refused(R"({"cmd":"events","ticks":5,"condition":"x >"})"));
    CHECK(refused(R"({"cmd":"events","ticks":5,"condition":"x","limit":9})") && refused(R"({"cmd":"step","debug":true})"));

    // Frames around the match are replayed from the recording.
    query({{"cmd","reset"}});
    query({{"cmd","input"},{"input",{{"held",{"D"}}}}});
    hit=query({{"cmd","until"},{"condition","box.lit"},{"capture","m.png"},{"before",3},{"after",2},{"sheet","s.png"}});
    CHECK(hit.at("matched")==true && hit.at("match").at("tick")==10 && hit.at("tick")==12 && hit.at("advanced")==12);
    CHECK(hit.at("frames").size()==6 && hit.at("capture").at("path")=="m-000010.png" && hit.at("capture").at("offset")==0);
    CHECK(hit.at("frames").at(0)==Json({{"path","m-000007.png"},{"width",64},{"height",32},{"tick",7},{"t",6},{"backend","canvas"},{"offset",-3}}));
    CHECK(hit.at("frames").at(5).at("offset")==2 && hit.at("frames").at(5).at("tick")==12);
    CHECK(hit.at("match").at("state").at("x")==10 && hit.at("state").at("x")==12);
    for(int tick=7;tick<=12;++tick) {
        char name[24];
        std::snprintf(name,sizeof name,"m-%06d.png",tick);
        CHECK(Sprite::load(box.path/name).pixels[size_t(tick)]==rgb(0x33bbdd));
    }
    CHECK(hit.at("sheet")==Json({{"path","s.png"},{"width",3*66-2},{"height",2*34-2},{"frames",6}}));
    CHECK(Sprite::load(box.path/"s.png").w==196 && !fs::exists(box.path/"m.png"));
    CHECK(query({{"cmd","step"}}).at("state").at("x")==13); // the held input survives the second pass
    query({{"cmd","save"},{"path","twice.tape"}});
    query({{"cmd","reset"}});
    CHECK(query({{"cmd","replay"},{"path","twice.tape"}}).at("state").at("x")==13);
    // Near the start there are fewer frames to show.
    query({{"cmd","reset"}});
    hit=query({{"cmd","until"},{"condition","x == 2"},{"input",{{"held",{"D"}}}},{"capture","early.png"},{"before",5}});
    CHECK(hit.at("frames").size()==3 && hit.at("frames").at(0).at("tick")==0 && hit.at("frames").at(0).at("t").is_null());
    CHECK(refused(R"({"cmd":"until","condition":"x > 1","before":1})") && refused(R"({"cmd":"until","condition":"x > 1","capture":"a.png","sheet":"b.png"})"));
    CHECK(refused(R"({"cmd":"until","condition":"x > 1","capture":"a.png","before":4,"after":4})"));
    CHECK(refused(R"({"cmd":"until","condition":"x > 1","capture":"a.png","before":1,"sheet":"a.png"})"));
    CHECK(refused(R"({"cmd":"until","condition":"x > 1","capture":"a.png","before":1,"sheet":"A-000002.png"})"));
    CHECK(query({{"cmd","until"},{"condition","x == 4"},{"input",{{"held",{"D"}}}},{"capture","a.png"},{"before",1},{"sheet","a-2b.png"}}).at("matched")==true);
    {
        // A name that only fits without the number is refused before the first update.
        const auto name=std::string(236,'n')+".png";
        CHECK(query({{"cmd","until"},{"condition","x > 1000"},{"maxTicks",1},{"capture",name}}).at("matched")==false);
        const auto before=query({{"cmd","query"}}).at("tick");
        CHECK(a.request({{"cmd","events"},{"ticks",3},{"condition","x > 0"},{"capture",name}}).at("ok")==false);
        CHECK(a.request({{"cmd","until"},{"condition","x > 0"},{"capture",name},{"after",1}}).at("ok")==false);
        CHECK(query({{"cmd","query"}}).at("tick")==before);
    }
    {
        // The second pass starts from the first update, so the session must fit in one replay.
        query({{"cmd","reset"}});
        query({{"cmd","step"},{"ticks",170}});
        const auto samples=query({{"cmd","perf"}}).at("performance");
        CHECK(refused(R"({"cmd":"until","condition":"x > 1","capture":"far.png","before":1})"));
        CHECK(query({{"cmd","perf"}}).at("performance")==samples);
        CHECK(query({{"cmd","until"},{"condition","x > 1"},{"maxTicks",30},{"input",{{"held",{"D"}}}},{"capture","far.png"},{"before",1}}).at("frames").size()==2);
    }
    query({{"cmd","set"},{"name","speed"},{"value",2}});
    CHECK(refused(R"({"cmd":"until","condition":"x > 1","capture":"a.png","before":1})"));
    CHECK(query({{"cmd","until"},{"condition","x > 1"},{"capture","late.png"},{"after",1}}).at("frames").size()==2);

    // Shapes over a capture, and the same numbers as JSON.
    query({{"cmd","reset"}});
    auto shot=query({{"cmd","step"},{"ticks",6},{"input",{{"held",{"D"}}}},{"capture","plain.png"}});
    CHECK(shot.at("capture").at("tick")==6 && shot.at("capture").at("t")==5 && !shot.at("capture").contains("debug"));
    shot=query({{"cmd","capture"},{"path","debug.png"},{"debug",true},{"scale",3}});
    CHECK(shot.at("capture").at("width")==192 && shot.at("capture").at("scale")==3 && shot.at("capture").at("debug")==Json({"aim","body"}));
    auto image=Sprite::load(box.path/"debug.png");
    CHECK(image.pixels[60*192+18]==rgb(0xff0000) && image.pixels[84*192+20]==rgb(0x00ff00));
    query({{"cmd","capture"},{"path","body.png"},{"debug",{"body"}}});
    image=Sprite::load(box.path/"body.png");
    CHECK(image.w==64 && image.pixels[20*64+6]==rgb(0xff0000) && image.pixels[28*64+8]!=rgb(0x00ff00));
    auto shapes=query({{"cmd","debug"},{"layers",{"aim"}}});
    CHECK(shapes.at("shapes")==Json::array({{{"layer","aim"},{"kind","arrow"},{"a",{6,28}},{"b",{14,28}},{"color","#00ff00"}}}));
    CHECK(shapes.at("layers").at("body")=="the counted pixel" && query({{"cmd","debug"}}).at("shapes").size()==2);
    CHECK(refused(R"({"cmd":"capture","path":"x.png","debug":["wings"]})") && refused(R"({"cmd":"capture","path":"x.png","scale":9})"));
    CHECK(refused(R"({"cmd":"debug","layers":["wings"]})") && refused(R"({"cmd":"capture","path":"x.png","debug":[]})"));

    // Before and after an edit.
    query({{"cmd","step"},{"input",{{"held",{"D"}}}},{"capture","moved.png"}});
    auto same=query({{"cmd","compare"},{"a","plain.png"},{"b","plain.png"}});
    CHECK(same.at("same")==true && same.at("different")==0 && same.at("box").is_null() && !same.contains("diff"));
    auto change=query({{"cmd","compare"},{"a","plain.png"},{"b","moved.png"},{"diff","diff.png"}});
    CHECK(change.at("same")==false && change.at("different")==2 && change.at("box")==Json({6,0,2,1}) && change.at("total")==64*32);
    CHECK(change.at("diff")==Json({{"path","diff.png"},{"width",196},{"height",32},{"view","panels"}}));
    image=Sprite::load(box.path/"diff.png");
    CHECK(image.pixels[6]==rgb(0x33bbdd) && image.pixels[66+7]==rgb(0x33bbdd) && image.pixels[132+6]==0xffff00ffu && image.pixels[132+7]==0xffff00ffu);
    change=query({{"cmd","compare"},{"a","plain.png"},{"b","debug.png"},{"diff","sizes.png"},{"view","marked"}});
    CHECK(change.at("same")==false && change.at("sizes")==Json({{64,32},{192,96}}) && change.at("diff").at("width")==192);
    CHECK(refused(R"({"cmd":"compare","a":"plain.png","b":"missing.png"})") && refused(R"({"cmd":"compare","a":"plain.png"})"));
    CHECK(refused(R"({"cmd":"compare","a":"plain.png","b":"moved.png","view":"both"})"));
    CHECK(refused(R"({"cmd":"compare","a":"plain.png","b":"moved.png","tolerance":256})"));
    CHECK(refused(R"({"cmd":"compare","a":"plain.png","b":"moved.png","diff":"plain.png"})"));
    CHECK(query({{"cmd","compare"},{"a","plain.png"},{"b","moved.png"}}).at("different")==2);

    // A game that differs from run to run cannot show the frames before a match.
    // The Agent says so and stays on the run that found it.
    static int runs=0;
    runs=0;
    Agent fickle([](const Fields& args,uint32_t seed) {
        auto game=make(args,seed);
        game.state.field("run",[run=++runs]{return run;});
        return game;
    },{.directory=box.path});
    const auto lost=fickle.request({{"cmd","until"},{"condition","x == 3"},{"input",{{"held",{"D"}}}},{"capture","f.png"},{"before",1}});
    CHECK(lost.at("ok")==false && lost.at("tick")==3 && lost.at("error").get<std::string>().find("deterministic")!=std::string::npos);
    CHECK(fickle.request({{"cmd","query"},{"fields",{"x","run"}}}).at("state")==Json({{"x",3},{"run",1}}));
}
void commands() {
    test::Sandbox box("agent");
    Agent a(make,{.seed=12,.directory=box.path,.maxTicks=200,.maxSamples=40});
    auto query=[&](Json command) {
        auto result=a.request(command);
        if(!result.at("ok").get<bool>()) throw std::runtime_error(result.dump());
        return result;
    };
    auto info=query({{"cmd","info"},{"id","a"}});
    CHECK(info.at("tick")==0 && info.at("id")=="a" && info.at("seed")==12);
    query({{"cmd","input"},{"input",{{"held",{68}},{"jump",true}}}});
    auto result=query({{"cmd","measure"},{"ticks",30},{"fields",{"x"}}});
    CHECK(result.at("samples").size()==30 && result.at("state")==Json({{"x",30}}));
    CHECK(query({{"cmd","step"},{"fields",{"x","jumps"}}}).at("state")==Json({{"x",31},{"jumps",1}}));
    for(const auto& invalid:{
        R"({"cmd":"step","ticks":-1})",R"({"cmd":"step","ticks":1.5})",R"({"cmd":"step","ticks":201})",
        R"({"cmd":"step","fields":["bad"]})",R"({"cmd":"measure","ticks":41})",
        R"({"cmd":"step","input":{"held":[512]}})",R"({"cmd":"step","input":{"bad":true}})",
        R"({"cmd":"step","capture":"../escape.png"})",R"({"cmd":"step","ticks":0})",
        R"({"cmd":"capture","path":"bad.txt"})",R"({"cmd":"reset","args":["bad"]})",
        R"({"cmd":"reset","seed":4294967296})",R"({"cmd":"set","name":"speed","value":0})",
        R"({"cmd":"unknown"})",R"({"cmd":"quit","unused":true})",R"({"cmd":"step","ticks":true})"}) {
        auto response=a.request(Json::parse(invalid));
        CHECK(!response.at("ok") && response.at("tick")==31);
    }
    auto shot=query({{"cmd","step"},{"capture","a.png"}});
    CHECK(shot.at("state").at("x")==32 && shot.at("capture").at("width")==64);
    CHECK(Sprite::load(box.path/"a.png").pixels[32]==rgb(0x33bbdd));
    CHECK(query({{"cmd","perf"}}).at("performance").at("samples")==32);
    auto hashes=query({{"cmd","hash"}}).at("hashes");
    query({{"cmd","save"},{"path","session.tape"}});
    CHECK(query({{"cmd","reset"},{"seed",7}}).at("tick")==0);
    CHECK(query({{"cmd","hash"}}).at("hashes")!=hashes);
    CHECK(query({{"cmd","replay"},{"path","session.tape"}}).at("tick")==32);
    CHECK(query({{"cmd","hash"}}).at("hashes")==hashes);
    query({{"cmd","set"},{"name","speed"},{"value",2}});
    CHECK(!a.request({{"cmd","save"},{"path","other.tape"}}).at("ok"));
    CHECK(query({{"cmd","step"},{"input",{{"held",{68}}}}}).at("state").at("x")==34);
    CHECK(query({{"cmd","call"},{"name","echo"},{"args",44}}).at("result")==44);
    CHECK(query({{"cmd","step"},{"ticks",100},{"input",{{"edge",{256}}}}}).at("advanced")==1);
    CHECK(!a.request({{"cmd","step"}}).at("ok"));
    query({{"cmd","reset"}});
    query({{"cmd","quit"}});
    CHECK(a.closed() && !a.request({{"cmd","reset"}}).at("ok"));
}
void protocol() {
    Agent agent(make);
    std::stringstream in,out;
    in<<"bad json\n[]\n{\"cmd\":\"quit\",\"cmd\":\"quit\"}\n"<<std::string(1024*1024+1,' ')<<"\n";
    for(int i=1;i<=10;++i) in<<R"({"cmd":"step","ticks":3})"<<'\n';
    in<<R"({"cmd":"quit"})"<<'\n'<<R"({"cmd":"reset"})"<<'\n';
    CHECK(agent.serve(in,out)==0 && agent.closed());
    std::string line;
    int n=0;
    while(std::getline(out,line)) {
        const auto row=Json::parse(line);
        if(n<4) CHECK(!row.at("ok") && row.at("tick")==0);
        else CHECK(row.at("ok") && row.at("tick")==std::min(30,(n-3)*3));
        ++n;
    }
    CHECK(n==15);
    Agent eof(make);
    std::istringstream last(R"({"cmd":"query"})");
    std::ostringstream response;
    CHECK(eof.serve(last,response)==0 && Json::parse(response.str()).at("ok"));
}
void performance() {
    FrameStats a,b;
    a.tick=1;a.updateMs=2;a.gpuMs=5;a.gpu.lighting=4;
    b.tick=3;b.updateMs=1;b.drawMs=2;b.gpuMs=12;b.gpu.lighting=10;
    auto stats=performanceReport({a,b},10);
    CHECK(stats.at("overBudget")==1 && stats.at("worstTick")==3 && stats.at("limitingSide")=="gpu");
    CHECK(stats.at("stages").at(0).at("stage")=="gpu.lighting" && stats.at("gpu").at("p95Ms")==12);
    CHECK(performanceReport({}).at("cpu").is_null());
    REJECTS(performanceReport({},0));
}
}
int main(){return test::run([]{commands();protocol();performance();conditions();pictures();inspection();});}
