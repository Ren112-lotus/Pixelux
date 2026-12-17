#include <pixelux/diagnostics.hpp>
#include <pixelux/content.hpp>
#include <lodepng.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <unordered_set>

namespace px {
namespace {
using Path=std::filesystem::path;

constexpr std::array catalog{
    codes::ReadFailed,codes::TooLarge,codes::EmptyFile,codes::InvalidUtf8,codes::MissingInput,codes::SymlinkSkipped,
    codes::JsonSyntax,codes::JsonDepth,codes::JsonDuplicateKey,codes::JsonSchema,codes::JsonBom,
    codes::PngSignature,codes::PngCorrupt,codes::PngDimensions,codes::PngDepth,
    codes::AtlasRegion,codes::AtlasBounds,codes::AtlasImage,
    codes::LocaleShape,codes::LocaleMissingKey,codes::LocaleBrace,codes::LocalePlaceholder,
    codes::SaveChecksum,codes::SaveEnvelope,codes::PackInvalid,codes::PackEntry,
    codes::ReferenceMissing,codes::ReferenceEscapes,codes::ReferenceCase,
    codes::ReloadRemoved,codes::ReloadDecode,codes::ReloadApply,
};

std::string utf8(const Path& p) {
    auto bytes=p.generic_u8string();
    return {reinterpret_cast<const char*>(bytes.data()),bytes.size()};
}
Path fromUtf8(std::string_view s) {
    return Path(std::u8string(reinterpret_cast<const char8_t*>(s.data()),s.size()));
}
std::string lower(std::string s) {
    for(auto& c:s) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    return s;
}
std::string pointerToken(std::string_view key) {
    std::string out;
    for(char c:key) {
        if(c=='~') out+="~0";
        else if(c=='/') out+="~1";
        else out+=c;
    }
    return out;
}
// Display a file relative to its root when it lies inside.
Path display(const Path& file,const Path& root) {
    if(root.empty()) return file;
    auto rel=file.lexically_normal().lexically_relative(root.lexically_normal());
    if(rel.empty() || *rel.begin()=="..") return file;
    return rel;
}
bool escapes(const Path& file,const Path& root) {
    auto rel=file.lexically_normal().lexically_relative(root.lexically_normal());
    return rel.empty() || *rel.begin()=="..";
}
void position(std::string_view text,size_t offset,uint32_t& line,uint32_t& column) {
    offset=std::min(offset,text.size());
    line=1;column=1;
    for(size_t i=0;i<offset;++i) {
        auto c=static_cast<unsigned char>(text[i]);
        if(c=='\n') {++line;column=1;}
        else if((c&0xc0)!=0x80) ++column;
    }
}
enum class Read {Ok,Missing,TooLarge,Failed};
Read readFile(const Path& file,size_t limit,std::vector<uint8_t>& bytes,uintmax_t& size) {
    std::error_code ec;
    size=std::filesystem::file_size(file,ec);
    if(ec) return std::filesystem::exists(file,ec)?Read::Failed:Read::Missing;
    if(size>limit) return Read::TooLarge;
    std::ifstream input(file,std::ios::binary);
    if(!input) return Read::Failed;
    bytes.resize(size_t(size));
    if(size && !input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(size))) return Read::Failed;
    return Read::Ok;
}
bool reportRead(Read result,const Path& shown,size_t limit,uintmax_t size,Diagnostics& out) {
    switch(result) {
    case Read::Ok: return true;
    case Read::Missing: out.report(codes::ReadFailed,shown,"File does not exist"); return false;
    case Read::TooLarge:
        out.report(codes::TooLarge,shown,"File is "+std::to_string(size)+" bytes, limit is "+std::to_string(limit),
                   {{"bytes",size},{"limit",limit}});
        return false;
    case Read::Failed: out.report(codes::ReadFailed,shown,"File cannot be read"); return false;
    }
    return false;
}
std::string_view asText(std::span<const uint8_t> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()),bytes.size()};
}

struct DepthExceeded {};
struct Frame {
    bool array=false;
    size_t index=0;
    std::string key;
    std::unordered_set<std::string> keys;
};

// Placeholders as Localization::get reads them: "{{" is a literal brace.
bool placeholders(std::string_view value,std::set<std::string>& names) {
    for(size_t i=0;i<value.size();) {
        if(value[i]=='{' && i+1<value.size() && value[i+1]=='{') {i+=2;continue;}
        if(value[i]=='{') {
            auto end=value.find('}',i+1);
            if(end==value.npos) return false;
            names.emplace(value.substr(i+1,end-i-1));
            i=end+1;
        } else ++i;
    }
    return true;
}
std::string joined(const std::set<std::string>& names) {
    std::string out;
    for(auto& n:names) out+=(out.empty()?"{":", {")+n+"}";
    return out.empty()?"(none)":out;
}

