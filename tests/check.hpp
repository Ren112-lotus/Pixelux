#pragma once
#include <iostream>
#include <stdexcept>
#include <string>
#include <cmath>
#include <filesystem>
#include <chrono>
#include <thread>

namespace test {
inline int assertions=0;
inline void check(bool condition,const char* expr,const char* file,int line) {
    ++assertions;
    if(!condition) throw std::runtime_error(std::string(file)+"("+std::to_string(line)+"): "+expr);
}
template<class F> int run(F fn) {
    try {
        fn();
        std::cout<<assertions<<" checks passed\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
inline bool near(float a,float b,float eps=.001f) { return std::abs(a-b)<=eps; }
struct Sandbox {
    std::filesystem::path path;
    explicit Sandbox(const std::string& suite) {
        path=std::filesystem::current_path()/("px-test-"+suite+"-"+
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if(!std::filesystem::create_directory(path)) throw std::runtime_error("Cannot create test directory");
    }
    Sandbox(const Sandbox&)=delete;
    ~Sandbox() {
        std::error_code ec;
        std::filesystem::remove_all(path,ec);
    }
};
}
#define CHECK(...) ::test::check(bool((__VA_ARGS__)),#__VA_ARGS__,__FILE__,__LINE__)
#define REJECTS(...) do { bool rejected_=false; try { (void)(__VA_ARGS__); } catch(const std::exception&) {rejected_=true;} CHECK(rejected_); } while(0)
