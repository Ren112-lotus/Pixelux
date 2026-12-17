#pragma once
#include <pixelux/data.hpp>
#include <memory>
#include <string>
#include <vector>

namespace px {
// A read-only test over one observed state, written as text:
//
//   collision.dummyHit == true        hits >= 3 && pose != "idle"
//   changed(hits)                     !grounded || velocity[1] < -40
//
// A path starts with a registered field and descends with .member or
// [index]. Operands are paths, numbers, true, false, null and strings in
// single or double quotes. Numbers compare by value. < <= > >= accept two
// numbers or two strings. A path on its own is true for true, a non-zero
// number and a non-empty string, array or object.
//
// changed(path), rose(path) and fell(path) compare with the state of the
// previous update: any difference, false to true, and true to false.
// A place that the previous state lacks counts as null there, so a guard
// on the present state is enough: reach != null && changed(reach.kind).
//
// A path that names no member throws, so that a spelling mistake cannot
// pass as "never matched". Test for null before descending into a member
// that is not always there: dummy != null && dummy.x > 40.
class Condition {
public:
    explicit Condition(std::string_view text);
    ~Condition();
    Condition(const Condition&);
    Condition& operator=(const Condition&);
    Condition(Condition&&) noexcept;
    Condition& operator=(Condition&&) noexcept;
    // Top-level fields that test() reads, in order of first use.
    const std::vector<std::string>& fields() const {return fields_;}
    const std::string& text() const {return text_;}
    // Without a previous state changed, rose and fell are false.
    bool test(const Json& state,const Json* previous=nullptr) const;
    struct Node; // parsed form, private to the implementation
private:
    std::shared_ptr<const Node> root_;
    std::vector<std::string> fields_;
    std::string text_;
};
} // namespace px