bool localeFolder(const Path& file) {
    static const std::set<std::string> names{"locale","locales","lang","langs","language","languages",
                                             "i18n","l10n","translations"};
    return names.contains(lower(utf8(file.parent_path().filename())));
}
const std::set<std::string>& referenceExtensions() {
    static const std::set<std::string> ext{".png",".jpg",".jpeg",".json",".txt",".csv",".pxa",".pxs",".wav",
        ".ogg",".mp3",".flac",".lua",".ttf",".otf",".glsl",".comp",".frag",".vert",".spv"};
    return ext;
}
bool looksLikeReference(std::string_view s) {
    if(s.empty() || s.size()>1024 || s.find("://")!=s.npos || s[0]=='/' || s[0]=='\\' || s.find(':')!=s.npos)
        return false;
    for(unsigned char c:s) if(c<=' ' || c==0x7f || c=='*' || c=='?' || c=='<' || c=='>' || c=='|' || c=='"') return false;
    auto dot=s.rfind('.');
    if(dot==s.npos || dot==0 || s[dot-1]=='/' ) return false;
    return referenceExtensions().contains(lower(std::string(s.substr(dot))));
}

struct Checker {
    const Validator& validator;
    const ValidationOptions& options;
    const Path& file;
    const Path& shown;
    const Path& root;
    Diagnostics& out;
    std::map<Path,std::vector<std::string>> listings;

