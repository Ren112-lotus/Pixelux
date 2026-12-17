#include <pixelux/data.hpp>
#include <atomic>
#include <chrono>
#include <fstream>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace px {
namespace {
void validateSave(const Json& value,unsigned depth) {
    if(depth>256) throw std::length_error("Save nesting exceeds the reader limit");
    if(value.is_discarded() || value.is_binary() ||
       (value.is_number_float() && !std::isfinite(value.get<double>())))
        throw std::invalid_argument("Save data must round-trip as JSON");
    if(value.is_structured()) for(const auto& child:value) validateSave(child,depth+1);
}
uint32_t checksum(std::string_view bytes) {
    uint32_t crc=0xffffffffu;
    for(unsigned char c:bytes) {
        crc^=c;
        for(int i=0;i<8;++i) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));
    }
    return ~crc;
}
}
void checkOutputPaths(const std::vector<std::filesystem::path>& outputs,
                      const std::vector<std::filesystem::path>& inputs) {
    namespace fs=std::filesystem;
    std::vector<fs::path> paths;
    auto canonical=[](const fs::path& p) {return fs::weakly_canonical(fs::absolute(p));};
    for(const auto& p:inputs) if(!p.empty()) paths.push_back(canonical(p));
    for(const auto& p:outputs) if(!p.empty()) {
        const auto path=canonical(p);
        for(const auto& old:paths) {
            bool same=path==old;
#ifdef _WIN32
            same=same || CompareStringOrdinal(path.c_str(),-1,old.c_str(),-1,TRUE)==CSTR_EQUAL;
#endif
            if(same || (fs::exists(path) && fs::exists(old) && fs::equivalent(path,old)))
                throw std::invalid_argument("Output path conflicts with another file: "+p.string());
        }
        paths.push_back(path);
    }
}
Json readJson(const std::filesystem::path& file,size_t maxBytes) {
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    if(!f) throw std::runtime_error("Cannot open JSON file");
    auto size=f.tellg();
    if(size<0 || uint64_t(size)>maxBytes) throw std::length_error("Invalid JSON file size");
    std::string text(size_t(size),'\0');
    f.seekg(0);
    if(!f.read(text.data(),std::streamsize(text.size()))) throw std::runtime_error("Cannot read JSON file");
    return Json::parse(text,[](int depth,Json::parse_event_t,Json&) {
        if(depth>256) throw std::length_error("JSON nesting exceeds 256 levels");
        return true;
    });
}
static void writeChecked(const std::filesystem::path& file,const Json& data,size_t limit) {
    if(file.empty() || file.filename().empty()) throw std::invalid_argument("Empty save path");
    auto contents=data.dump(2);
    if(contents.size()>limit) throw std::length_error("Serialized JSON exceeds read limit");
    if(!file.parent_path().empty()) std::filesystem::create_directories(file.parent_path());
    static std::atomic_uint64_t serial{0};
    auto tmp=file;
    tmp+=".tmp-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
         +"-"+std::to_string(++serial);
    try {
        std::ofstream out;
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out.open(tmp,std::ios::binary);
        out.write(contents.data(),std::streamsize(contents.size()));
        out.close();
#ifdef _WIN32
        if(!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::system_error(int(GetLastError()),std::system_category(),"Saving JSON");
#else
        std::filesystem::rename(tmp,file);
#endif
    } catch(...) {
        std::error_code ignored;
        std::filesystem::remove(tmp,ignored);
        throw;
    }
}
void writeJson(const std::filesystem::path& file,const Json& data) {
    writeChecked(file,data,std::numeric_limits<size_t>::max());
}
void to_json(Json& j,const Vec2& v) { j=Json::array({v.x,v.y}); }
void from_json(const Json& j,Vec2& v) {
    if(!j.is_array() || j.size()!=2) throw std::invalid_argument("Expected [x,y]");
    v={j.at(0).get<float>(),j.at(1).get<float>()};
    if(!std::isfinite(v.x)||!std::isfinite(v.y)) throw std::invalid_argument("Invalid vector");
}
void to_json(Json& j,const Transform& t) {
    j={{"position",t.position},{"rotation",t.rotation},{"scale",t.scale}};
}
void from_json(const Json& j,Transform& t) {
    t={j.value("position",Vec2{}),j.value("rotation",0.f),j.value("scale",Vec2{1,1})};
    if(!std::isfinite(t.rotation)) throw std::invalid_argument("Invalid rotation");
}
SaveFile::SaveFile(uint32_t v):version_(v) {
    if(!v) throw std::invalid_argument("Save version must be positive");
}
void SaveFile::migrate(uint32_t from,Migration next) {
    if(!from || from>=version_ || !next) throw std::invalid_argument("Invalid migration");
    migrations_[from]=std::move(next);
}
void SaveFile::save(const std::filesystem::path& path,const Json& value) const {
    validateSave(value,1);
    Json packet={{"version",version_},{"data",value}};
    auto bytes=packet.dump();
    packet["crc32"]=checksum(bytes);
    writeChecked(path,packet,64u*1024*1024);
}
Json SaveFile::load(const std::filesystem::path& path) const {
    auto packet=readJson(path);
    auto crc=packet.at("crc32");
    packet.erase("crc32");
    if(crc!=checksum(packet.dump())) throw std::runtime_error("Save checksum mismatch");
    auto v=packet.at("version").get<uint64_t>();
    if(!v || v>version_) throw std::runtime_error("Unsupported save format");
    Json data=std::move(packet.at("data"));
    for(;v<version_;++v) {
        auto it=migrations_.find(uint32_t(v));
        if(it==migrations_.end()) throw std::runtime_error("Missing save migration");
        it->second(data);
    }
    return data;
}

Entity Prefabs::create(World& w,const Json& tree,Entity parent,unsigned depth) const {
    if(!tree.is_object() || depth>=96) throw std::invalid_argument("Invalid prefab hierarchy");
    auto root=w.create(tree.value("name",""),tree.value("transform",Transform{}),parent);
    try {
        if(tree.contains("components")) {
            auto& list=tree.at("components");
            if(!list.is_object()) throw std::invalid_argument("Expected components object");
            for(auto& [name,value]:list.items()) {
                auto it=codecs_.find(name);
                if(it==codecs_.end()) throw std::invalid_argument("Unknown component: "+name);
                it->second.decode(w,root,value);
            }
        }
        if(tree.contains("children")) {
            auto& children=tree.at("children");
            if(!children.is_array()) throw std::invalid_argument("Expected children array");
            for(auto& child:children) create(w,child,root,depth+1);
        }
    } catch(...) { w.destroy(root); throw; }
    return root;
}
Entity Prefabs::spawn(World& w,const Json& tree,Entity parent) const { return create(w,tree,parent,0); }
Json Prefabs::encode(const World& w,Entity root,unsigned depth) const {
    if(depth>=96) throw std::length_error("Prefab depth exceeds 96");
    Json result={{"name",w.name(root)},{"transform",w.get<Transform>(root)}};
    for(auto& [name,c]:codecs_) if(auto* value=c.find(w,root))
        result["components"][name]=c.encode(value);
    for(auto child:w.children(root)) result["children"].push_back(encode(w,child,depth+1));
    return result;
}
Json Prefabs::capture(const World& w,Entity root) const { return encode(w,root,0); }
Json Prefabs::snapshot(const World& w) const {
    Json result=Json::array();
    for(auto root:w.roots()) result.push_back(capture(w,root));
    return result;
}
std::unique_ptr<World> Prefabs::restore(const Json& roots) const {
    if(!roots.is_array()) throw std::invalid_argument("Expected world array");
    auto w=std::make_unique<World>();
    for(auto& tree:roots) spawn(*w,tree);
    return w;
}
} // namespace px
