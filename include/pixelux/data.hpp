#pragma once
#include <pixelux/ecs.hpp>
#include <nlohmann/json.hpp>
#include <map>

namespace px {
using Json=nlohmann::json;
// JSON parsers can store a positive integer above INT64_MAX. Comparing it
// directly to a signed lower bound can first wrap that value to a negative.
inline bool inIntegerRange(const Json& value,int64_t low,int64_t high) {
    if(value.is_number_unsigned()) {
        const auto n=value.get<uint64_t>();
        return high>=0 && n<=uint64_t(high) && (low<=0 || n>=uint64_t(low));
    }
    if(!value.is_number_integer()) return false;
    const auto n=value.get<int64_t>();
    return n>=low && n<=high;
}
Json readJson(const std::filesystem::path& file,size_t maxBytes=64*1024*1024);
void writeJson(const std::filesystem::path& file,const Json& data);
// Check all destinations before opening or truncating any output. Empty
// optional paths are ignored. Existing aliases (including hard links) count.
void checkOutputPaths(const std::vector<std::filesystem::path>& outputs,
                      const std::vector<std::filesystem::path>& inputs={});
void to_json(Json&,const Vec2&);
void from_json(const Json&,Vec2&);
void to_json(Json&,const Transform&);
void from_json(const Json&,Transform&);

// Files have a versioned envelope and an integrity checksum. Migrations
// transform a copy, leaving the original file untouched until the next save.
class SaveFile {
public:
    using Migration=std::function<void(Json&)>;
    explicit SaveFile(uint32_t version=1);
    void migrate(uint32_t from,Migration toNext);
    Json load(const std::filesystem::path& path) const;
    void save(const std::filesystem::path& path,const Json& value) const;
private:
    uint32_t version_;
    std::map<uint32_t,Migration> migrations_;
};

// Register a stable string for each game-specific component with JSON codecs.
// Entity handles are runtime-only. Persist cross references using game IDs.
class Prefabs {
public:
    template<class T> void component(std::string key) {
        if(key.empty() || codecs_.contains(key)) throw std::invalid_argument("Invalid or duplicate component name");
        for(auto& [_,c]:codecs_) if(c.type==typeid(T)) throw std::invalid_argument("Component already registered");
        codecs_.emplace(std::move(key),Codec{
            typeid(T),
            [](World& w,Entity e,const Json& j){ w.add<T>(e,j.get<T>()); },
            [](const World& w,Entity e)->const void* { return w.find<T>(e); },
            [](const void* p)->Json { return *static_cast<const T*>(p); }
        });
    }
    Entity spawn(World&,const Json& tree,Entity parent={}) const;
    Json capture(const World&,Entity root) const;
    Json snapshot(const World&) const;
    std::unique_ptr<World> restore(const Json&) const;
private:
    struct Codec {
        std::type_index type;
        void (*decode)(World&,Entity,const Json&);
        const void* (*find)(const World&,Entity);
        Json (*encode)(const void*);
    };
    std::map<std::string,Codec> codecs_;
    Entity create(World&,const Json&,Entity parent,unsigned depth) const;
    Json encode(const World&,Entity,unsigned depth) const;
};
} // namespace px