    Diagnostic& report(const DiagnosticCode& code,std::string message,std::string pointer={},Json context=Json::object()) {
        auto& d=out.report(code,shown,std::move(message),std::move(context));
        d.pointer=std::move(pointer);
        return d;
    }
    void text(std::span<const uint8_t> bytes) {
        if(bytes.empty()) {report(codes::EmptyFile,"Text file is empty");return;}
        size_t at=0;
        if(!validUtf8(asText(bytes),&at)) {
            auto& d=report(codes::InvalidUtf8,"Invalid UTF-8 at byte "+std::to_string(at),{},{{"offset",at}});
            position(asText(bytes),at,d.line,d.column);
        }
    }
    void save(const Json& packet) {
        if(!packet.is_object() || !packet.contains("version") || !packet.contains("data") || !packet.contains("crc32")) {
            report(codes::SaveEnvelope,"Expected an object with version, data and crc32");
            return;
        }
        auto& v=packet.at("version");
        if(!v.is_number_unsigned() || v.get<uint64_t>()==0 || v.get<uint64_t>()>UINT32_MAX)
            report(codes::SaveEnvelope,"Save version must be a positive 32-bit integer","/version");
        auto& crc=packet.at("crc32");
        if(!crc.is_number_unsigned() || crc.get<uint64_t>()>UINT32_MAX) {
            report(codes::SaveEnvelope,"crc32 must be an unsigned 32-bit integer","/crc32");
            return;
        }
        Json body=packet;
        body.erase("crc32");
        auto bytes=body.dump();
        uint32_t sum=0xffffffffu;
        for(unsigned char c:bytes) {
            sum^=c;
            for(int i=0;i<8;++i) sum=(sum>>1)^(0xedb88320u & (0u-(sum&1)));
        }
        sum=~sum;
        if(crc.get<uint64_t>()!=sum)
            report(codes::SaveChecksum,"Stored checksum does not match the contents","/crc32",
                   {{"stored",crc.get<uint64_t>()},{"computed",sum}});
    }
    void pack() {
        try {
            auto archive=AssetPack::load(file);
            for(auto& key:archive.keys()) {
                try {(void)archive.read(key);}
                catch(const std::exception& e) {
                    report(codes::PackEntry,"Entry '"+key+"' is corrupt: "+e.what(),{},{{"entry",key}});
                }
            }
        } catch(const std::exception& e) {
            report(codes::PackInvalid,e.what());
        }
    }
    void atlas(const Json& rows) {
        auto png=file;png.replace_extension(".png");
        std::vector<uint8_t> bytes;
        uintmax_t size=0;
        auto result=readFile(png,options.maxFileBytes,bytes,size);
        if(result!=Read::Ok) {
            report(codes::AtlasImage,"Atlas image "+utf8(png.filename())+" is missing or unreadable",{},
                   {{"image",utf8(png.filename())}});
            return;
        }
        Diagnostics quiet;
        auto image=decodePng(bytes,png,quiet,options);
        if(!image) {
            report(codes::AtlasImage,"Atlas image "+utf8(png.filename())+" cannot be decoded",{},
                   {{"image",utf8(png.filename())}});
            return;
        }
        validateAtlas(rows,{image->w,image->h},shown,out);
    }
    // Placeholders per key; empty when the value is not text or its braces are broken.
    struct LocaleTable {std::string name;std::map<std::string,std::optional<std::set<std::string>>> keys;};
    void localeSiblings(const Json& own) {
        if(!own.is_object()) return;
        std::vector<Path> siblings;
        std::error_code ec;
        for(auto it=std::filesystem::directory_iterator(file.parent_path(),ec);!ec && it!=std::filesystem::directory_iterator();it.increment(ec)) {
            auto& p=it->path();
            std::error_code e2;
            if(p.filename()==file.filename() || lower(utf8(p.extension()))!=".json" || !it->is_regular_file(e2)) continue;
            auto rel=display(p,root);
            if(validator.ignored(rel)) continue;
            siblings.push_back(p);
        }
        std::sort(siblings.begin(),siblings.end(),[](auto& a,auto& b){return utf8(a)<utf8(b);});
        std::vector<LocaleTable> tables;
        for(auto& p:siblings) {
            std::vector<uint8_t> bytes;
            uintmax_t size=0;
            if(readFile(p,options.maxFileBytes,bytes,size)!=Read::Ok) continue;
            Diagnostics quiet;
            auto json=parseJson(asText(bytes),p,quiet,options.maxJsonDepth);
            if(!json || !json->is_object()) continue;
            LocaleTable table{utf8(p.filename()),{}};
            for(auto& [key,value]:json->items()) {
                std::set<std::string> names;
                bool usable=value.is_string() && placeholders(value.get_ref<const std::string&>(),names);
                table.keys.emplace(key,usable?std::optional(std::move(names)):std::nullopt);
            }
            tables.push_back(std::move(table));
        }
        std::set<std::string> reported;
        for(auto& table:tables) for(auto& [key,names]:table.keys) {
            if(reported.contains(key)) continue;
            auto it=own.find(key);
            if(it==own.end()) {
                reported.insert(key);
                report(codes::LocaleMissingKey,"Key '"+key+"' exists in "+table.name+" but not here","/"+pointerToken(key),
                       {{"key",key},{"locale",table.name}});
                continue;
            }
            if(!it->is_string() || !names) continue;
            std::set<std::string> mine;
            if(!placeholders(it->get_ref<const std::string&>(),mine)) continue;
            reported.insert(key);
            if(mine!=*names)
                report(codes::LocalePlaceholder,"Placeholders "+joined(mine)+" differ from "+joined(*names)+" in "+table.name,
                       "/"+pointerToken(key),{{"key",key},{"locale",table.name},
                       {"here",Json(std::vector<std::string>(mine.begin(),mine.end()))},
                       {"there",Json(std::vector<std::string>(names->begin(),names->end()))}});
        }
    }
    const std::vector<std::string>& listing(const Path& dir) {
        auto [it,inserted]=listings.try_emplace(dir);
        if(inserted) {
            std::error_code ec;
            for(auto e=std::filesystem::directory_iterator(dir,ec);!ec && e!=std::filesystem::directory_iterator();e.increment(ec))
                it->second.push_back(utf8(e->path().filename()));
        }
        return it->second;
    }
    // Returns the spelling on disk when only the letter case differs.
    std::optional<std::string> caseMismatch(const Path& found) {
        auto base=root.lexically_normal();
        auto rel=found.lexically_normal().lexically_relative(base);
        Path at=base;
        std::string actual;
        bool differs=false;
        for(auto& part:rel) {
            auto name=utf8(part);
            if(name=="." || name.empty()) continue;
            auto& names=listing(at);
            std::string match=name;
            if(std::find(names.begin(),names.end(),name)==names.end()) {
                auto it=std::find_if(names.begin(),names.end(),[&](auto& n){return lower(n)==lower(name);});
                if(it==names.end()) return std::nullopt;
                match=*it;differs=true;
            }
            actual+=(actual.empty()?"":"/")+match;
            at/=fromUtf8(match);
        }
        if(!differs) return std::nullopt;
        return actual;
    }
    void references(const Json& value,std::string& pointer) {
        if(value.is_object()) {
            for(auto& [key,child]:value.items()) {
                auto size=pointer.size();
                pointer+="/"+pointerToken(key);
                references(child,pointer);
                pointer.resize(size);
            }
        } else if(value.is_array()) {
            for(size_t i=0;i<value.size();++i) {
                auto size=pointer.size();
                pointer+="/"+std::to_string(i);
                references(value[i],pointer);
                pointer.resize(size);
            }
        } else if(value.is_string()) {
            auto& s=value.get_ref<const std::string&>();
            if(!looksLikeReference(s)) return;
            auto ref=fromUtf8(s);
            std::optional<Path> found;
            std::error_code ec;
            for(auto& base:{file.parent_path(),root}) {
                auto candidate=(base/ref).lexically_normal();
                if(std::filesystem::is_regular_file(candidate,ec)) {found=candidate;break;}
            }
            if(!found) {
                report(codes::ReferenceMissing,"Referenced file '"+s+"' was not found next to this file or in the project folder",
                       pointer,{{"reference",s}});
                return;
            }
            if(escapes(*found,root)) {
                report(codes::ReferenceEscapes,"Reference '"+s+"' resolves outside the project folder",pointer,{{"reference",s}});
                return;
            }
            if(auto actual=caseMismatch(*found))
                report(codes::ReferenceCase,"Reference '"+s+"' differs in letter case from '"+*actual+"'",pointer,
                       {{"reference",s},{"actual",*actual}});
        }
    }
    AssetKind refine(const Json& value) {
        if(value.is_object() && value.size()==3 && value.contains("version") && value.contains("data") && value.contains("crc32"))
            return AssetKind::Save;
        if(localeFolder(file)) return AssetKind::Localization;
        if(value.is_object() && !value.empty()) {
            auto png=file;png.replace_extension(".png");
            std::error_code ec;
            bool rows=std::all_of(value.begin(),value.end(),[](auto& v){return v.is_array();});
            if(rows && std::filesystem::is_regular_file(png,ec)) return AssetKind::Atlas;
        }
        return AssetKind::Json;
    }
    void json(std::span<const uint8_t> bytes,AssetKind kind,bool automatic,const std::vector<const JsonRule*>& rules) {
        auto value=parseJson(asText(bytes),shown,out,options.maxJsonDepth);
        if(!value) return;
        if(automatic) kind=refine(*value);
        switch(kind) {
        case AssetKind::Save: save(*value); break;
        case AssetKind::Atlas: atlas(*value); break;
        case AssetKind::Localization:
            validateLocalization(*value,shown,out);
            localeSiblings(*value);
            break;
        default:
            if(options.checkReferences) {std::string pointer;references(*value,pointer);}
        }
        for(auto* rule:rules) {
            ValidationContext context(file,shown,root,out);
            try {(*rule)(*value,context);}
            catch(const std::exception& e) {report(codes::JsonSchema,std::string("Validation rule failed: ")+e.what());}
        }
    }
};
} // namespace

