#include <pixelux/reload.hpp>
#include <algorithm>
#include <fstream>

namespace px {
namespace {
using Path=std::filesystem::path;
using Clock=std::chrono::steady_clock;

struct Unstable {};
uint64_t fnv(std::span<const uint8_t> bytes) {
    uint64_t h=14695981039346656037ull;
    for(auto b:bytes) {h^=b;h*=1099511628211ull;}
    return h;
}
detail::ReloadFile stat(const Path& file) {
    detail::ReloadFile f{file};
    std::error_code ec;
    auto stamp=std::filesystem::last_write_time(file,ec);
    if(ec) return f;
    auto size=std::filesystem::file_size(file,ec);
    if(ec) return f;
    f.stamp=stamp;f.size=size;f.exists=true;
    return f;
}
bool same(const detail::ReloadFile& a,const detail::ReloadFile& b) {
    return a.path==b.path && a.exists==b.exists && (!a.exists || (a.stamp==b.stamp && a.size==b.size));
}
Path shown(const Path& file,const Path& root) {
    auto rel=file.lexically_relative(root);
    if(rel.empty() || *rel.begin()=="..") return file;
    return rel;
}
} // namespace

std::string_view reloadStatusName(ReloadStatus s) {
    switch(s) {
    case ReloadStatus::Applied: return "applied";
    case ReloadStatus::Rejected: return "rejected";
    case ReloadStatus::Removed: return "removed";
    }
    return "applied";
}

void ReloadSource::load(const Path& file) {
    Snapshot snap;
    auto before=stat(file);
    snap.exists=before.exists;
    snap.stamp=before.stamp;
    snap.size=before.size;
    if(before.exists && before.size<=options_.maxFileBytes) {
        std::ifstream input(file,std::ios::binary);
        snap.bytes.resize(size_t(before.size));
        // A file that is locked by an editor or rewritten during the read is
        // retried after the settle time. HotReload reports it if this persists.
        if(!input || (before.size && !input.read(reinterpret_cast<char*>(snap.bytes.data()),std::streamsize(before.size))))
            throw Unstable{};
        if(input.peek()!=std::char_traits<char>::eof() || !same(before,stat(file))) throw Unstable{};
    }
    files_[file]=std::move(snap);
}
std::span<const uint8_t> ReloadSource::bytes() const {
    auto it=files_.find(path_);
    if(it==files_.end()) return {};
    return it->second.bytes;
}
std::string_view ReloadSource::text() const {
    auto b=bytes();
    return {reinterpret_cast<const char*>(b.data()),b.size()};
}
std::span<const uint8_t> ReloadSource::read(const Path& file) {
    auto full=file.is_absolute()?file.lexically_normal():(root_/file).lexically_normal();
    auto it=files_.find(full);
    if(it==files_.end()) {
        load(full);
        it=files_.find(full);
    }
    auto& snap=it->second;
    snap.used=true;
    auto name=shown(full,root_);
    if(!snap.exists) {
        out_.report(codes::ReadFailed,name,"Dependency does not exist");
        reject();
    }
    if(snap.size>options_.maxFileBytes) {
        out_.report(codes::TooLarge,name,"File is "+std::to_string(snap.size)+" bytes, limit is "+
                    std::to_string(options_.maxFileBytes),{{"bytes",snap.size},{"limit",options_.maxFileBytes}});
        reject();
    }
    if(snap.bytes.size()!=snap.size) {
        out_.report(codes::ReadFailed,name,"Dependency cannot be read");
        reject();
    }
    return snap.bytes;
}
std::optional<Json> ReloadSource::json() {
    return parseJson(text(),shown(path_,root_),out_);
}
Diagnostic& ReloadSource::report(const DiagnosticCode& code,std::string message,std::string pointer,Json context) {
    auto& d=out_.report(code,shown(path_,root_),std::move(message),std::move(context));
    d.pointer=std::move(pointer);
    return d;
}
void ReloadSource::reject() {throw detail::ReloadRejected{};}

HotReload::HotReload(Path root,ReloadOptions options):
    root_(std::filesystem::absolute(root).lexically_normal()),options_(options) {
    if(options_.interval.count()<0 || options_.settle.count()<0) throw std::invalid_argument("Negative reload timing");
}
Path HotReload::resolve(const Path& file) const {
    if(file.empty()) throw std::invalid_argument("Empty reload path");
    return file.is_absolute()?file.lexically_normal():(root_/file).lexically_normal();
}
void HotReload::add(std::shared_ptr<detail::ReloadEntry> entry) {
    entries_.push_back(entry);
    if(!options_.loadOnWatch) {
        entry->observed.push_back(stat(entry->primary));
        return;
    }
    std::vector<ReloadEvent> events;
    auto now=Clock::now();
    auto event=attempt(*entry,true,now);
    if(!event && entry->files.empty()) {
        // The file was being written. The next poll after the settle time retries.
        entry->files.push_back(stat(entry->primary));
        entry->observed=entry->files;
        entry->pending=true;
        entry->since=now;
    }
    emit(events,std::move(event));
}
bool HotReload::remove(const detail::ReloadEntry* entry) {
    return std::erase_if(entries_,[entry](auto& e){return e.get()==entry;})>0;
}
void HotReload::emit(std::vector<ReloadEvent>& events,std::optional<ReloadEvent> event) {
    if(!event) return;
    events.push_back(std::move(*event));
    if(listener_) listener_(events.back());
}
std::optional<ReloadEvent> HotReload::attempt(detail::ReloadEntry& entry,bool force,Clock::time_point now) {
    ReloadSource source(root_,entry.primary,options_);
    auto name=shown(entry.primary,root_);
    auto finish=[&](bool accepted) {
        std::vector<detail::ReloadFile> files;
        auto record=[&](const Path& p,const ReloadSource::Snapshot& s) {
            detail::ReloadFile f{p,s.stamp,s.size,fnv(s.bytes),s.exists};
            files.push_back(std::move(f));
        };
        if(auto it=source.files_.find(entry.primary);it!=source.files_.end()) record(it->first,it->second);
        for(auto& [p,s]:source.files_) if(p!=entry.primary) record(p,s);
        // A rejected update keeps watching what the last good version needed.
        if(!accepted) for(auto& old:entry.files)
            if(std::none_of(files.begin(),files.end(),[&](auto& f){return f.path==old.path;})) files.push_back(old);
        entry.files=std::move(files);
        entry.observed=entry.files;
        entry.pending=false;
        entry.retries=0;
    };
    auto unstable=[&]() -> std::optional<ReloadEvent> {
        if(++entry.retries<=options_.readRetries) {
            entry.pending=true;
            entry.since=now;
            return std::nullopt;
        }
        // Give up until the files change again. Hash 0 forces a fresh decode then.
        entry.retries=0;
        std::vector<detail::ReloadFile> files{stat(entry.primary)};
        for(auto& f:entry.files) if(f.path!=entry.primary) files.push_back(stat(f.path));
        entry.files=files;
        entry.observed=std::move(files);
        entry.pending=false;
        entry.failed=true;
        ReloadEvent event{entry.primary,ReloadStatus::Rejected,entry.revision.load(),{}};
        event.diagnostics.report(codes::ReadFailed,name,"File stayed locked or kept changing while it was read");
        entry.diagnostics=event.diagnostics;
        return event;
    };
    try {
        source.load(entry.primary);
        // A new primary file can drop dependencies, including a missing or
        // locked one. Only pre-read old dependencies for the no-change check.
        const auto& first=source.files_.at(entry.primary);
        if(!force && !entry.files.empty() && first.exists && fnv(first.bytes)==entry.files.front().hash)
            for(auto& f:entry.files) if(f.path!=entry.primary) source.load(f.path);
    } catch(const Unstable&) {
        return unstable();
    }
    auto& primary=source.files_.at(entry.primary);
    ReloadEvent event{entry.primary,ReloadStatus::Rejected,entry.revision.load(),{}};
    if(!primary.exists) {
        bool already=entry.missing;
        entry.missing=true;
        entry.failed=true;
        finish(false);
        if(already && !force) return std::nullopt;
        if(entry.revision.load()) {
            event.status=ReloadStatus::Removed;
            event.diagnostics.report(codes::ReloadRemoved,name,"File was removed; keeping revision "+
                                     std::to_string(entry.revision.load()));
        } else {
            event.diagnostics.report(codes::ReadFailed,name,"File does not exist");
        }
        entry.diagnostics=event.diagnostics;
        return event;
    }
    entry.missing=false;
    if(!force && !entry.files.empty()) {
        // Touched but identical files are not decoded or reported again.
        bool unchanged=std::all_of(entry.files.begin(),entry.files.end(),[&](auto& f){
            auto it=source.files_.find(f.path);
            return it!=source.files_.end() && it->second.exists==f.exists && it->second.size==f.size &&
                   fnv(it->second.bytes)==f.hash;
        });
        if(unchanged) {finish(!entry.failed);return std::nullopt;}
    }
    auto& out=source.out_;
    if(primary.size>options_.maxFileBytes)
        out.report(codes::TooLarge,name,"File is "+std::to_string(primary.size)+" bytes, limit is "+
                   std::to_string(options_.maxFileBytes),{{"bytes",primary.size},{"limit",options_.maxFileBytes}});
    else if(primary.bytes.size()!=primary.size)
        out.report(codes::ReadFailed,name,"File cannot be read");
    else if(validator_)
        validator_->check(entry.primary,root_,primary.bytes,out);
    bool decoded=false;
    if(!out.failed()) {
        try {
            entry.decode(source);
            decoded=true;
        } catch(const Unstable&) {
            entry.discard();
            return unstable();
        } catch(const detail::ReloadRejected&) {
        } catch(const std::exception& e) {
            out.report(codes::ReloadDecode,name,e.what());
        } catch(...) {
            out.report(codes::ReloadDecode,name,"Decoder threw a non-standard exception");
        }
        if(decoded && out.failed()) decoded=false;
        if(!decoded && !out.failed()) out.report(codes::ReloadDecode,name,"Decoder rejected the update");
    }
    if(decoded) {
        try {
            entry.commit();
        } catch(const std::exception& e) {
            decoded=false;
            out.report(codes::ReloadApply,name,e.what());
        } catch(...) {
            decoded=false;
            out.report(codes::ReloadApply,name,"Apply handler threw a non-standard exception");
        }
    }
    if(!decoded) entry.discard();
    else std::erase_if(source.files_,[&](const auto& item) {
        return item.first!=entry.primary && !item.second.used;
    });
    finish(decoded);
    entry.failed=!decoded;
    if(decoded) {
        ++entry.revision;
        event.status=ReloadStatus::Applied;
    }
    event.revision=entry.revision.load();
    out.sort();
    event.diagnostics=out;
    entry.diagnostics=out;
    return event;
}
std::vector<ReloadEvent> HotReload::poll() {return poll(Clock::now());}
std::vector<ReloadEvent> HotReload::poll(Clock::time_point now) {
    return pollSome(entries_.size(),now);
}
std::vector<ReloadEvent> HotReload::pollSome(size_t budget,Clock::time_point now) {
    std::vector<ReloadEvent> events;
    if(!budget || entries_.empty()) return events;
    if(scannedOnce_ && now-scanned_<options_.interval) return events;
    scanned_=now;scannedOnce_=true;
    // A listener can register or remove files. Snapshot only this batch.
    std::vector<std::shared_ptr<detail::ReloadEntry>> entries;
    budget=std::min(budget,entries_.size());
    entries.reserve(budget);
    for(size_t i=0;i<budget;++i) {
        if(cursor_>=entries_.size()) cursor_=0;
        entries.push_back(entries_[cursor_++]);
    }
    for(auto& entry:entries) {
        std::vector<detail::ReloadFile> current;
        for(auto& f:entry->observed) current.push_back(stat(f.path));
        bool differs=current.size()!=entry->observed.size() ||
            !std::equal(current.begin(),current.end(),entry->observed.begin(),same);
        if(differs) {
            entry->observed=std::move(current);
            entry->pending=true;
            entry->since=now;
        }
        if(entry->pending && now-entry->since>=options_.settle) emit(events,attempt(*entry,false,now));
    }
    return events;
}
std::vector<ReloadEvent> HotReload::reload() {
    std::vector<ReloadEvent> events;
    auto entries=entries_;
    auto now=Clock::now();
    for(auto& entry:entries) emit(events,attempt(*entry,true,now));
    return events;
}
std::vector<ReloadEvent> HotReload::reloadOne(const std::shared_ptr<detail::ReloadEntry>& entry) {
    std::vector<ReloadEvent> events;
    if(!entry) throw std::logic_error("Empty live handle");
    if(std::find(entries_.begin(),entries_.end(),entry)==entries_.end()) throw std::logic_error("Handle is not watched");
    emit(events,attempt(*entry,true,Clock::now()));
    return events;
}
Diagnostics HotReload::diagnostics() const {
    Diagnostics out;
    for(auto& e:entries_) if(e->failed || e->missing) out.append(e->diagnostics);
    out.sort();
    return out;
}

Live<Json> HotReload::json(const Path& file,std::function<void(const Json&,ReloadSource&)> validate,
                           std::function<void(const Json&)> apply) {
    return watch<Json>(file,[validate=std::move(validate)](ReloadSource& source) -> Json {
        auto value=source.json();
        if(!value) source.reject();
        if(validate) validate(*value,source);
        return std::move(*value);
    },std::move(apply));
}
Live<Sprite> HotReload::sprite(const Path& file,std::function<void(const Sprite&)> apply) {
    return watch<Sprite>(file,[this](ReloadSource& source) -> Sprite {
        auto limits=validator_?validator_->options():ValidationOptions{};
        auto image=decodePng(source.bytes(),shown(source.path(),root_),source.diagnostics(),limits);
        if(!image) source.reject();
        return std::move(*image);
    },std::move(apply));
}
Live<std::string> HotReload::text(const Path& file,std::function<void(const std::string&)> apply) {
    return watch<std::string>(file,[](ReloadSource& source) -> std::string {
        size_t at=0;
        if(!validUtf8(source.text(),&at)) {
            source.report(codes::InvalidUtf8,"Invalid UTF-8 at byte "+std::to_string(at),{},{{"offset",at}});
            source.reject();
        }
        return std::string(source.text());
    },std::move(apply));
}
Live<SpriteAtlas> HotReload::atlas(const Path& prefix,std::function<void(const SpriteAtlas&)> apply) {
    auto metadata=prefix;metadata+=".json";
    auto png=resolve(prefix);png+=".png";
    return watch<SpriteAtlas>(metadata,[this,png](ReloadSource& source) -> SpriteAtlas {
        auto rows=source.json();
        if(!rows) source.reject();
        auto bytes=source.read(png);
        auto limits=validator_?validator_->options():ValidationOptions{};
        auto image=decodePng(bytes,shown(png,root_),source.diagnostics(),limits);
        if(!image) source.reject();
        if(!validResolution({image->w,image->h})) {
            source.diagnostics().report(codes::PngDimensions,shown(png,root_),"Atlas images are limited to 4096 x 4096",
                                        {{"width",image->w},{"height",image->h}});
            source.reject();
        }
        validateAtlas(*rows,{image->w,image->h},shown(source.path(),root_),source.diagnostics());
        if(source.diagnostics().failed()) source.reject();
        SpriteAtlas result;
        result.image=std::move(*image);
        for(auto& [name,row]:rows->items()) {
            auto [x,y,w,h,dx,dy,ow,oh]=row.get<std::array<int,8>>();
            result.regions[name]={{x,y,w,h},{dx,dy},{ow,oh}};
        }
        return result;
    },std::move(apply));
}
Live<Json> HotReload::locale(const Path& file,std::function<void(const Json&)> apply) {
    return json(file,[](const Json& value,ReloadSource& source) {
        validateLocalization(value,shown(source.path(),source.root()),source.diagnostics());
    },std::move(apply));
}
} // namespace px
