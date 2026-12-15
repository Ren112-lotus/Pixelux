#pragma once
#include <pixelux/data.hpp>
#include <pixelux/assets.hpp>

namespace px {
struct AtlasRegion {
    Rect source{};
    Point offset{};
    Size original{};
};
struct SpriteAtlas {
    Sprite image;
    std::map<std::string,AtlasRegion,std::less<>> regions;
    size_t memoryBytes() const {return image.pixels.size()*sizeof(Color);}
    void save(const std::filesystem::path& png,const std::filesystem::path& metadata) const;
    static SpriteAtlas load(const std::filesystem::path& png,const std::filesystem::path& metadata);
};
class AtlasBuilder {
public:
    void add(std::string name,Sprite image);
    SpriteAtlas pack(Size limit={2048,2048},int padding=1,bool trim=true) const;
private:
    std::map<std::string,Sprite,std::less<>> images_;
};

// Named, independently compressed entries. No extraction or runtime working-directory changes.
class AssetPack {
    struct Entry {std::vector<uint8_t> compressed;uint32_t size,crc;};
    std::map<std::string,Entry,std::less<>> files_;
public:
    void add(std::string name,std::span<const uint8_t> bytes);
    void addFile(std::string name,const std::filesystem::path& source);
    void save(const std::filesystem::path&) const;
    static AssetPack load(const std::filesystem::path&);
    std::vector<uint8_t> read(std::string_view name) const;
    std::string text(std::string_view name) const;
    Sprite sprite(std::string_view name) const;
    std::vector<std::string> keys() const;
    size_t size() const {return files_.size();}
    size_t memoryBytes() const;
};

class Localization {
    std::map<std::string,Json,std::less<>> bundles_;
    std::string language_,fallback_;
public:
    void define(std::string language,Json dictionary);
    void load(std::string language,const std::filesystem::path& file);
    void select(std::string language,std::string fallback={});
    std::string get(std::string_view key,const Json& values=Json::object()) const;
};

struct SavedGame {
    Json data;
    uint64_t revision=0;
    bool recovered=false;
};
struct SlotInfo {
    unsigned slot;
    uint64_t revision;
    bool recovered;
};
// One writer per directory. Each revision is atomically published. Retains
// the previous checkpoint chain while the current one is being written.
class SaveSlots {
public:
    explicit SaveSlots(std::filesystem::path directory,uint32_t version=1,unsigned maxDeltas=8);
    void migrate(uint32_t from,SaveFile::Migration fn);
    uint64_t save(unsigned slot,const Json& data);
    SavedGame load(unsigned slot) const;
    std::vector<SlotInfo> list() const;
private:
    std::filesystem::path directory_;
    uint32_t version_;
    unsigned limit_;
    std::map<uint32_t,SaveFile::Migration> migrations_;
};
class AutoSave {
public:
    explicit AutoSave(float interval=60);
    void dirty() {dirty_=true;}
    bool pending() const {return dirty_;}
    bool tick(float dt,const std::function<void()>& write);
    bool flush(const std::function<void()>& write);
private:
    float interval_,elapsed_=0;
    bool dirty_=false;
};
} // namespace px
