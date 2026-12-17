#pragma once
#include <pixelux/content.hpp>
#include <pixelux/diagnostics.hpp>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>

namespace px {
// Opt-in polling hot reload. Nothing is watched until a file is registered,
// and nothing happens until poll() is called, normally once per frame from
// the main thread. Each update is read as one snapshot, checked, decoded and
// only then handed to its apply handler. A rejected update leaves the last
// good value and the game state untouched and is described by diagnostics.
struct ReloadOptions {
    std::chrono::milliseconds interval{250}; // minimum time between scans in poll()
    std::chrono::milliseconds settle{150};   // a change must stay unchanged this long before it is read
    size_t maxFileBytes=64u*1024*1024;
    // Locked or still-changing files are retried this many times, one settle
    // time apart, before the update is rejected with PX1001.
    unsigned readRetries=4;
    // Set false when embedded data is already active. Record the current
    // file stamps and decode only on a later edit or an explicit reload().
    bool loadOnWatch=true;
};

enum class ReloadStatus : uint8_t {Applied,Rejected,Removed};
std::string_view reloadStatusName(ReloadStatus);
struct ReloadEvent {
    std::filesystem::path file;
    ReloadStatus status=ReloadStatus::Applied;
    uint64_t revision=0;       // revision now live, 0 while no value was ever accepted
    Diagnostics diagnostics;   // errors for a rejection, warnings for an accepted update
};

class HotReload;
// Passed to decoders. All reads come from one snapshot per attempt.
class ReloadSource {
public:
    const std::filesystem::path& path() const {return path_;}
    const std::filesystem::path& root() const {return root_;}
    std::span<const uint8_t> bytes() const;
    std::string_view text() const;
    // Reads another file, relative to the reload root, and reloads this
    // handler whenever it changes. Throws after reporting when unreadable.
    std::span<const uint8_t> read(const std::filesystem::path& file);
    // Parses the primary file. Reports and returns nullopt on failure.
    std::optional<Json> json();
    Diagnostic& report(const DiagnosticCode& code,std::string message,std::string pointer={},Json context=Json::object());
    Diagnostics& diagnostics() {return out_;}
    // Rejects the update after the decoder has reported why.
    [[noreturn]] void reject();
private:
    friend class HotReload;
    struct Snapshot {
        std::vector<uint8_t> bytes;
        std::filesystem::file_time_type stamp{};
        uintmax_t size=0;
        bool exists=false,used=false;
    };
    ReloadSource(std::filesystem::path root,std::filesystem::path file,const ReloadOptions& options):
        root_(std::move(root)),path_(std::move(file)),options_(options) {}
    void load(const std::filesystem::path& file);
    std::filesystem::path root_,path_;
    const ReloadOptions& options_;
    std::map<std::filesystem::path,Snapshot> files_;
    Diagnostics out_;
};

namespace detail {
struct ReloadRejected {};
struct ReloadFile {
    std::filesystem::path path;
    std::filesystem::file_time_type stamp{};
    uintmax_t size=0;
    uint64_t hash=0;
    bool exists=false;
};
struct ReloadEntry {
    explicit ReloadEntry(std::filesystem::path file):primary(std::move(file)) {}
    virtual ~ReloadEntry()=default;
    std::filesystem::path primary;
    std::vector<ReloadFile> files;      // stats at the last attempt, primary first
    std::vector<ReloadFile> observed;   // stats at the last scan
    std::chrono::steady_clock::time_point since{};
    bool pending=false,missing=false,failed=false;
    unsigned retries=0;
    std::atomic<uint64_t> revision{0};
    Diagnostics diagnostics;            // from the last attempt
    virtual void decode(ReloadSource&)=0;
    virtual void commit()=0;
    virtual void discard()=0;
};
template<class T> struct LiveState final : ReloadEntry {
    using ReloadEntry::ReloadEntry;
    std::function<T(ReloadSource&)> decoder;
    std::function<void(const T&)> apply;
    std::shared_ptr<const T> candidate;
    mutable std::mutex mutex;
    std::shared_ptr<const T> value;
    void decode(ReloadSource& source) override {candidate=std::make_shared<const T>(decoder(source));}
    void commit() override {
        if(apply) apply(*candidate);
        std::lock_guard lock(mutex);
        value=std::move(candidate);
    }
    void discard() override {candidate.reset();}
};
} // namespace detail

// get() and revision() may be called from any thread. The rest is for the
// thread that polls.
template<class T> class Live {
    friend class HotReload;
    std::shared_ptr<detail::LiveState<T>> state_;
    explicit Live(std::shared_ptr<detail::LiveState<T>> s):state_(std::move(s)) {}
public:
    Live()=default;
    explicit operator bool() const {return bool(state_);}
    bool ready() const {return bool(get());}
    std::shared_ptr<const T> get() const {
        if(!state_) return {};
        std::lock_guard lock(state_->mutex);
        return state_->value;
    }
    uint64_t revision() const {return state_?state_->revision.load():0;}
    // True while the newest version on disk was rejected.
    bool failed() const {return state_ && state_->failed;}
    const Diagnostics& diagnostics() const {
        static const Diagnostics none;
        return state_?state_->diagnostics:none;
    }
    std::filesystem::path file() const {return state_?state_->primary:std::filesystem::path{};}
};

class HotReload {
public:
    explicit HotReload(std::filesystem::path root=".",ReloadOptions options={});
    HotReload(const HotReload&)=delete;
    HotReload& operator=(const HotReload&)=delete;
    // Registers a handler and normally loads it once immediately. A failed first load
    // returns a handle that is not ready() and keeps watching for a fix.
    template<class T,class Decode>
    Live<T> watch(const std::filesystem::path& file,Decode&& decode,std::function<void(const T&)> apply={}) {
        auto state=std::make_shared<detail::LiveState<T>>(resolve(file));
        state->decoder=std::forward<Decode>(decode);
        state->apply=std::move(apply);
        add(state);
        return Live<T>(std::move(state));
    }
    // JSON with optional extra checks. Report through the source to reject.
    Live<Json> json(const std::filesystem::path& file,
                    std::function<void(const Json&,ReloadSource&)> validate={},
                    std::function<void(const Json&)> apply={});
    // JSON converted with from_json. Conversion errors become PX2004.
    template<class T> Live<T> data(const std::filesystem::path& file,std::function<void(const T&)> apply={}) {
        return watch<T>(file,[](ReloadSource& source) -> T {
            auto value=source.json();
            if(!value) source.reject();
            try {return value->template get<T>();}
            catch(const std::exception& e) {
                source.report(codes::JsonSchema,e.what());
                source.reject();
            }
        },std::move(apply));
    }
    Live<Sprite> sprite(const std::filesystem::path& file,std::function<void(const Sprite&)> apply={});
    Live<std::string> text(const std::filesystem::path& file,std::function<void(const std::string&)> apply={});
    // Metadata `<prefix>.json` and image `<prefix>.png` as written by PixeluxBake.
    Live<SpriteAtlas> atlas(const std::filesystem::path& prefix,std::function<void(const SpriteAtlas&)> apply={});
    // A dictionary for Localization::define, with the doctor's locale checks.
    Live<Json> locale(const std::filesystem::path& file,std::function<void(const Json&)> apply={});

