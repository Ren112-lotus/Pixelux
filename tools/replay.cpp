#include "../examples/cli_help.hpp"
#include <pixelux/inspect.hpp>
#include <pixelux/observation.hpp>
#include <charconv>
#include <pixelux/tape.hpp>
#include <iostream>
using namespace px;

#ifdef _WIN32
int wmain(int argc,wchar_t** argv)
#else
int main(int argc,char** argv)
#endif
try {
    constexpr std::string_view usage=
        "PixeluxReplay inspect FILE.tape\nPixeluxReplay diff REFERENCE.jsonl ACTUAL.jsonl\n"
        "PixeluxReplay image BEFORE.png AFTER.png [DIFF.png] [--tolerance N] [--marked]\n"
        "Returns JSON. Exit 0 on success, 1 on error, 2 on mismatch. See --help-json.\n";
    const auto op=argc>1?std::filesystem::path(argv[1]).string():"";
    if(argc==2 && op=="--help-json") {
        auto info=px::cli::describe(usage);
        info["commands"]={"inspect FILE.tape","diff REFERENCE.jsonl ACTUAL.jsonl",
                          "image BEFORE.png AFTER.png [DIFF.png] [--tolerance N] [--marked]"};
        info["exit"]={{"match",0},{"error",1},{"mismatch",2}};
        std::cout<<info.dump()<<'\n';
        return 0;
    }
    if(argc==3 && op=="inspect") {
        const auto tape=InputTape::load(argv[2]);
        const auto& i=tape.info();
        std::cout<<Json{{"ok",true},{"engine",i.engine},{"app",i.app},{"args",i.args},
            {"resolution",{i.resolution.w,i.resolution.h}},{"seed",i.seed},{"tickRate",i.tickRate},
            {"ticks",tape.size()},{"seconds",tape.duration()}}.dump()<<'\n';
        return 0;
    }
    if(argc==4 && op=="diff") {
        const auto result=compareHashes(argv[2],argv[3]);
        std::cout<<result.dump()<<'\n';
        return result.at("ok").get<bool>()?0:2;
    }
    if(argc>=4 && op=="image") {
        // DIFF.png shows before, after and the changed pixels in magenta, or only the last with --marked.
        std::vector<std::filesystem::path> files;
        int tolerance=0;
        bool marked=false;
        for(int i=2;i<argc;++i) {
            const auto arg=std::filesystem::path(argv[i]);
            if(arg=="--marked") marked=true;
            else if(arg=="--tolerance") {
                if(++i>=argc) throw std::invalid_argument("Missing value for --tolerance");
                const auto text=std::filesystem::path(argv[i]).string();
                const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),tolerance);
                if(error!=std::errc{} || end!=text.data()+text.size()) throw std::invalid_argument("Invalid tolerance");
            } else files.push_back(arg);
        }
        if(files.size()<2 || files.size()>3) throw std::invalid_argument(std::string(usage));
        const auto a=Sprite::load(files[0]),b=Sprite::load(files[1]);
        Json result=compareImages(a,b,tolerance);
        result["ok"]=true;
        if(files.size()==3) {
            checkOutputPaths({files[2]},{files[0],files[1]});
            const auto image=diffImage(a,b,tolerance,!marked);
            image.save(files[2]);
            result["diff"]={{"width",image.w},{"height",image.h},{"view",marked?"marked":"panels"}};
        }
        std::cout<<result.dump()<<'\n';
        return result.at("same").get<bool>()?0:2;
    }
    std::cout<<usage;
    return argc==2 && op=="--help"?0:1;
} catch(const std::exception& e) {
    std::cerr<<Json{{"ok",false},{"error",e.what()}}.dump(-1,' ',false,Json::error_handler_t::replace)<<'\n';
    return 1;
}