std::string_view severityName(Severity s) {
    switch(s) {
    case Severity::Info: return "info";
    case Severity::Warning: return "warning";
    case Severity::Error: return "error";
    }
    return "error";
}
std::optional<Severity> parseSeverity(std::string_view s) {
    for(auto v:{Severity::Info,Severity::Warning,Severity::Error}) if(severityName(v)==s) return v;
    return std::nullopt;
}
std::span<const DiagnosticCode> diagnosticCatalog() {return catalog;}
const DiagnosticCode* findDiagnosticCode(std::string_view id) {
    for(auto& c:catalog) if(c.id==id) return &c;
    return nullptr;
}

std::string formatDiagnostic(const Diagnostic& d) {
    std::string out=d.file.empty()?"<input>":utf8(d.file);
    if(d.line) {
        out+=":"+std::to_string(d.line);
        if(d.column) out+=":"+std::to_string(d.column);
    }
    out+=": ";
    out+=severityName(d.severity);
    out+=" "+d.code+": "+d.message;
    if(!d.pointer.empty()) out+=" (at "+d.pointer+")";
    return out;
}
void to_json(Json& j,const Diagnostic& d) {
    j=Json{{"code",d.code},{"severity",severityName(d.severity)},{"file",utf8(d.file)},{"line",d.line},
           {"column",d.column},{"pointer",d.pointer},{"message",d.message},{"context",d.context}};
}
void from_json(const Json& j,Diagnostic& d) {
    d.code=j.at("code").get<std::string>();
    auto s=parseSeverity(j.at("severity").get<std::string>());
    if(!s) throw std::invalid_argument("Unknown diagnostic severity");
    d.severity=*s;
    d.file=fromUtf8(j.value("file",std::string{}));
    d.line=j.value("line",0u);
    d.column=j.value("column",0u);
    d.pointer=j.value("pointer",std::string{});
    d.message=j.value("message",std::string{});
    d.context=j.value("context",Json::object());
}

