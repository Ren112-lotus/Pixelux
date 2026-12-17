#include <pixelux/headless.hpp>
struct Game final:px::Game {
    void update(px::Context&,float) override {++count;}
    void draw(px::Frame&,const px::Context&) override {}
    int count=0;
};
int main() {
    Game game;
    px::Headless h(game);
    return h.step(30)==30 && game.count==30?0:1;
}
