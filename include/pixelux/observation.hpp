#pragma once
#include <pixelux/application.hpp>
#include <pixelux/condition.hpp>
#include <pixelux/data.hpp>
#include <pixelux/hash.hpp>
#include <optional>

namespace px {
using HashParts=std::map<std::string,uint64_t,std::less<>>;
using Fields=std::vector<std::string>;

// Snapshots use local ids, never addresses or process-wide owner tokens.
// Register additional game-specific components as separate fields.
Json observeWorld(const World&);
struct Contact;
// Pass Physics2D::contacts() to inspect the latest tick's begin/end events.
// Standalone bodies have null entity IDs. Sensor/end events have no manifold.
Json observeContacts(std::span<const Contact>);
Json hashStrings(const HashParts&);
Fields traceFields(std::string_view commaSeparated);

// Register read-only callbacks once. Named parts can hash private state that
// should not appear in a trace. With no parts every field is hashed separately.
class Observation {
public:
    void field(std::string name,std::function<Json()> read);
    void world(std::string name,const World&);
    void part(std::string name,std::function<uint64_t()> hash);
    Fields names() const;
    void validate(const Fields& selection) const;
    Json read(const Fields& selection={}) const;
    HashParts hashes() const;
private:
    std::map<std::string,std::function<Json()>,std::less<>> fields_;
    std::map<std::string,std::function<uint64_t()>,std::less<>> parts_;
};

struct TraceOptions {
    std::filesystem::path trace,hash,verify;
    Fields fields;
    unsigned hashEvery=1;
    // A Condition. The trace keeps only the updates where it holds.
    // Hashes are written and verified for every update regardless.
    std::string when;
};
// Stream an existing reference using one row of lookahead. Supply every
// emitted checkpoint for a strict comparison, or use nextTick() to sample
// an app's state at the (possibly irregular) reference positions only.
class ReplayVerifier {
public:
    explicit ReplayVerifier(const std::filesystem::path& reference);
    ~ReplayVerifier();
    std::optional<uint64_t> nextTick() const;
    void compare(uint64_t tick,const HashParts&);
    bool ok() const; // no mismatch and every reference row has been consumed
    Json finish();   // counts missing rows, checks the rest of the file
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
// Streams one row at a time, comparing exactly the requested checkpoints.
// The Observation outlives the trace. Invoke sample() once per update (from
// Config::onTick, for instance). Always finish() to check EOF and write errors.
class ReplayTrace {
public:
    ReplayTrace(const Observation&,TraceOptions);
    ~ReplayTrace();
    void sample();
    Json finish();
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
// Compare two JSONL files of {"t":0,"actor":"0123456789abcdef",...} rows.
// Malformed files throw. A simulation mismatch returns a report with ok=false.
Json compareHashes(const std::filesystem::path& expected,const std::filesystem::path& actual);
} // namespace px
