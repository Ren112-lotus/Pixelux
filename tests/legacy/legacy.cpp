// This producer builds with the released 12.0 SDK. It deliberately uses
// the 60 Hz recording interval and the original asset and save APIs.
#include <pixelux/runtime.hpp>
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    std::filesystem::path dir=argv[1];
    std::filesystem::create_directories(dir);
    px::Input input;
    px::ActionMap map;
    map.bind("jump",{px::Binding::key(px::Key::Space)});
    px::ActionTape tape(314159,1.f/60);
    for(int tick=0;tick<60;++tick) {
        input.held[int(px::Key::Space)]=tick>=12 && tick<36;
        map.update(input);
        tape.record(map);
    }
    tape.save(dir/"tape.json");
    px::SaveFile{}.save(dir/"save.json",{{"scene","lighthouse"},{"coins",17}});
    px::AssetPack pack;
    pack.addFile("slot-1.json",dir/"save.json");
    pack.addFile("jump.json",dir/"tape.json");
    pack.save(dir/"archive.pxa");
    std::cout<<"Generated with Pixelux " PIXELUX_VERSION "\n";
}
