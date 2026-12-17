#include <pixelux/agent.hpp>
#include <sstream>
struct Game final:px::Game {
    void update(px::Context&,float) override {}
    void draw(px::Frame&,const px::Context&) override {}
};
int main() {
    px::Agent agent([](const px::Fields&,uint32_t) {
        px::AgentGame app;
        app.game=std::make_unique<Game>();
        return app;
    });
    std::istringstream in(R"({"cmd":"step","ticks":5})");
    std::ostringstream out;
    return agent.serve(in,out)==0 && px::Json::parse(out.str()).at("tick")==5?0:1;
}
