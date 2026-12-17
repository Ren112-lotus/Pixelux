#pragma once
#include <nlohmann/json.hpp>
#include <istream>
#include <set>
#include <stdexcept>

namespace px::detail {
// Consume the entire offending line so the next request is still readable.
inline bool readLine(std::istream& in,std::string& text,size_t limit) {
    text.clear();
    bool tooLong=false;
    char c;
    while(in.get(c)) {
        if(c=='\n') break;
        if(text.size()==limit) tooLong=true;
        else text.push_back(c);
    }
    if(in.bad()) throw std::runtime_error("Cannot read JSON Lines stream");
    if(tooLong) throw std::length_error("JSON line too long");
    return !in.eof() || !text.empty();
}
inline nlohmann::json parseObject(const std::string& line) {
    using Json=nlohmann::json;
    using Event=Json::parse_event_t;
    std::vector<std::set<std::string>> keys;
    auto value=Json::parse(line,[&](int depth,Event event,Json& node) {
        if(depth>64) throw std::length_error("JSON nesting exceeds 64 levels");
        if(event==Event::object_start) keys.emplace_back();
        if(event==Event::object_end) keys.pop_back();
        if(event==Event::key && !keys.back().insert(node.get<std::string>()).second)
            throw std::invalid_argument("Duplicate JSON key");
        return true;
    });
    if(!value.is_object()) throw std::invalid_argument("Expected a JSON object");
    return value;
}
} // namespace px::detail
