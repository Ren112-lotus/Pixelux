#include <pixelux/condition.hpp>
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <variant>

namespace px {
struct Condition::Node {
    enum Kind {Literal,Path,Changed,Rose,Fell,Not,And,Or,Compare} kind=Literal;
    enum Op {Equal,Different,Less,LessEqual,Greater,GreaterEqual} op=Equal;
    Json literal;
    std::vector<std::variant<std::string,size_t>> path;
    std::string spelling; // of the path, for error messages
    std::shared_ptr<const Node> a,b;
};
namespace {
bool truthy(const Json& v) {
    if(v.is_boolean()) return v.get<bool>();
    if(v.is_null()) return false;
    if(v.is_number()) return v.get<double>()!=0;
    if(v.is_string()) return !v.get_ref<const std::string&>().empty();
    return !v.empty();
}
} // namespace

namespace {
struct Parser {
    using N=Condition::Node;
    std::string_view text;
    size_t at=0;
    std::vector<std::string>& fields;
    int depth=0;
    [[noreturn]] void fail(const std::string& what) const {
        throw std::invalid_argument("Condition column "+std::to_string(at+1)+": "+what);
    }
    void space() {while(at<text.size() && (text[at]==' ' || text[at]=='\t')) ++at;}
    bool take(std::string_view token) {
        space();
        if(text.substr(at,token.size())!=token) return false;
        at+=token.size();
        return true;
    }
    static bool letter(char c) {return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
    static bool digit(char c) {return c>='0'&&c<='9';}
    std::string word() {
        const auto start=at;
        while(at<text.size() && (letter(text[at]) || digit(text[at]))) ++at;
        return std::string(text.substr(start,at-start));
    }
    std::shared_ptr<N> path() {
        space();
        const auto start=at;
        if(at>=text.size() || !letter(text[at])) fail("expected a field name");
        auto node=std::make_shared<N>();
        node->kind=N::Path;
        node->path.emplace_back(word());
        while(at<text.size()) {
            if(text[at]=='.') {
                ++at;
                if(at>=text.size() || !letter(text[at])) fail("expected a member name after '.'");
                node->path.emplace_back(word());
            } else if(text[at]=='[') {
                ++at;
                size_t index=0;
                const auto [end,error]=std::from_chars(text.data()+at,text.data()+text.size(),index);
                if(error!=std::errc{}) fail("expected an array index");
                at=size_t(end-text.data());
                if(!take("]")) fail("expected ']'");
                node->path.emplace_back(index);
            } else break;
        }
        node->spelling=std::string(text.substr(start,at-start));
        const auto& field=std::get<std::string>(node->path.front());
        if(std::find(fields.begin(),fields.end(),field)==fields.end()) fields.push_back(field);
        return node;
    }
    std::shared_ptr<N> literal(Json value) {
        auto node=std::make_shared<N>();
        node->literal=std::move(value);
        return node;
    }
    std::shared_ptr<N> operand() {
        space();
        if(at>=text.size()) fail("expected a value");
        const char c=text[at];
        if(c=='(') {
            ++at;
            auto inner=either();
            if(!take(")")) fail("expected ')'");
            return inner;
        }
        if(c=='"' || c=='\'') {
            const auto close=text.find(c,at+1);
            if(close==std::string_view::npos) fail("unterminated string");
            auto node=literal(std::string(text.substr(at+1,close-at-1)));
            at=close+1;
            return node;
        }
        if(digit(c) || c=='-' || c=='+' || c=='.') {
            // from_chars would also read "inf" and "nan" after a sign.
            const auto first=at+(c=='-' || c=='+');
            if(first>=text.size() || !(digit(text[first]) || text[first]=='.')) fail("expected a number");
            double value=0;
            const auto [end,error]=std::from_chars(text.data()+at+(c=='+'),text.data()+text.size(),value);
            if(error!=std::errc{} || !std::isfinite(value)) fail("expected a number");
            at=size_t(end-text.data());
            return literal(value);
        }
        if(!letter(c)) fail("expected a value");
        const auto start=at;
        const auto name=word();
        if(name=="true") return literal(true);
        if(name=="false") return literal(false);
        if(name=="null") return literal(nullptr);
        const auto kind=name=="changed"?N::Changed:name=="rose"?N::Rose:name=="fell"?N::Fell:N::Literal;
        space();
        if(kind!=N::Literal && at<text.size() && text[at]=='(') {
            ++at;
            auto node=std::make_shared<N>();
            node->kind=kind;
            node->a=path();
            if(!take(")")) fail("expected ')'");
            return node;
        }
        at=start;
        return path();
    }
    std::shared_ptr<N> comparison() {
        auto left=operand();
        static constexpr std::pair<std::string_view,N::Op> ops[]={
            {"==",N::Equal},{"!=",N::Different},{"<=",N::LessEqual},{">=",N::GreaterEqual},
            {"<",N::Less},{">",N::Greater}};
        for(const auto& [token,op]:ops) if(take(token)) {
            auto node=std::make_shared<N>();
            node->kind=N::Compare;
            node->op=op;
            node->a=std::move(left);
            node->b=operand();
            return node;
        }
        return left;
    }
    std::shared_ptr<N> negation() {
        space();
        if(at<text.size() && text[at]=='!' && text.substr(at,2)!="!=") {
            ++at;
            auto node=std::make_shared<N>();
            node->kind=N::Not;
            node->a=negation();
            return node;
        }
        return comparison();
    }
    std::shared_ptr<N> chain(N::Kind kind,std::string_view token,std::shared_ptr<N>(Parser::*next)()) {
        auto left=(this->*next)();
        while(take(token)) {
            auto node=std::make_shared<N>();
            node->kind=kind;
            node->a=std::move(left);
            node->b=(this->*next)();
            left=std::move(node);
        }
        return left;
    }
    std::shared_ptr<N> both() {return chain(N::And,"&&",&Parser::negation);}
    std::shared_ptr<N> either() {
        if(++depth>32) fail("nested too deeply");
        auto node=chain(N::Or,"||",&Parser::both);
        --depth;
        return node;
    }
};

const Json& resolve(const Condition::Node& node,const Json& state) {
    const Json* value=&state;
    for(const auto& step:node.path) {
        if(const auto* name=std::get_if<std::string>(&step)) {
            if(!value->is_object() || !value->contains(*name))
                throw std::invalid_argument("Condition: "+node.spelling+" has no member "+*name);
            value=&value->at(*name);
        } else {
            const auto index=std::get<size_t>(step);
            if(!value->is_array() || index>=value->size())
                throw std::invalid_argument("Condition: "+node.spelling+" has no element "+std::to_string(index));
            value=&value->at(index);
        }
    }
    return *value;
}
// The present state is checked strictly. The one before may lack the place
// that a guard such as "reach != null && changed(reach.kind)" protects, and
// counts as null there.
const Json& before(const Condition::Node& node,const Json& state) {
    static const Json none;
    const Json* value=&state;
    for(const auto& step:node.path) {
        if(const auto* name=std::get_if<std::string>(&step)) {
            if(!value->is_object() || !value->contains(*name)) return none;
            value=&value->at(*name);
        } else {
            const auto index=std::get<size_t>(step);
            if(!value->is_array() || index>=value->size()) return none;
            value=&value->at(index);
        }
    }
    return *value;
}
Json evaluate(const Condition::Node& node,const Json& state,const Json* previous) {
    using N=Condition::Node;
    switch(node.kind) {
    case N::Literal: return node.literal;
    case N::Path: return resolve(node,state);
    case N::Changed: return previous && resolve(*node.a,state)!=before(*node.a,*previous);
    case N::Rose: return previous && truthy(resolve(*node.a,state)) && !truthy(before(*node.a,*previous));
    case N::Fell: return previous && !truthy(resolve(*node.a,state)) && truthy(before(*node.a,*previous));
    case N::Not: return !truthy(evaluate(*node.a,state,previous));
    case N::And: return truthy(evaluate(*node.a,state,previous)) && truthy(evaluate(*node.b,state,previous));
    case N::Or: return truthy(evaluate(*node.a,state,previous)) || truthy(evaluate(*node.b,state,previous));
    case N::Compare: break;
    }
    const auto a=evaluate(*node.a,state,previous),b=evaluate(*node.b,state,previous);
    if(node.op==N::Equal) return a==b;
    if(node.op==N::Different) return a!=b;
    // null is "not there yet", so an ordered test against it is simply false.
    if(a.is_null() || b.is_null()) return false;
    if(!((a.is_number() && b.is_number()) || (a.is_string() && b.is_string())))
        throw std::invalid_argument("Condition: < and > need two numbers or two strings");
    switch(node.op) {
    case N::Less: return a<b;
    case N::LessEqual: return a<=b;
    case N::Greater: return a>b;
    default: return a>=b;
    }
}
} // namespace

Condition::Condition(std::string_view text):text_(text) {
    if(text.size()>4096) throw std::length_error("Condition is longer than 4096 characters");
    Parser parser{text,0,fields_};
    root_=parser.either();
    parser.space();
    if(parser.at!=text.size()) parser.fail("unexpected text");
}
Condition::~Condition()=default;
Condition::Condition(const Condition&)=default;
Condition& Condition::operator=(const Condition&)=default;
Condition::Condition(Condition&&) noexcept=default;
Condition& Condition::operator=(Condition&&) noexcept=default;
bool Condition::test(const Json& state,const Json* previous) const {
    return truthy(evaluate(*root_,state,previous));
}
} // namespace px
