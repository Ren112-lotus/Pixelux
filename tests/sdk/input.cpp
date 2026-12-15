#include <pixelux/actions.hpp>
#ifdef PIXELUX_WITH_VULKAN
#error "Input should not depend on the Vulkan runtime"
#endif
int main() {
    px::ActionMap map;map.bind("pause",{px::Binding::key(px::Key::P)});
    px::Input input;input.held[int(px::Key::P)]=true;
    map.update(input);
    px::ActionTape tape;tape.record(map,px::defaultFixedDelta);
    return tape.size()==1 && map["pause"].pressed?0:1;
}