Diagnostic& Diagnostics::report(const DiagnosticCode& code,Path file,std::string message,Json context) {
    return report(code,code.severity,std::move(file),std::move(message),std::move(context));
}
Diagnostic& Diagnostics::report(const DiagnosticCode& code,Severity severity,Path file,std::string message,Json context) {
    Diagnostic d;
    d.code=std::string(code.id);
    d.severity=severity;
    d.file=std::move(file);
    d.message=message.empty()?std::string(code.summary):std::move(message);
    d.context=context.is_null()?Json::object():std::move(context);
    return add(std::move(d));
}
Diagnostic& Diagnostics::add(Diagnostic d) {
    items_.push_back(std::move(d));
    return items_.back();
}
void Diagnostics::append(const Diagnostics& other) {
    if(&other==this) {auto copy=items_;items_.insert(items_.end(),copy.begin(),copy.end());return;}
    items_.insert(items_.end(),other.items_.begin(),other.items_.end());
}
void Diagnostics::sort() {
    std::stable_sort(items_.begin(),items_.end(),[](const Diagnostic& a,const Diagnostic& b){
        auto fa=utf8(a.file),fb=utf8(b.file);
        return std::tie(fa,a.line,a.column,a.pointer,a.code,a.message)<std::tie(fb,b.line,b.column,b.pointer,b.code,b.message);
    });
}
size_t Diagnostics::count(Severity s) const {
    return size_t(std::count_if(items_.begin(),items_.end(),[s](auto& d){return d.severity==s;}));
}
size_t Diagnostics::count(std::string_view code) const {
    return size_t(std::count_if(items_.begin(),items_.end(),[code](auto& d){return d.code==code;}));
}
bool Diagnostics::failed(Severity threshold) const {
    return std::any_of(items_.begin(),items_.end(),[threshold](auto& d){return d.severity>=threshold;});
}
std::string Diagnostics::text() const {
    std::string out;
    for(auto& d:items_) out+=formatDiagnostic(d)+"\n";
    return out;
}
Json Diagnostics::json() const {
    Json rows=Json::array();
    for(auto& d:items_) rows.push_back(d);
    return rows;
}

std::string_view assetKindName(AssetKind k) {
    switch(k) {
    case AssetKind::Auto: return "auto";
    case AssetKind::Skip: return "skip";
    case AssetKind::Json: return "json";
    case AssetKind::Png: return "png";
    case AssetKind::Text: return "text";
    case AssetKind::Atlas: return "atlas";
    case AssetKind::Localization: return "locale";
    case AssetKind::Save: return "save";
    case AssetKind::Pack: return "pack";
    }
    return "auto";
}
std::optional<AssetKind> parseAssetKind(std::string_view s) {
    for(auto k:{AssetKind::Auto,AssetKind::Skip,AssetKind::Json,AssetKind::Png,AssetKind::Text,AssetKind::Atlas,
                AssetKind::Localization,AssetKind::Save,AssetKind::Pack})
        if(assetKindName(k)==s) return k;
    return std::nullopt;
}
static bool globAt(std::string_view p,std::string_view s) {
    while(!p.empty()) {
        if(p.starts_with("**")) {
            p.remove_prefix(2);
            if(!p.empty() && p[0]=='/' && globAt(p.substr(1),s)) return true;
            for(size_t i=0;i<=s.size();++i) if(globAt(p,s.substr(i))) return true;
            return false;
        }
        if(p[0]=='*') {
            p.remove_prefix(1);
            for(size_t i=0;i<=s.size();++i) {
                if(globAt(p,s.substr(i))) return true;
                if(i<s.size() && s[i]=='/') break;
            }
            return false;
        }
        if(s.empty() || (p[0]=='?'?s[0]=='/':p[0]!=s[0])) return false;
        p.remove_prefix(1);s.remove_prefix(1);
    }
    return s.empty();
}
bool globMatch(std::string_view pattern,std::string_view path) {
    if(pattern.starts_with("./")) pattern.remove_prefix(2);
    if(path.starts_with("./")) path.remove_prefix(2);
    if(pattern.find('/')==pattern.npos) {
        auto slash=path.rfind('/');
        if(slash!=path.npos) path.remove_prefix(slash+1);
    }
    return globAt(pattern,path);
}