    // Runs the same static checks as PixeluxDoctor on each primary file before decoding.
    void validate(std::shared_ptr<const Validator> validator) {validator_=std::move(validator);}
    // Called for every event, including the first load of each handler.
    void listen(std::function<void(const ReloadEvent&)> listener) {listener_=std::move(listener);}

    std::vector<ReloadEvent> poll();
    std::vector<ReloadEvent> poll(std::chrono::steady_clock::time_point now);
    // Visit at most 'budget' registrations, resuming at the next one on the
    // next scan. Use interval=0 when distributing checks across game ticks.
    std::vector<ReloadEvent> pollSome(size_t budget,
        std::chrono::steady_clock::time_point now=std::chrono::steady_clock::now());
    // Reads every handler again now, ignoring stamps, settle time and unchanged contents.
    std::vector<ReloadEvent> reload();
    template<class T> std::vector<ReloadEvent> reload(const Live<T>& live) {return reloadOne(live.state_);}
    template<class T> bool unwatch(const Live<T>& live) {return remove(live.state_.get());}
    size_t size() const {return entries_.size();}
    // Problems of every handler whose newest version is currently rejected.
    Diagnostics diagnostics() const;
    const std::filesystem::path& root() const {return root_;}
    const ReloadOptions& options() const {return options_;}
private:
    std::filesystem::path resolve(const std::filesystem::path&) const;
    void add(std::shared_ptr<detail::ReloadEntry>);
    bool remove(const detail::ReloadEntry*);
    std::vector<ReloadEvent> reloadOne(const std::shared_ptr<detail::ReloadEntry>&);
    std::optional<ReloadEvent> attempt(detail::ReloadEntry&,bool force,std::chrono::steady_clock::time_point now);
    void emit(std::vector<ReloadEvent>&,std::optional<ReloadEvent>);
    std::filesystem::path root_;
    ReloadOptions options_;
    std::vector<std::shared_ptr<detail::ReloadEntry>> entries_;
    std::shared_ptr<const Validator> validator_;
    std::function<void(const ReloadEvent&)> listener_;
    std::chrono::steady_clock::time_point scanned_{};
    bool scannedOnce_=false;
    size_t cursor_=0;
};
} // namespace px
