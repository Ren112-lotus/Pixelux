#pragma once
#include <pixelux/canvas.hpp>
#include <pixelux/data.hpp>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace px {
// Structured findings shared by the asset doctor, hot reload and game code.
// Codes are stable across releases: wording may change, ids never do.
enum class Severity : uint8_t {Info,Warning,Error};
std::string_view severityName(Severity);
std::optional<Severity> parseSeverity(std::string_view);

struct DiagnosticCode {
    std::string_view id;
    Severity severity;
    std::string_view summary;
};
namespace codes {
// 1xxx: files
inline constexpr DiagnosticCode ReadFailed{"PX1001",Severity::Error,"File cannot be opened or read"};
inline constexpr DiagnosticCode TooLarge{"PX1002",Severity::Error,"File exceeds the size limit"};
inline constexpr DiagnosticCode EmptyFile{"PX1003",Severity::Warning,"File is empty"};
inline constexpr DiagnosticCode InvalidUtf8{"PX1004",Severity::Error,"Text is not valid UTF-8"};
inline constexpr DiagnosticCode MissingInput{"PX1005",Severity::Error,"Input path does not exist"};
inline constexpr DiagnosticCode SymlinkSkipped{"PX1006",Severity::Info,"Symbolic link was not followed"};
// 2xxx: JSON
inline constexpr DiagnosticCode JsonSyntax{"PX2001",Severity::Error,"JSON syntax error"};
inline constexpr DiagnosticCode JsonDepth{"PX2002",Severity::Error,"JSON nesting exceeds the limit"};
inline constexpr DiagnosticCode JsonDuplicateKey{"PX2003",Severity::Warning,"Duplicate JSON object key; the last value wins"};
inline constexpr DiagnosticCode JsonSchema{"PX2004",Severity::Error,"JSON value has the wrong shape or type"};
inline constexpr DiagnosticCode JsonBom{"PX2005",Severity::Warning,"UTF-8 byte order mark at the start of JSON"};
// 3xxx: PNG
inline constexpr DiagnosticCode PngSignature{"PX3001",Severity::Error,"File is not a PNG image"};
inline constexpr DiagnosticCode PngCorrupt{"PX3002",Severity::Error,"PNG data is corrupt"};
inline constexpr DiagnosticCode PngDimensions{"PX3003",Severity::Error,"PNG dimensions exceed the limit"};
inline constexpr DiagnosticCode PngDepth{"PX3004",Severity::Warning,"16-bit PNG is reduced to 8 bits per channel on load"};
// 4xxx: Pixelux content
inline constexpr DiagnosticCode AtlasRegion{"PX4001",Severity::Error,"Atlas region is not eight integers in range"};
inline constexpr DiagnosticCode AtlasBounds{"PX4002",Severity::Error,"Atlas region lies outside its image"};
inline constexpr DiagnosticCode AtlasImage{"PX4003",Severity::Error,"Atlas image is missing or unreadable"};
inline constexpr DiagnosticCode LocaleShape{"PX4101",Severity::Error,"Localization must be an object of strings"};
inline constexpr DiagnosticCode LocaleMissingKey{"PX4102",Severity::Warning,"Key exists in another locale of the same folder"};
inline constexpr DiagnosticCode LocaleBrace{"PX4103",Severity::Warning,"Unclosed placeholder brace"};
inline constexpr DiagnosticCode LocalePlaceholder{"PX4104",Severity::Warning,"Placeholders differ from another locale"};
inline constexpr DiagnosticCode SaveChecksum{"PX4201",Severity::Error,"Save checksum mismatch"};
inline constexpr DiagnosticCode SaveEnvelope{"PX4202",Severity::Error,"Save envelope is invalid"};
inline constexpr DiagnosticCode PackInvalid{"PX4301",Severity::Error,"Asset pack cannot be opened"};
inline constexpr DiagnosticCode PackEntry{"PX4302",Severity::Error,"Asset pack entry is corrupt"};
inline constexpr DiagnosticCode ReferenceMissing{"PX4401",Severity::Warning,"Referenced file does not exist"};
inline constexpr DiagnosticCode ReferenceEscapes{"PX4402",Severity::Warning,"Reference leaves the project folder"};
inline constexpr DiagnosticCode ReferenceCase{"PX4403",Severity::Warning,"Reference differs in letter case from the file on disk"};
// 5xxx: hot reload
inline constexpr DiagnosticCode ReloadRemoved{"PX5001",Severity::Warning,"Watched file was removed; the last good value is kept"};
inline constexpr DiagnosticCode ReloadDecode{"PX5002",Severity::Error,"Update was rejected by its decoder"};
inline constexpr DiagnosticCode ReloadApply{"PX5003",Severity::Error,"Apply handler failed; the update was discarded"};
} // namespace codes
// Every built-in code in id order. Projects may define their own codes with
// another prefix, for example {"GAME001",Severity::Error,"..."}.
std::span<const DiagnosticCode> diagnosticCatalog();
const DiagnosticCode* findDiagnosticCode(std::string_view id);

struct Diagnostic {
    std::string code;
    Severity severity=Severity::Error;
    std::filesystem::path file;
    std::string pointer;          // RFC 6901 JSON pointer, empty when not applicable
    uint32_t line=0,column=0;     // 1-based, 0 when unknown
    std::string message;
    Json context=Json::object();  // machine-readable details
};
// "file:line:column: error PX2001: message (at /pointer)"
std::string formatDiagnostic(const Diagnostic&);
void to_json(Json&,const Diagnostic&);
void from_json(const Json&,Diagnostic&);

