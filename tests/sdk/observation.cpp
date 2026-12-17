#include <pixelux/observation.hpp>
#include <pixelux/performance.hpp>
int main() {
    px::Observation state;
    state.field("score",[]{return 42;});
    return state.read().at("score")==42 && state.hashes().size()==1 &&
           px::performanceReport({}).at("samples")==0?0:1;
}
