#include "ui_internal.hpp"
#include <charconv>

namespace px {
namespace {
void validateInk(Ink ink) {
    if(!(std::abs(ink.amplitude)<=4096 && std::abs(ink.speed)<=4096))
        throw std::invalid_argument("Invalid glyph effect");
}
}
RichText& RichText::text(std::string_view s,Ink ink) {
    validateInk(ink);
    if(!s.empty()) spans_.push_back({std::string(s),{},{},ink});
    return *this;
}
RichText& RichText::icon(std::shared_ptr<const Sprite> s,Size size,Ink ink) {
    validateInk(ink);
    if(!s||size.w<0||size.h<0||size.w>4096||size.h>4096)
        throw std::invalid_argument("Invalid inline icon");
    ui_detail::validateSprite(*s);
    spans_.push_back({{},std::move(s),size,ink});
    return *this;
}
RichText RichText::parse(std::string_view src,const IconResolver& resolve) {
    RichText out;
    Ink ink;
    std::vector<std::pair<std::string_view,Ink>> stack;
    while(!src.empty()) {
        size_t pos=src.find('[');
        out.text(src.substr(0,pos),ink);
        if(pos==src.npos) break;
        src.remove_prefix(pos+1);
        if(src.starts_with('[')) {out.text("[",ink);src.remove_prefix(1);continue;}
        auto end=src.find(']');
        if(end==src.npos) throw std::invalid_argument("Incomplete rich text tag");
        auto tag=src.substr(0,end);
        src.remove_prefix(end+1);
        if(tag=="br") out.text("\n",ink);
        else if(tag.starts_with("icon=")) {
            if(!resolve || tag.size()==5) throw std::invalid_argument("Missing icon resolver or name");
            out.icon(resolve(tag.substr(5)),{},ink);
        } else if(tag.starts_with('/')) {
            if(stack.empty()||stack.back().first!=tag.substr(1))
                throw std::invalid_argument("Mismatched rich text tags");
            ink=stack.back().second;
            stack.pop_back();
        } else {
            if(stack.size()>=32) throw std::length_error("Rich text nesting exceeds 32 levels");
            stack.emplace_back(tag.substr(0,tag.find('=')),ink);
            if(tag=="wave") ink.effect=TextEffect::Wave;
            else if(tag=="shake") ink.effect=TextEffect::Shake;
            else if(tag=="pulse") ink.effect=TextEffect::Pulse;
            else if(tag.starts_with("color=#") && tag.size()==13) {
                unsigned hex=0;
                auto last=tag.data()+tag.size();
                auto [p,ec]=std::from_chars(tag.data()+7,last,hex,16);
                if(ec!=std::errc{} || p!=last) throw std::invalid_argument("Invalid rich text color");
                ink.color=rgb(hex);
            } else throw std::invalid_argument("Unknown rich text tag");
        }
    }
    if(!stack.empty()) throw std::invalid_argument("Unclosed rich text tag");
    return out;
}
} // namespace px
