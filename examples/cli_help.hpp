#pragma once
#include <pixelux/data.hpp>
#include <pixelux/version.hpp>
#include <iostream>
#include <set>
#include <string_view>

// Keep the human and JSON forms together. This file ships with the examples.
namespace px::cli {
inline Json describe(std::string_view usage) {
    std::set<std::string_view> flags{"--help","--help-json"};
    for(size_t i=usage.find("--");i!=usage.npos;i=usage.find("--",i+2)) {
        const auto end=usage.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-",i+2);
        if(end!=i+2) flags.insert(usage.substr(i,end-i));
    }
    return {{"tool",usage.substr(0,usage.find_first_of(" \n"))},{"version",versionString},
            {"usage",usage},{"options",flags}};
}
inline bool help(std::string_view flag,std::string_view usage) {
    if(flag=="--help-json") std::cout<<describe(usage).dump()<<'\n';
    else if(flag=="--help") std::cout<<usage<<"Use --help-json for machine-readable help.\n";
    else return false;
    return true;
}
} // namespace px::cli