bool validUtf8(std::string_view text,size_t* errorOffset) {
    auto bytes=reinterpret_cast<const unsigned char*>(text.data());
    for(size_t i=0,n=text.size();i<n;) {
        unsigned c=bytes[i];
        size_t len=c<0x80?1:(c>>5)==0x6?2:(c>>4)==0xe?3:(c>>3)==0x1e?4:0;
        bool ok=len && i+len<=n;
        uint32_t cp=len==1?c:len==2?c&0x1f:len==3?c&0x0f:c&0x07;
        for(size_t k=1;ok && k<len;++k) {
            if((bytes[i+k]&0xc0)!=0x80) ok=false;
            else cp=(cp<<6)|(bytes[i+k]&0x3f);
        }
        if(ok) ok=!(len==2 && cp<0x80) && !(len==3 && cp<0x800) && !(len==4 && (cp<0x10000 || cp>0x10ffff)) &&
                  !(cp>=0xd800 && cp<=0xdfff);
        if(!ok) {
            if(errorOffset) *errorOffset=i;
            return false;
        }
        i+=len;
    }
    return true;
}

std::optional<Json> parseJson(std::string_view text,const Path& file,Diagnostics& out,unsigned maxDepth) {
    if(text.starts_with("\xEF\xBB\xBF")) {
        auto& d=out.report(codes::JsonBom,file,"Remove the UTF-8 byte order mark; some tools reject it");
        d.line=d.column=1;
    }
    std::vector<Frame> stack;
    struct Duplicate {std::string pointer,key;};
    std::vector<Duplicate> duplicates;
    auto callback=[&](int depth,Json::parse_event_t event,Json& parsed) {
        if(depth>int(maxDepth)) throw DepthExceeded{};
        using E=Json::parse_event_t;
        switch(event) {
        case E::object_start: stack.push_back({}); break;
        case E::array_start: stack.push_back({true}); break;
        case E::key:
            if(!stack.empty()) {
                auto& top=stack.back();
                top.key=parsed.get<std::string>();
                if(!top.keys.insert(top.key).second) {
                    std::string pointer;
                    for(auto& f:stack) pointer+="/"+(f.array?std::to_string(f.index):pointerToken(f.key));
                    duplicates.push_back({std::move(pointer),top.key});
                }
            }
            break;
        case E::object_end: case E::array_end:
            if(!stack.empty()) stack.pop_back();
            if(!stack.empty() && stack.back().array) ++stack.back().index;
            break;
        case E::value:
            if(!stack.empty() && stack.back().array) ++stack.back().index;
            break;
        }
        return true;
    };
    try {
        auto value=Json::parse(text.begin(),text.end(),callback);
        for(auto& d:duplicates)
            out.report(codes::JsonDuplicateKey,file,"Key '"+d.key+"' appears more than once; the last value wins",
                       {{"key",d.key}}).pointer=d.pointer;
        return value;
    } catch(const DepthExceeded&) {
        out.report(codes::JsonDepth,file,"JSON nesting exceeds "+std::to_string(maxDepth)+" levels",{{"limit",maxDepth}});
    } catch(const Json::parse_error& e) {
        std::string message=e.what();
        auto bracket=message.find("] ");
        if(bracket!=message.npos) message.erase(0,bracket+2);
        auto column=message.find("column ");
        auto colon=column==message.npos?message.npos:message.find(": ",column);
        if(colon!=message.npos) message.erase(0,colon+2);
        auto& d=out.report(codes::JsonSyntax,file,message,{{"offset",e.byte}});
        position(text,e.byte?e.byte-1:0,d.line,d.column);
    } catch(const std::exception& e) {
        out.report(codes::JsonSyntax,file,e.what());
    }
    return std::nullopt;
}

std::optional<Sprite> decodePng(std::span<const uint8_t> bytes,const Path& file,Diagnostics& out,const ValidationOptions& options) {
    static constexpr uint8_t signature[8]{0x89,'P','N','G','\r','\n',0x1a,'\n'};
    if(bytes.size()<8 || std::memcmp(bytes.data(),signature,8)) {
        out.report(codes::PngSignature,file,"Missing PNG signature");
        return std::nullopt;
    }
    unsigned w=0,h=0;
    lodepng::State header;
    if(auto error=lodepng_inspect(&w,&h,&header,bytes.data(),bytes.size())) {
        out.report(codes::PngCorrupt,file,lodepng_error_text(error),{{"decoder",error}});
        return std::nullopt;
    }
    if(w>options.maxImageSide || h>options.maxImageSide || uint64_t(w)*h>options.maxImagePixels) {
        out.report(codes::PngDimensions,file,std::to_string(w)+" x "+std::to_string(h)+" exceeds the image limit",
                   {{"width",w},{"height",h},{"maxSide",options.maxImageSide},{"maxPixels",options.maxImagePixels}});
        return std::nullopt;
    }
    if(header.info_png.color.bitdepth==16)
        out.report(codes::PngDepth,file,"16-bit channels are reduced to 8 bits when loaded",{{"bitDepth",16}});
    std::vector<unsigned char> pixels;
    lodepng::State state;
    if(auto error=lodepng::decode(pixels,w,h,state,bytes.data(),bytes.size())) {
        out.report(codes::PngCorrupt,file,lodepng_error_text(error),{{"decoder",error}});
        return std::nullopt;
    }
    Sprite image{int(w),int(h),{}};
    image.pixels.resize(size_t(w)*h);
    std::memcpy(image.pixels.data(),pixels.data(),image.pixels.size()*sizeof(Color));
    return image;
}