class Diagnostics {
public:
    Diagnostic& report(const DiagnosticCode& code,std::filesystem::path file,std::string message,Json context=Json::object());
    Diagnostic& report(const DiagnosticCode& code,Severity severity,std::filesystem::path file,std::string message,Json context=Json::object());
    Diagnostic& add(Diagnostic d);
    void append(const Diagnostics& other);
    void clear() {items_.clear();}
    // Order by file, line, column, pointer, code and message. Stable for equal keys.
    void sort();
    bool empty() const {return items_.empty();}
    size_t size() const {return items_.size();}
    size_t count(Severity) const;
    size_t count(std::string_view code) const;
    bool failed(Severity threshold=Severity::Error) const;
    std::span<const Diagnostic> items() const {return items_;}
    auto begin() const {return items_.begin();}
    auto end() const {return items_.end();}
    std::string text() const;  // one formatted diagnostic per line
    Json json() const;         // array of diagnostic objects
private:
    std::vector<Diagnostic> items_;
};

enum class AssetKind : uint8_t {Auto,Skip,Json,Png,Text,Atlas,Localization,Save,Pack};
std::string_view assetKindName(AssetKind);
std::optional<AssetKind> parseAssetKind(std::string_view);
// Glob over generic paths: '*' and '?' stay inside one folder, '**' crosses
// folders. A pattern without '/' matches the file name in any folder.
bool globMatch(std::string_view pattern,std::string_view path);

struct ValidationOptions {
    size_t maxFileBytes=64u*1024*1024;   // JSON, text and PNG
    size_t maxPackBytes=512u*1024*1024;
    unsigned maxJsonDepth=256;
    uint32_t maxImageSide=16384;
    uint64_t maxImagePixels=64ull*1024*1024;
    bool checkReferences=true;           // relative asset paths inside JSON strings
    bool includeHidden=false;            // folders and files starting with '.'
};

// Byte-level checks shared with hot reload. They report and never throw.
std::optional<Json> parseJson(std::string_view text,const std::filesystem::path& file,Diagnostics& out,
                              unsigned maxDepth=256);
std::optional<Sprite> decodePng(std::span<const uint8_t> bytes,const std::filesystem::path& file,Diagnostics& out,
                                const ValidationOptions& options={});
bool validUtf8(std::string_view text,size_t* errorOffset=nullptr);
// Content checks shared by the doctor and hot reload.
void validateAtlas(const Json& rows,Size image,const std::filesystem::path& file,Diagnostics& out);
void validateLocalization(const Json& dictionary,const std::filesystem::path& file,Diagnostics& out);

class ValidationContext {
public:
    ValidationContext(const std::filesystem::path& file,const std::filesystem::path& display,
                      const std::filesystem::path& root,Diagnostics& out):
        file_(file),display_(display),root_(root),out_(out) {}
    const std::filesystem::path& file() const {return file_;}
    const std::filesystem::path& display() const {return display_;}
    const std::filesystem::path& root() const {return root_;}
    Diagnostic& report(const DiagnosticCode& code,std::string message,std::string pointer={},Json context=Json::object());
    Diagnostics& diagnostics() {return out_;}
private:
    const std::filesystem::path& file_;
    const std::filesystem::path& display_;
    const std::filesystem::path& root_;
    Diagnostics& out_;
};
using JsonRule=std::function<void(const Json&,ValidationContext&)>;

struct ValidationResult {
    size_t files=0,skipped=0;
    Diagnostics diagnostics;
    bool failed(Severity threshold=Severity::Error) const {return diagnostics.failed(threshold);}
};

// Static checks for an asset tree. Traversal is sorted by generic path and
// does not follow symbolic links, so the same tree always gives the same report.
class Validator {
public:
    explicit Validator(ValidationOptions options={}):options_(options) {}
    // The first matching kind rule wins over the automatic detection.
    Validator& kind(std::string glob,AssetKind kind);
    Validator& ignore(std::string glob);
    // Extra checks for JSON files that parsed. Runs after the built-in checks.
    Validator& rule(std::string glob,JsonRule rule);
    const ValidationOptions& options() const {return options_;}
    // Kind from rules and extension. Auto is refined from content during checks.
    AssetKind classify(const std::filesystem::path& relative) const;
    bool ignored(const std::filesystem::path& relative) const;
    // Files are checked against their parent folder, folders against themselves.
    ValidationResult run(std::span<const std::filesystem::path> inputs) const;
    ValidationResult run(const std::filesystem::path& input) const {return run(std::span(&input,1));}
    // Checks one snapshot of a file. `root` anchors display names and references.
    void check(const std::filesystem::path& file,const std::filesystem::path& root,
               std::span<const uint8_t> bytes,Diagnostics& out) const;
    void check(const std::filesystem::path& file,const std::filesystem::path& root,Diagnostics& out) const;
private:
    struct KindRule {std::string glob;AssetKind kind;};
    struct CustomRule {std::string glob;JsonRule fn;};
    ValidationOptions options_;
    std::vector<KindRule> kinds_;
    std::vector<std::string> ignores_;
    std::vector<CustomRule> rules_;
};
} // namespace px
