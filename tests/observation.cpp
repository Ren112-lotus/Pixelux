#include "check.hpp"
#include <pixelux/observation.hpp>
#include <fstream>
using namespace px;

int main() {return test::run([] {
    test::Sandbox box("observation");
    CHECK(inIntegerRange(Json(-1),-1,1) && inIntegerRange(Json(1u),-1,1));
    CHECK(!inIntegerRange(Json(UINT64_MAX),-1,1) && !inIntegerRange(Json(1.0),0,1));
    const auto ref=box.path/"reference.jsonl",out=box.path/"actual.jsonl";
    REJECTS(checkOutputPaths({ref,box.path/"sub/../reference.jsonl"}));
    checkOutputPaths({{},out},{ref});
#ifdef _WIN32
    REJECTS(checkOutputPaths({ref},{box.path/"Reference.jsonl"}));
#endif
    auto read=[](const auto& path) {
        std::ifstream in(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    World a,b;
    for(World* world:{&a,&b}) {
        auto parent=world->create("base",{{1,2}});
        world->create("leaf",{{2,3}},parent);
    }
    Observation state;
    state.world("entities",a);
    CHECK(state.read().at("entities")==observeWorld(b));
    CHECK(state.read().at("entities").at(1).at("position")==Json::array({3.f,5.f}));
    const auto digest=state.hashes();
    a.get<Transform>(a.named("leaf")).position.x=4;
    CHECK(digest!=state.hashes());
    REJECTS(state.field("t",[]{return 1;}));
    REJECTS(state.world("entities",b));
    int x=0;
    state.field("x",[&]{return x;});
    state.part("actor",[&]{return StateHash().add(x).value();});
    state.part("level",[]{return 7;});
    CHECK(traceFields("all").empty() && traceFields("x,entities")==Fields({"x","entities"}));
    REJECTS(traceFields("x,"));
    REJECTS(state.read({"x","x"}));
    REJECTS(state.read({"unknown"}));
    auto sample=[&](TraceOptions options,int count,int change=-1) {
        ReplayTrace trace(state,options);
        for(int i=0;i<count;++i) {x=i+(i==change);trace.sample();}
        auto report=trace.finish();
        CHECK(report==trace.finish());
        REJECTS(trace.sample());
        return report;
    };
    CHECK(sample({.trace=out,.hash=ref,.fields={"x"}},60).at("ok"));
    CHECK(read(out).starts_with("{\"t\":0,\"x\":0}\n") && read(out).find("entities")==std::string::npos);
    auto result=sample({.hash=out,.verify=ref},60);
    CHECK(result.at("ok") && result.at("compared")==60 && read(ref)==read(out));
    CHECK(compareHashes(ref,out).at("ok"));
    CHECK(sample({.trace=out,.fields={"x"},.when="x == 3 || x >= 58"},60).at("ticks")==60);
    CHECK(read(out)=="{\"t\":3,\"x\":3}\n{\"t\":58,\"x\":58}\n{\"t\":59,\"x\":59}\n");
    CHECK(sample({.trace=out,.fields={"x"},.when="changed(x) && x < 3"},60).at("ok") && read(out)=="{\"t\":1,\"x\":1}\n{\"t\":2,\"x\":2}\n");
    REJECTS(sample({.trace=out,.when="y > 1"},1));
    REJECTS(sample({.trace=out,.when="x >"},1));
    result=sample({.hash=out,.verify=ref},60,13);
    CHECK(!result.at("ok") && result.at("tick")==13 && result.at("parts")==Json::array({"actor"}));
    CHECK(compareHashes(ref,out).at("tick")==13);
    CHECK(sample({.verify=ref},59).at("reason")=="missing");
    CHECK(sample({.verify=ref},61).at("reason")=="extra");
    REJECTS(sample({.hash=ref,.verify=ref},1));
    REJECTS(sample({.hash=out,.hashEvery=0},1));
    CHECK(sample({.hash=ref,.hashEvery=5},21).at("ok"));
    CHECK(sample({.verify=ref,.hashEvery=5},21).at("compared")==5);
    ReplayVerifier sparse(ref);
    CHECK(!sparse.ok() && sparse.nextTick()==0);
    for(x=0;x<=20;++x) if(sparse.nextTick()==uint64_t(x)) sparse.compare(x,state.hashes());
    CHECK(sparse.ok() && !sparse.nextTick() && sparse.finish().at("compared")==5);
    REJECTS(sparse.compare(25,state.hashes()));
    ReplayVerifier shortRun(ref);
    x=0;
    shortRun.compare(0,state.hashes());
    REJECTS(shortRun.compare(0,state.hashes()));
    const auto missing=shortRun.finish();
    CHECK(!shortRun.ok() && missing.at("missing")==4 && missing.at("lastMissingTick")==20);
    CHECK(shortRun.finish()==missing);
    for(const auto& bad:{"","{}","{\"t\":0,\"x\":\"a\"}","{\"t\":-1,\"x\":\"0000000000000000\"}",
                         "{\"t\":0,\"x\":\"0000000000000000\",\"t\":0}"}) {
        std::ofstream(out)<<bad;
        REJECTS(compareHashes(ref,out));
    }
    std::ofstream(out)<<read(ref)<<read(ref);
    REJECTS(compareHashes(ref,out));
    Observation invalid;
    invalid.field("value",[]{return Json::array({INFINITY});});
    REJECTS(invalid.read());
    REJECTS(invalid.hashes());
});}