void validateAtlas(const Json& rows,Size image,const Path& file,Diagnostics& out) {
    if(!rows.is_object()) {
        out.report(codes::AtlasRegion,file,"Atlas metadata must be an object of named regions");
        return;
    }
    for(auto& [name,row]:rows.items()) {
        auto pointer="/"+pointerToken(name);
        if(name.empty() || name.size()>4096) {
            out.report(codes::AtlasRegion,file,"Region name must be 1 to 4096 bytes").pointer=pointer;
            continue;
        }
        bool shape=row.is_array() && row.size()==8 &&
            std::all_of(row.begin(),row.end(),[](auto& n){return inIntegerRange(n,0,4096);});
        if(!shape) {
            out.report(codes::AtlasRegion,file,"Region '"+name+"' must be [x,y,w,h,dx,dy,width,height] with integers 0 to 4096",
                       {{"region",name}}).pointer=pointer;
            continue;
        }
        auto [x,y,w,h,dx,dy,ow,oh]=row.get<std::array<int,8>>();
        if(!w || !h || x+w>image.w || y+h>image.h || dx+w>ow || dy+h>oh)
            out.report(codes::AtlasBounds,file,"Region '"+name+"' lies outside the "+std::to_string(image.w)+" x "+
                       std::to_string(image.h)+" image or its original size",
                       {{"region",name},{"rect",{x,y,w,h}},{"image",{image.w,image.h}}}).pointer=pointer;
    }
}
void validateLocalization(const Json& dictionary,const Path& file,Diagnostics& out) {
    if(!dictionary.is_object()) {
        out.report(codes::LocaleShape,file,"A localization file must be an object of strings");
        return;
    }
    for(auto& [key,value]:dictionary.items()) {
        auto pointer="/"+pointerToken(key);
        if(!value.is_string()) {
            out.report(codes::LocaleShape,file,"Translation '"+key+"' must be text, not "+value.type_name(),
                       {{"key",key}}).pointer=pointer;
            continue;
        }
        std::set<std::string> names;
        if(!placeholders(value.get_ref<const std::string&>(),names))
            out.report(codes::LocaleBrace,file,"Translation '"+key+"' has '{' without a closing '}'; write '{{' for a literal brace",
                       {{"key",key}}).pointer=pointer;
    }
}

Diagnostic& ValidationContext::report(const DiagnosticCode& code,std::string message,std::string pointer,Json context) {
    auto& d=out_.report(code,display_,std::move(message),std::move(context));
    d.pointer=std::move(pointer);
    return d;
}

