#pragma once
#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

namespace px {
// 64-bit FNV-1a for comparing simulation state between two runs of the
// same binary. Feed members one at a time, never a whole struct, so that
// padding bytes stay out of the digest. Floats are hashed by bit pattern.
class StateHash {
public:
    constexpr StateHash& bytes(const unsigned char* data,size_t count) {
        for(size_t i=0;i<count;++i) { value_^=data[i]; value_*=0x100000001b3ull; }
        return *this;
    }
    template<class T> requires (sizeof(T)<=sizeof(uint64_t) &&
        (std::is_integral_v<T> || std::is_enum_v<T> || std::is_same_v<T,float> || std::is_same_v<T,double>))
    constexpr StateHash& add(T value) {
        uint64_t bits=0;
        if constexpr(std::is_enum_v<T>) bits=uint64_t(std::underlying_type_t<T>(value));
        else if constexpr(std::is_same_v<T,float>) bits=std::bit_cast<uint32_t>(value);
        else if constexpr(std::is_same_v<T,double>) bits=std::bit_cast<uint64_t>(value);
        else bits=uint64_t(value);
        for(size_t i=0;i<sizeof(T);++i) { value_^=(bits>>(8*i))&0xff; value_*=0x100000001b3ull; }
        return *this;
    }
    constexpr StateHash& add(std::string_view text) {
        add(uint64_t(text.size()));
        for(unsigned char c:text) { value_^=c; value_*=0x100000001b3ull; }
        return *this;
    }
    template<class... T> constexpr StateHash& all(const T&... values) {
        (add(values),...);
        return *this;
    }
    constexpr uint64_t value() const {return value_;}
    std::string hex() const {
        constexpr char digits[]="0123456789abcdef";
        std::string text(16,'0');
        for(int i=0;i<16;++i) text[size_t(15-i)]=digits[(value_>>(4*i))&15];
        return text;
    }
private:
    uint64_t value_=0xcbf29ce484222325ull;
};
} // namespace px
