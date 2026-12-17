#include <pixelux/observation.hpp>
#include <pixelux/physics.hpp>
#include "json_line.hpp"
#include <charconv>
#include <fstream>
#include <optional>
#include <set>

namespace px {
namespace {
namespace fs=std::filesystem;
void checkValue(const Json& v) {
    if(v.is_number_float() && !std::isfinite(v.get<double>()))
        throw std::domain_error("Non-finite observation");
    if(v.is_binary() || v.is_discarded()) throw std::invalid_argument("Expected JSON observation");
    if(v.is_structured()) for(const auto& child:v) checkValue(child);
}
std::string hex(uint64_t bits) {
    std::string result(16,'0');
    for(unsigned i=0;i<16;++i) result[15-i]="0123456789abcdef"[(bits>>(4*i))&15];
    return result;
}
struct Checkpoint {
    uint64_t tick;
    HashParts parts;
};
class Reader {
    std::ifstream input_;
    std::string line_;
    size_t number_=0;
    std::optional<uint64_t> last_;
public:
    explicit Reader(const fs::path& file):input_(file,std::ios::binary) {
        if(!input_) throw std::runtime_error("Cannot open replay hashes");
    }
    std::optional<Checkpoint> next() {
        while(detail::readLine(input_,line_,4*1024*1024)) {
            ++number_;
            if(line_.find_first_not_of(" \t\r")==std::string::npos) continue;
            try {
                const auto row=detail::parseObject(line_);
                if(!row.at("t").is_number_unsigned() || row.size()<2)
                    throw std::invalid_argument("Expected t and at least one hash");
                Checkpoint sample{row.at("t").get<uint64_t>(),{}};
                if(last_ && sample.tick<=*last_) throw std::invalid_argument("Ticks must strictly increase");
                for(const auto& [name,value]:row.items()) {
                    if(name=="t") continue;
                    const auto& s=value.get_ref<const std::string&>();
                    uint64_t bits=0;
                    const auto [end,error]=std::from_chars(s.data(),s.data()+s.size(),bits,16);
                    if(name.empty() || s.size()!=16 || error!=std::errc{} || end!=s.data()+s.size())
                        throw std::invalid_argument("Expected a named 16-digit hash");
                    sample.parts.emplace(name,bits);
                }
                last_=sample.tick;
                return sample;
            } catch(const std::exception& e) {
                throw std::invalid_argument("Hash line "+std::to_string(number_)+": "+e.what());
            }
        }
        if(!last_) throw std::invalid_argument("Empty replay hashes");
        input_.close();
        return {};
    }
};
} // namespace

struct ReplayVerifier::Impl {
    Reader reference_;
    std::optional<Checkpoint> row_;
    uint64_t compared_=0;
    uint64_t missing_=0,lastMissing_=0;
    std::optional<uint64_t> previous_;
    bool finished_=false;
    Json first_;
    void missing(uint64_t tick,const char* reason) {
        if(std::string_view(reason)=="missing") {++missing_;lastMissing_=tick;}
        if(first_.is_null()) first_={{"tick",tick},{"reason",reason},{"parts",Json::array()}};
    }
    explicit Impl(const fs::path& file):reference_(file),row_(reference_.next()) {}
    void compare(uint64_t tick,const HashParts& parts) {
        if(finished_) throw std::logic_error("Verification is closed");
        if(previous_ && *previous_>=tick) throw std::invalid_argument("Ticks must strictly increase");
        previous_=tick;
        while(row_ && row_->tick<tick) {
            missing(row_->tick,"missing");
            row_=reference_.next();
        }
        if(!row_ || row_->tick>tick) {missing(tick,"extra");return;}
        ++compared_;
        if(first_.is_null() && row_->parts!=parts) {
            std::set<std::string> names;
            for(const auto& [name,value]:row_->parts)
                if(!parts.contains(name) || parts.at(name)!=value) names.insert(name);
            for(const auto& [name,_]:parts) if(!row_->parts.contains(name)) names.insert(name);
            first_={{"tick",tick},{"reason","mismatch"},{"parts",names},
                    {"expected",hashStrings(row_->parts)},{"actual",hashStrings(parts)}};
        }
        row_=reference_.next();
    }
    Json finish() {
        while(row_) {
            missing(row_->tick,"missing");
            row_=reference_.next();
        }
        finished_=true;
        Json result=first_.is_null()?Json::object():first_;
        result["ok"]=first_.is_null();
        result["compared"]=compared_;
        if(missing_) {
            result["missing"]=missing_;
            result["lastMissingTick"]=lastMissing_;
        }
        return result;
    }
};
ReplayVerifier::ReplayVerifier(const fs::path& path):p_(std::make_unique<Impl>(path)) {}
ReplayVerifier::~ReplayVerifier()=default;
std::optional<uint64_t> ReplayVerifier::nextTick() const {
    if(!p_->row_) return {};
    return p_->row_->tick;
}
void ReplayVerifier::compare(uint64_t tick,const HashParts& parts) {p_->compare(tick,parts);}
bool ReplayVerifier::ok() const {return p_->first_.is_null() && !p_->row_;}
Json ReplayVerifier::finish() {return p_->finish();}

namespace {
void open(std::ofstream& out,const fs::path& path) {
    if(path.empty()) return;
    if(path.has_parent_path()) fs::create_directories(path.parent_path());
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(path,std::ios::binary|std::ios::trunc);
}
} // namespace

Json observeWorld(const World& world) {
    std::vector<Entity> entities;
    world.each<Transform>([&](Entity e,const Transform&){entities.push_back(e);});
    std::sort(entities.begin(),entities.end(),[](Entity a,Entity b){return a.index<b.index;});
    Json result=Json::array();
    for(auto e:entities) {
        const auto parent=world.parent(e);
        result.push_back({{"id",e.localId()},{"name",world.name(e)},
                          {"parent",parent?Json(parent.localId()):Json(nullptr)},
                          {"transform",world.get<Transform>(e)},{"position",world.matrix(e).origin}});
    }
    return result;
}
Json observeContacts(std::span<const Contact> contacts) {
    Json result=Json::array();
    for(const auto& c:contacts) {
        Json event={{"a",c.a.id},{"b",c.b.id},{"began",c.began},{"sensor",c.sensor},
                    {"first",c.first?Json(c.first.localId()):Json(nullptr)},
                    {"second",c.second?Json(c.second.localId()):Json(nullptr)}};
        if(c.began && !c.sensor) {
            event["point"]=c.point;
            event["normal"]=c.normal;
        }
        result.push_back(std::move(event));
    }
    return result;
}
Json hashStrings(const HashParts& parts) {
    Json result=Json::object();
    for(const auto& [key,bits]:parts) result[key]=hex(bits);
    return result;
}
Fields traceFields(std::string_view names) {
    if(names=="all" || names.empty()) return {};
    Fields fields;
    while(true) {
        const auto end=names.find(',');
        auto name=names.substr(0,end);
        if(name.empty()) throw std::invalid_argument("Empty trace field");
        fields.emplace_back(name);
        if(end==std::string_view::npos) break;
        names.remove_prefix(end+1);
    }
    return fields;
}
void Observation::field(std::string name,std::function<Json()> read) {
    if(name.empty() || name=="t" || !read || !fields_.emplace(name,std::move(read)).second)
        throw std::invalid_argument("Invalid or duplicate state field: "+name);
}
void Observation::world(std::string name,const World& world) {
    field(std::move(name),[&world] {return observeWorld(world);});
}
void Observation::part(std::string name,std::function<uint64_t()> hash) {
    if(name.empty() || name=="t" || !hash || !parts_.emplace(name,std::move(hash)).second)
        throw std::invalid_argument("Invalid or duplicate hash part: "+name);
}
Fields Observation::names() const {
    Fields names;
    for(auto& [name,_]:fields_) names.push_back(name);
    return names;
}
void Observation::validate(const Fields& fields) const {
    std::set<std::string_view> unique;
    for(const auto& name:fields) if(!fields_.contains(name) || !unique.insert(name).second)
        throw std::invalid_argument("Unknown or duplicate field: "+name);
}
Json Observation::read(const Fields& fields) const {
    Json result=Json::object();
    if(fields.empty()) for(const auto& [name,fn]:fields_) result[name]=fn();
    else {
        validate(fields);
        for(const auto& name:fields) result[name]=fields_.at(name)();
    }
    checkValue(result);
    return result;
}
HashParts Observation::hashes() const {
    HashParts values;
    if(parts_.empty()) {
        for(auto& [name,fn]:fields_) {
            const auto value=fn();
            checkValue(value);
            values[name]=StateHash().add(value.dump()).value();
        }
    } else for(auto& [name,fn]:parts_) values[name]=fn();
    if(values.empty()) throw std::logic_error("No registered state to hash");
    return values;
}

struct ReplayTrace::Impl {
    const Observation& state;
    TraceOptions options;
    uint64_t count=0;
    std::ofstream trace,hash;
    std::optional<ReplayVerifier> comparison;
    std::optional<Condition> when;
    Json previous,report;
    Impl(const Observation& source,TraceOptions settings):state(source),options(std::move(settings)) {
        if(!options.hashEvery) throw std::invalid_argument("Invalid hash interval");
        state.validate(options.fields);
        if(!options.when.empty()) {
            when.emplace(options.when);
            state.validate(when->fields());
        }
        checkOutputPaths({options.trace,options.hash},{options.verify});
        if(!options.verify.empty()) comparison.emplace(options.verify);
        open(trace,options.trace);
        open(hash,options.hash);
    }
};
ReplayTrace::ReplayTrace(const Observation& source,TraceOptions settings):
    p_(std::make_unique<Impl>(source,std::move(settings))) {}
ReplayTrace::~ReplayTrace()=default;
void ReplayTrace::sample() {
    auto& p=*p_;
    if(!p.report.is_null()) throw std::logic_error("Replay trace is closed");
    bool keep=p.trace.is_open();
    if(keep && p.when) {
        auto now=p.state.read(p.when->fields());
        keep=p.when->test(now,p.previous.is_null()?nullptr:&p.previous);
        p.previous=std::move(now);
    }
    if(keep) {
        auto row=p.state.read(p.options.fields);
        row["t"]=p.count;
        p.trace<<row.dump()<<'\n';
    }
    if((p.hash.is_open() || p.comparison) && p.count%p.options.hashEvery==0) {
        const auto parts=p.state.hashes();
        if(p.hash.is_open()) {
            auto row=hashStrings(parts);
            row["t"]=p.count;
            p.hash<<row.dump()<<'\n';
        }
        if(p.comparison) p.comparison->compare(p.count,parts);
    }
    ++p.count;
}
Json ReplayTrace::finish() {
    auto& p=*p_;
    if(p.report.is_null()) {
        if(p.trace.is_open()) p.trace.close();
        if(p.hash.is_open()) p.hash.close();
        p.report=p.comparison?p.comparison->finish():Json{{"ok",true},{"compared",0}};
        p.report["ticks"]=p.count;
    }
    return p.report;
}
Json compareHashes(const fs::path& expected,const fs::path& actual) {
    ReplayVerifier check(expected);
    Reader stream(actual);
    while(auto row=stream.next()) check.compare(row->tick,row->parts);
    return check.finish();
}
} // namespace px