Validator& Validator::kind(std::string glob,AssetKind k) {kinds_.push_back({std::move(glob),k});return *this;}
Validator& Validator::ignore(std::string glob) {ignores_.push_back(std::move(glob));return *this;}
Validator& Validator::rule(std::string glob,JsonRule fn) {
    if(!fn) throw std::invalid_argument("Empty validation rule");
    rules_.push_back({std::move(glob),std::move(fn)});
    return *this;
}
bool Validator::ignored(const Path& relative) const {
    auto name=utf8(relative);
    return std::any_of(ignores_.begin(),ignores_.end(),[&](auto& g){return globMatch(g,name);});
}
AssetKind Validator::classify(const Path& relative) const {
    auto name=utf8(relative);
    for(auto& r:kinds_) if(globMatch(r.glob,name)) return r.kind;
    auto ext=lower(utf8(relative.extension()));
    if(ext==".json") return AssetKind::Auto;
    if(ext==".png") return AssetKind::Png;
    if(ext==".pxa") return AssetKind::Pack;
    if(ext==".pxs") return AssetKind::Save;
    static const std::set<std::string> text{".txt",".csv",".tsv",".lua",".md",".ini",".cfg",".toml",".yaml",".yml",
                                            ".xml",".glsl",".comp",".frag",".vert"};
    if(text.contains(ext)) return AssetKind::Text;
    return AssetKind::Skip;
}
void Validator::check(const Path& file,const Path& root,std::span<const uint8_t> bytes,Diagnostics& out) const {
    auto shown=display(file,root);
    auto kind=classify(shown);
    if(kind==AssetKind::Skip) return;
    bool automatic=kind==AssetKind::Auto;
    Checker checker{*this,options_,file,shown,root,out,{}};
    std::vector<const JsonRule*> rules;
    auto name=utf8(shown);
    for(auto& r:rules_) if(globMatch(r.glob,name)) rules.push_back(&r.fn);
    switch(kind) {
    case AssetKind::Png: (void)decodePng(bytes,shown,out,options_); break;
    case AssetKind::Text: checker.text(bytes); break;
    case AssetKind::Pack: checker.pack(); break;
    default: checker.json(bytes,kind,automatic,rules);
    }
}
void Validator::check(const Path& file,const Path& root,Diagnostics& out) const {
    auto shown=display(file,root);
    auto kind=classify(shown);
    if(kind==AssetKind::Skip) return;
    std::vector<uint8_t> bytes;
    uintmax_t size=0;
    if(kind!=AssetKind::Pack) {
        auto limit=options_.maxFileBytes;
        if(!reportRead(readFile(file,limit,bytes,size),shown,limit,size,out)) return;
    } else {
        std::error_code ec;
        size=std::filesystem::file_size(file,ec);
        if(ec) {out.report(codes::ReadFailed,shown,"File cannot be read");return;}
        if(size>options_.maxPackBytes) {
            reportRead(Read::TooLarge,shown,options_.maxPackBytes,size,out);
            return;
        }
    }
    check(file,root,bytes,out);
}
ValidationResult Validator::run(std::span<const Path> inputs) const {
    ValidationResult result;
    auto& out=result.diagnostics;
    std::set<Path> seen;
    auto hidden=[&](const Path& rel) {
        if(options_.includeHidden) return false;
        for(auto& part:rel) {
            auto s=utf8(part);
            if(s.size()>1 && s[0]=='.' && s!="..") return true;
        }
        return false;
    };
    // Checks with the display name relative to the input as the user wrote it.
    auto visit=[&](const Path& file,const Path& root,const Path& shownBase,const Path& rel) {
        std::error_code ec;
        auto canonical=std::filesystem::weakly_canonical(file,ec);
        if(!seen.insert(ec?file:canonical).second) return;
        if(classify(rel)==AssetKind::Skip || ignored(rel)) {++result.skipped;return;}
        ++result.files;
        Diagnostics local;
        check(file,root,local);
        // Rewrite file names to the form the user passed on the command line.
        for(auto d:local) {
            if(!d.file.is_absolute()) d.file=(shownBase/d.file).lexically_normal();
            out.add(std::move(d));
        }
    };
    for(auto& input:inputs) {
        std::error_code ec;
        auto status=std::filesystem::symlink_status(input,ec);
        if(ec || !std::filesystem::exists(status)) {
            out.report(codes::MissingInput,input,"Input path does not exist");
            continue;
        }
        auto absolute=std::filesystem::absolute(input).lexically_normal();
        if(!std::filesystem::is_directory(status)) {
            if(std::filesystem::is_symlink(status)) {
                out.report(codes::SymlinkSkipped,input,"Symbolic links are not followed");
                continue;
            }
            visit(absolute,absolute.parent_path(),input.parent_path(),absolute.filename());
            continue;
        }
        std::vector<std::pair<std::string,Path>> files;
        try {
            auto it=std::filesystem::recursive_directory_iterator(absolute,std::filesystem::directory_options::skip_permission_denied);
            for(;it!=std::filesystem::recursive_directory_iterator();++it) {
                auto rel=it->path().lexically_relative(absolute);
                auto st=it->symlink_status();
                if(hidden(rel) || ignored(rel)) {
                    if(std::filesystem::is_directory(st)) it.disable_recursion_pending();
                    else if(!hidden(rel)) ++result.skipped;
                    continue;
                }
                if(std::filesystem::is_symlink(st)) {
                    out.report(codes::SymlinkSkipped,(input/rel).lexically_normal(),"Symbolic links are not followed");
                    continue;
                }
                if(std::filesystem::is_regular_file(st)) files.emplace_back(utf8(rel),it->path());
            }
        } catch(const std::filesystem::filesystem_error& e) {
            out.report(codes::ReadFailed,input,std::string("Folder cannot be listed: ")+e.what());
        }
        std::sort(files.begin(),files.end());
        for(auto& [name,path]:files) visit(path,absolute,input,fromUtf8(name));
    }
    out.sort();
    return result;
}
} // namespace px
