#include "../examples/cli_help.hpp"
#include <pixelux/batch.hpp>
#include <pixelux/content.hpp>
#include <iostream>
#include <stdexcept>

namespace {
using Path=std::filesystem::path;
std::string utf8(const Path& p) {
    auto bytes=p.generic_u8string();
    return {reinterpret_cast<const char*>(bytes.data()),bytes.size()};
}
void destination(const Path& output,std::span<const Path> sources) {
    for(auto& path:sources) if(std::filesystem::exists(output) && std::filesystem::equivalent(output,path))
        throw std::invalid_argument("Output collides with an input file");
    if(!output.parent_path().empty()) std::filesystem::create_directories(output.parent_path());
}
void verify(const Path& path) {
    auto archive=px::AssetPack::load(path);
    uint64_t bytes=0;
    for(auto& key:archive.keys()) {
        auto n=archive.read(key).size();
        bytes+=n;
        std::cout<<key<<"   "<<n<<" B\n";
    }
    std::cout<<archive.size()<<" files verified, "<<bytes<<" B raw, "<<std::filesystem::file_size(path)<<" B packed\n";
}
int bake(std::span<const Path> args) {
    constexpr std::string_view usage=
        "PixeluxBake atlas <output-prefix> <sprite.png>...\n"
        "PixeluxBake normal <output.png> <sprite.png>\n"
        "PixeluxBake pack <output.pxa> <file>...\n"
        "PixeluxBake verify <input.pxa>\n";
    if(args.size()==1 && px::cli::help(utf8(args[0]),usage)) return 0;
    if(args.size()==2 && args[0]=="verify") {verify(args[1]);return 0;}
    if(args.size()>=3) {
        auto sources=args.subspan(2);
        if(args[0]=="atlas") {
            auto png=args[1],json=args[1];png+=".png";json+=".json";
            destination(png,sources);destination(json,sources);
            px::AtlasBuilder builder;
            for(auto& file:sources) builder.add(utf8(file.stem()),px::Sprite::load(file));
            auto result=builder.pack();
            result.save(png,json);
            auto check=px::SpriteAtlas::load(png,json);
            std::cout<<check.regions.size()<<" sprites, "<<check.image.w<<" x "<<check.image.h<<" pixels\n";
            return 0;
        }
        if(args[0]=="pack") {
            destination(args[1],sources);
            px::AssetPack archive;
            for(auto& file:sources) archive.addFile(utf8(file.filename()),file);
            archive.save(args[1]);verify(args[1]);return 0;
        }
        if(args[0]=="normal" && args.size()==3) {
            destination(args[1],sources);
            px::normalMap(px::Sprite::load(args[2]),px::NormalSettings{}).save(args[1]);
            std::cout<<"Normal map written\n";return 0;
        }
    }
    std::cerr<<usage;
    return 2;
}
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv)
#else
int main(int argc,char** argv)
#endif
try {
    std::vector<Path> args;
    for(int i=1;i<argc;++i) args.emplace_back(argv[i]);
    return bake(args);
} catch(const std::exception& ex) {std::cerr<<ex.what()<<'\n';return 1;}
