#include <pixelux/content.hpp>
#include <charconv>
#include <cmath>

namespace px {
namespace {
using Path=std::filesystem::path;
using History=std::map<uint64_t,Path,std::greater<>>;
bool numeric(std::string_view name,uint64_t& n) {
    auto end=name.data()+name.size();
    auto result=std::from_chars(name.data(),end,n);
    return result.ec==std::errc{} && result.ptr==end && std::to_string(n)==name;
}
History revisions(const Path& folder) {
    History files;
    if(std::filesystem::exists(folder)) for(auto& e:std::filesystem::directory_iterator(folder)) {
        uint64_t revision=0;
        if(e.is_regular_file() && e.path().extension()==".pxs" &&
           numeric(e.path().stem().string(),revision) && revision)
            files.emplace(revision,e.path());
    }
    return files;
}
struct Chain {
    Json data;
    uint64_t revision=0,checkpoint=0;
    uint32_t schema=0;
    unsigned depth=0;
};
Chain latest(const History& files) {
    SaveFile format(1);
    for(auto& [head,path]:files) {
        try {
            uint64_t n=head;
            std::vector<Json> deltas;
            uint32_t schema=0;
            for(;;) {
                auto row=format.load(files.at(n));
                if(row.at("id")!=n || !row.at("version").is_number_unsigned() ||
                   row.at("version")>UINT32_MAX || row.at("version")==0)
                    throw std::runtime_error("Invalid save metadata");
                auto version=row.at("version").get<uint32_t>();
                if(schema && schema!=version) throw std::runtime_error("Schema mismatch in patch");
                schema=version;
                if(row.contains("full")) {
                    Json data=std::move(row.at("full"));
                    for(auto it=deltas.rbegin();it!=deltas.rend();++it) data=data.patch(*it);
                    return {std::move(data),head,n,schema,unsigned(deltas.size())};
                }
                if(deltas.size()>=64 || !row.at("parent").is_number_unsigned() || row.at("parent")>=n)
                    throw std::runtime_error("Bad patch chain");
                deltas.push_back(std::move(row.at("patch")));
                n=row.at("parent").get<uint64_t>();
            }
        } catch(const Json::exception&) {}
          catch(const std::out_of_range&) {}
          catch(const std::runtime_error&) {}
          catch(const std::length_error&) {}
    }
    throw std::runtime_error("No valid save revision");
}
}
SaveSlots::SaveSlots(Path folder,uint32_t schema,unsigned maxDeltas)
    :directory_(std::move(folder)),version_(schema),limit_(maxDeltas) {
    if(!schema || limit_>64 || directory_.empty()) throw std::invalid_argument("Invalid save policy");
}
void SaveSlots::migrate(uint32_t from,SaveFile::Migration fn) {
    if(!from || from>=version_ || !fn) throw std::invalid_argument("Invalid migration");
    migrations_[from]=std::move(fn);
}
uint64_t SaveSlots::save(unsigned slot,const Json& data) {
    Path folder=directory_/std::to_string(slot);
    auto history=revisions(folder);
    auto last=history.empty()?Chain{}:latest(history);
    if(last.schema>version_) throw std::runtime_error("Cannot overwrite newer save schema");
    uint64_t id=history.empty()?1:history.begin()->first+1;
    if(!id) throw std::overflow_error("Save revision limit");
    Json row={{"id",id},{"version",version_}};
    if(last.schema==version_ && last.depth<limit_) {
        auto patch=Json::diff(last.data,data);
        // nlohmann compares some numerical types as equal. Preserve the exact JSON encoding.
        auto full=data.dump();
        if(patch.dump().size()+32<full.size() && last.data.patch(patch).dump()==full) {
            row["parent"]=last.revision;
            row["patch"]=std::move(patch);
        }
    }
    if(!row.contains("patch")) row["full"]=data;
    // Leave room for SaveFile's envelope inside readJson's default 64 MiB limit.
    if(row.dump(2).size()>60u*1024*1024) throw std::length_error("Save slot exceeds size limit");
    SaveFile(1).save(folder/(std::to_string(id)+".pxs"),row);
    // Never prune the last known-good chain. Ignore cleanup failures after commit.
    if(row.contains("full")) for(auto& [rev,file]:history) if(rev<last.checkpoint) {
        std::error_code ignored;
        std::filesystem::remove(file,ignored);
    }
    return id;
}
SavedGame SaveSlots::load(unsigned slot) const {
    auto history=revisions(directory_/std::to_string(slot));
    auto saved=latest(history);
    if(saved.schema>version_) throw std::runtime_error("Newer save schema");
    for(uint32_t v=saved.schema;v<version_;++v) {
        auto it=migrations_.find(v);
        if(it==migrations_.end()) throw std::runtime_error("Missing slot migration");
        it->second(saved.data);
    }
    return {std::move(saved.data),saved.revision,saved.revision!=history.begin()->first};
}
std::vector<SlotInfo> SaveSlots::list() const {
    std::vector<SlotInfo> slots;
    if(std::filesystem::exists(directory_)) for(auto& e:std::filesystem::directory_iterator(directory_)) {
        uint64_t id=0;
        if(!e.is_directory() || !numeric(e.path().filename().string(),id) || id>UINT32_MAX) continue;
        auto history=revisions(e.path());
        if(history.empty()) continue;
        try {
            auto save=latest(history);
            slots.push_back({unsigned(id),save.revision,save.revision!=history.begin()->first});
        } catch(const std::runtime_error&) { slots.push_back({unsigned(id),0,true}); }
    }
    std::sort(slots.begin(),slots.end(),[](auto a,auto b){return a.slot<b.slot;});
    return slots;
}
AutoSave::AutoSave(float interval):interval_(interval) {
    if(!std::isfinite(interval)||interval<=0) throw std::invalid_argument("Invalid autosave interval");
}
bool AutoSave::tick(float dt,const std::function<void()>& write) {
    if(!std::isfinite(dt)||dt<0) throw std::invalid_argument("Invalid autosave time");
    if(dirty_) elapsed_=std::min(interval_,elapsed_+dt);
    return elapsed_>=interval_ && flush(write);
}
bool AutoSave::flush(const std::function<void()>& write) {
    if(!dirty_) return false;
    write();
    dirty_=false;elapsed_=0;
    return true;
}
} // namespace px
