#pragma once
#include <pixelux/data.hpp>
#include <pixelux/tape.hpp>

namespace px::detail {
// The wire representation of one Agent input is also a valid tape row.
struct InputCodec {
    static InputTape::State parse(const Json& row,size_t line);
    static Input decode(const Json& row);
};
}
