#include "../examples/cli_help.hpp"
// PixeluxDoctor: static checks for a game's asset folders.
// Exit codes: 0 no finding at or above --fail-on, 1 findings, 2 usage or internal error.
#include <pixelux/diagnostics.hpp>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifndef PIXELUX_VERSION
#define PIXELUX_VERSION "unknown"
#endif

namespace {
using Path=std::filesystem::path;
constexpr std::string_view schema="pixelux.doctor/1";

std::string utf8(const Path& p) {
    auto bytes=p.generic_u8string();
    return {reinterpret_cast<const char*>(bytes.data()),bytes.size()};
}
struct Usage : std::runtime_error {using std::runtime_error::runtime_error;};

void help(std::ostream& out) {
    out<<"PixeluxDoctor " PIXELUX_VERSION " - check game assets without starting the game\n\n"
         "usage: PixeluxDoctor [options] <file-or-folder>...\n\n"
         "  --format text|json     output format (default text)\n"
         "  --json                 same as --format json\n"
         "  --output <file>        write the report to a file instead of standard output\n"
         "  --fail-on error|warning|info\n"
         "                         lowest severity that gives exit code 1 (default error)\n"
         "  --werror               same as --fail-on warning\n"
         "  --kind <glob>=<kind>   force a kind: json png text atlas locale save pack skip auto\n"
         "  --ignore <glob>        skip matching files and folders\n"
         "  --max-bytes <n>        largest JSON, text or PNG file (default 67108864)\n"
         "  --max-image <n>        largest PNG width or height (default 16384)\n"
         "  --no-references        do not check file names inside JSON\n"
         "  --hidden               include files and folders starting with '.'\n"
         "  --quiet                text output: hide info findings and the summary when clean\n"
         "  --codes                list every diagnostic code and exit\n"
         "  --version, --help, --help-json\n\n"
         "exit codes: 0 passed, 1 findings at or above --fail-on, 2 usage or internal error\n";
}
template<class T> T number(std::string_view option,std::string_view text) {
    T value{};
    auto [ptr,ec]=std::from_chars(text.data(),text.data()+text.size(),value);
    if(ec!=std::errc{} || ptr!=text.data()+text.size() || value==0)
        throw Usage(std::string(option)+" expects a positive integer");
    return value;
}
px::Json codesJson() {
    px::Json rows=px::Json::array();
    for(auto& c:px::diagnosticCatalog())
        rows.push_back({{"code",c.id},{"severity",px::severityName(c.severity)},{"summary",c.summary}});
    return rows;
}

int run(const std::vector<std::string>& args) {
    px::ValidationOptions options;
    std::vector<std::pair<std::string,px::AssetKind>> kinds;
    std::vector<std::string> ignores;
    std::vector<Path> inputs;
    std::string format="text";
    std::optional<Path> output;
    px::Severity failOn=px::Severity::Error;
    bool quiet=false,listCodes=false,options_done=false;
    for(size_t i=0;i<args.size();++i) {
        std::string_view a=args[i];
        auto value=[&]() -> std::string {
            if(i+1>=args.size()) throw Usage(std::string(a)+" needs a value");
            return args[++i];
        };
        if(options_done || a.empty() || a[0]!='-' || a=="-") {inputs.push_back(Path(std::u8string(a.begin(),a.end())));continue;}
        if(a=="--") options_done=true;
        else if(a=="--help" || a=="-h") {help(std::cout);return 0;}
        else if(a=="--help-json") {
            std::ostringstream usage;
            help(usage);
            auto info=px::cli::describe(usage.str());
            info["schema"]=schema;
            info["exit"]={{"success",0},{"findings",1},{"error",2}};
            std::cout<<info.dump()<<'\n';
            return 0;
        }
        else if(a=="--version") {std::cout<<"PixeluxDoctor " PIXELUX_VERSION "\n";return 0;}
        else if(a=="--codes") listCodes=true;
        else if(a=="--json") format="json";
        else if(a=="--format") {
            format=value();
            if(format!="text" && format!="json") throw Usage("--format must be text or json");
        }
        else if(a=="--output" || a=="-o") {auto v=value();output=Path(std::u8string(v.begin(),v.end()));}
        else if(a=="--fail-on") {
            auto s=px::parseSeverity(value());
            if(!s) throw Usage("--fail-on must be error, warning or info");
            failOn=*s;
        }
        else if(a=="--werror") failOn=px::Severity::Warning;
        else if(a=="--kind") {
            auto rule=value();
            auto eq=rule.rfind('=');
            auto kind=eq==std::string::npos?std::nullopt:px::parseAssetKind(std::string_view(rule).substr(eq+1));
            if(!kind || eq==0) throw Usage("--kind expects <glob>=<kind>, for example 'data/lang/*.json=locale'");
            kinds.emplace_back(rule.substr(0,eq),*kind);
        }
        else if(a=="--ignore") ignores.push_back(value());
        else if(a=="--max-bytes") options.maxFileBytes=number<size_t>(a,value());
        else if(a=="--max-image") options.maxImageSide=number<uint32_t>(a,value());
        else if(a=="--no-references") options.checkReferences=false;
        else if(a=="--hidden") options.includeHidden=true;
        else if(a=="--quiet" || a=="-q") quiet=true;
        else throw Usage("Unknown option "+std::string(a));
    }
    std::ostringstream report;
    int status=0;
    if(listCodes) {
        if(format=="json") report<<px::Json{{"schema",schema},{"codes",codesJson()}}.dump(2)<<'\n';
        else for(auto& c:px::diagnosticCatalog())
            report<<c.id<<"  "<<px::severityName(c.severity)<<std::string(8-px::severityName(c.severity).size(),' ')<<c.summary<<'\n';
    } else {
        if(inputs.empty()) throw Usage("No input files or folders");
        px::Validator validator(options);
        for(auto& [glob,kind]:kinds) validator.kind(glob,kind);
        for(auto& glob:ignores) validator.ignore(glob);
        auto result=validator.run(inputs);
        auto& d=result.diagnostics;
        bool failed=d.failed(failOn);
        if(format=="json") {
            px::Json in=px::Json::array();
            for(auto& p:inputs) in.push_back(utf8(p));
            px::Json doc{
                {"schema",schema},{"tool","PixeluxDoctor"},{"version",PIXELUX_VERSION},{"inputs",in},
                {"summary",{{"files",result.files},{"skipped",result.skipped},{"errors",d.count(px::Severity::Error)},
                            {"warnings",d.count(px::Severity::Warning)},{"info",d.count(px::Severity::Info)},
                            {"failOn",px::severityName(failOn)},{"passed",!failed}}},
                {"diagnostics",d.json()}};
            report<<doc.dump(2,' ',false,px::Json::error_handler_t::replace)<<'\n';
        } else {
            for(auto& item:d) if(!quiet || item.severity!=px::Severity::Info) report<<px::formatDiagnostic(item)<<'\n';
            if(!quiet || !d.empty()) {
                auto plural=[](size_t n,const char* word){return std::to_string(n)+" "+word+(n==1?"":"s");};
                report<<(failed?"FAILED":"passed")<<": "<<plural(result.files,"file")<<" checked, "
                      <<result.skipped<<" skipped, "<<plural(d.count(px::Severity::Error),"error")<<", "
                      <<plural(d.count(px::Severity::Warning),"warning")<<", "<<d.count(px::Severity::Info)<<" info\n";
            }
        }
        status=failed?1:0;
    }
    if(output) {
        px::checkOutputPaths({*output},inputs);
        if(!output->parent_path().empty()) std::filesystem::create_directories(output->parent_path());
        std::ofstream file(*output,std::ios::binary);
        file<<report.str();
        if(!file) throw std::runtime_error("Cannot write "+utf8(*output));
    } else std::cout<<report.str()<<std::flush;
    return status;
}
} // namespace

#ifdef _WIN32
int wmain(int argc,wchar_t** argv)
#else
int main(int argc,char** argv)
#endif
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    try {
        std::vector<std::string> args;
        for(int i=1;i<argc;++i) {
            auto bytes=Path(argv[i]).u8string();
            args.emplace_back(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        }
        return run(args);
    } catch(const Usage& e) {
        std::cerr<<"PixeluxDoctor: "<<e.what()<<"\nTry PixeluxDoctor --help\n";
        return 2;
    } catch(const std::exception& e) {
        std::cerr<<"PixeluxDoctor: "<<e.what()<<'\n';
        return 2;
    }
}
