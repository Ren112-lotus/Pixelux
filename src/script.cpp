#include <pixelux/script.hpp>
#include <pixelux/tape.hpp>
#include <fstream>
#include <limits>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

namespace px {
namespace {
struct LuaClose {void operator()(lua_State* state) const {lua_close(state);}};
using State=std::unique_ptr<lua_State,LuaClose>;
struct Stack {
    lua_State* state;
    int size;
    explicit Stack(lua_State* s):state(s),size(lua_gettop(s)) {}
    ~Stack(){ lua_settop(state,size); }
};
void success(lua_State* s,int result) {
    if(result==LUA_OK) return;
    const char* err=lua_tostring(s,-1);
    throw std::runtime_error(err?err:"Lua call failed");
}
void checkSpace(lua_State* s,int depth) {
    if(depth>=32 || !lua_checkstack(s,6)) throw std::length_error("Script value is too deeply nested");
}
void push(lua_State* s,const Json& value,int depth=0) {
    checkSpace(s,depth);
    if(value.is_null()) lua_pushnil(s);
    else if(value.is_boolean()) lua_pushboolean(s,value.get<bool>());
    else if(value.is_number_integer()) {
        if(value.is_number_unsigned() && value.get<uint64_t>()>uint64_t(std::numeric_limits<lua_Integer>::max()))
            throw std::overflow_error("Lua integer overflow");
        lua_pushinteger(s,value.get<lua_Integer>());
    } else if(value.is_number_float()) lua_pushnumber(s,value.get<double>());
    else if(value.is_string()) {
        auto& text=value.get_ref<const std::string&>();
        lua_pushlstring(s,text.data(),text.size());
    } else if(value.is_array()) {
        lua_createtable(s,int(value.size()),0);
        lua_Integer n=0;
        for(auto& element:value) {push(s,element,depth+1);lua_rawseti(s,-2,++n);}
    } else if(value.is_object()) {
        lua_createtable(s,0,int(value.size()));
        for(auto& [key,v]:value.items()) {
            lua_pushlstring(s,key.data(),key.size());
            push(s,v,depth+1);
            lua_rawset(s,-3);
        }
    } else throw std::invalid_argument("Unsupported Lua argument");
}
std::string stringAt(lua_State* s,int slot) {
    size_t length=0;
    const char* bytes=lua_tolstring(s,slot,&length);
    return {bytes,length};
}
Json read(lua_State* s,int index,int& remaining,int depth=0) {
    checkSpace(s,depth);
    if(--remaining<0) throw std::length_error("Too many Lua values");
    index=lua_absindex(s,index);
    switch(lua_type(s,index)) {
    case LUA_TNIL: return nullptr;
    case LUA_TBOOLEAN: return lua_toboolean(s,index)!=0;
    case LUA_TNUMBER:
        if(lua_isinteger(s,index)) return lua_tointeger(s,index);
        if(!std::isfinite(lua_tonumber(s,index))) throw std::domain_error("Non-finite Lua number");
        return lua_tonumber(s,index);
    case LUA_TSTRING: return stringAt(s,index);
    case LUA_TTABLE: {
        Json object=Json::object(),array=Json::array();
        size_t size=lua_rawlen(s,index);
        size_t numeric=0;
        lua_pushnil(s);
        while(lua_next(s,index)) {
            if(lua_isinteger(s,-2)) {
                auto i=lua_tointeger(s,-2);
                if(i<1 || uint64_t(i)>size || i>65536) throw std::invalid_argument("Sparse Lua array");
                ++numeric;
                array[size_t(i-1)]=read(s,-1,remaining,depth+1);
            } else if(lua_type(s,-2)==LUA_TSTRING) {
                auto key=stringAt(s,-2);
                object[key]=read(s,-1,remaining,depth+1);
            } else throw std::invalid_argument("Invalid Lua key");
            lua_pop(s,1);
        }
        if(numeric && (!object.empty() || numeric!=size)) throw std::invalid_argument("Mixed or sparse Lua array");
        return numeric?std::move(array):std::move(object);
    }
    default: throw std::invalid_argument("Expected a Lua table or scalar");
    }
}
void budget(lua_State* s,lua_Debug*) {luaL_error(s,"Pixelux Lua instruction limit exceeded");}
// Preserve Lua's algorithm and explicit two-integer reseeding. With no
// arguments, restart the session stream instead of consulting the clock.
int randomseed(lua_State* s) {
    if(lua_gettop(s)==0) lua_pushvalue(s,lua_upvalueindex(2));
    lua_pushvalue(s,lua_upvalueindex(1));
    lua_insert(s,1);
    lua_call(s,lua_gettop(s)-1,LUA_MULTRET);
    return lua_gettop(s);
}
}
struct Script::Impl {
    int limit;
    uint32_t seed;
    State state;
    bool running=false;
    World* world=nullptr;
    const ActionMap* actions=nullptr;
    std::map<std::string,Native> callbacks;
    Impl(int count,uint32_t initial):limit(count),seed(initial) {}
    struct Guard {
        Impl& self;
        explicit Guard(Impl& s):self(s) {
            if(s.running) throw std::logic_error("Cannot reenter this script");
            s.running=true;
        }
        ~Guard(){self.running=false;}
    };
    World& current() {
        if(!world) throw std::logic_error("World binding is only available in update()");
        return *world;
    }
    Entity lookup(const Json& a) {
        auto e=current().named(a.at(0).get<std::string>());
        if(!e) throw std::out_of_range("Unknown entity");
        return e;
    }
    static int invoke(lua_State* s) {
        auto* callback=static_cast<Native*>(lua_touserdata(s,lua_upvalueindex(1)));
        try {
            Json args=Json::array();
            int count=lua_gettop(s),remaining=65536;
            for(int i=1;i<=count;++i) args.push_back(read(s,i,remaining));
            push(s,(*callback)(args));
            return 1;
        } catch(const std::exception& e) {lua_pushstring(s,e.what());}
          catch(...) {lua_pushliteral(s,"Unknown native error");}
        // Do not jump across any active C++ exception handler or RAII objects.
        return lua_error(s);
    }
    void install(lua_State* s) {
        lua_newtable(s);
        for(auto& [name,fn]:callbacks) {
            lua_pushlightuserdata(s,&fn);
            lua_pushcclosure(s,&invoke,1);
            lua_setfield(s,-2,name.c_str());
        }
        lua_setglobal(s,"px");
    }
    State fresh() {
        State vm(luaL_newstate());
        if(!vm) throw std::bad_alloc();
        auto* s=vm.get();
        for(auto [key,fn]:std::initializer_list<std::pair<const char*,lua_CFunction>>{
              {"_G",luaopen_base},{"math",luaopen_math},{"string",luaopen_string},
              {"table",luaopen_table},{"utf8",luaopen_utf8}}) {
            luaL_requiref(s,key,fn,true);
            lua_pop(s,1);
        }
        lua_getglobal(s,"math");
        lua_getfield(s,-1,"randomseed");
        lua_pushinteger(s,seed);
        lua_pushcclosure(s,randomseed,2);
        lua_pushvalue(s,-1);
        lua_setfield(s,-3,"randomseed");
        success(s,lua_pcall(s,0,0,0));
        lua_pop(s,1);
        for(auto name:{"load","dofile","loadfile","collectgarbage","pcall","xpcall","setmetatable"}) {
            lua_pushnil(s);lua_setglobal(s,name);
        }
        install(s);
        return vm;
    }
};
Script::Script(const InputTape& tape,int instructions):Script(instructions,tape.info().seed) {}
Script::Script(const ActionTape& tape,int instructions):Script(instructions,tape.seed()) {}
Script::Script(int instructions,uint32_t seed):p_(std::make_unique<Impl>(instructions,seed)) {
    if(instructions<1) throw std::invalid_argument("Expected a positive execution budget");
    bind("action",[this](const Json& a) {
        p_->current();
        auto state=(*p_->actions)[a.at(0).get<std::string>()];
        return Json{{"value",state.value},{"down",state.down},{"pressed",state.pressed},{"released",state.released}};
    });
    bind("getPosition",[this](const Json& a) {
        return Json(p_->current().get<Transform>(p_->lookup(a)).position);
    });
    bind("setPosition",[this](const Json& a)->Json {
        p_->current().get<Transform>(p_->lookup(a)).position=a.at(1).get<Vec2>();
        return nullptr;
    });
    bind("spawn",[this](const Json& a)->Json {
        auto name=a.at(0).get<std::string>();
        if(name.empty() || p_->current().named(name)) throw std::invalid_argument("Expected a unique entity name");
        p_->current().create(name,Transform{a.size()>1?a.at(1).get<Vec2>():Vec2{}});
        return name;
    });
    bind("despawn",[this](const Json& a)->Json {return p_->current().destroy(p_->lookup(a));});
    bind("emit",[this](const Json& a)->Json {
        p_->current().events.post(ScriptEvent{a.at(0).get<std::string>(),a.size()>1?a.at(1):Json(nullptr)});
        return nullptr;
    });
    p_->state=p_->fresh();
}
Script::~Script()=default;
void Script::bind(std::string name,Native fn) {
    if(p_->running || !fn || name.empty() || name.find('\0')!=std::string::npos)
        throw std::invalid_argument("Invalid script binding");
    p_->callbacks.insert_or_assign(std::move(name),std::move(fn));
    if(p_->state) p_->install(p_->state.get());
}
void Script::load(std::string_view source,std::string_view label) {
    Impl::Guard guard(*p_);
    auto next=p_->fresh();
    auto* s=next.get();
    success(s,luaL_loadbufferx(s,source.data(),source.size(),std::string(label).c_str(),"t"));
    lua_sethook(s,budget,LUA_MASKCOUNT,p_->limit);
    success(s,lua_pcall(s,0,0,0));
    lua_sethook(s,nullptr,0,0);
    p_->state=std::move(next);
}
void Script::file(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);
    if(!input) throw std::runtime_error("Cannot open Lua script");
    load(std::string((std::istreambuf_iterator<char>(input)),{}));
}
bool Script::has(std::string_view name) const {
    auto* s=p_->state.get();
    Stack stack(s);
    return lua_getglobal(s,std::string(name).c_str())==LUA_TFUNCTION;
}
Json Script::call(std::string_view name,const Json& args) {
    if(!args.is_array() || args.size()>256) throw std::invalid_argument("Expected at most 256 arguments");
    Impl::Guard guard(*p_);
    auto* s=p_->state.get();
    Stack stack(s);
    if(lua_getglobal(s,std::string(name).c_str())!=LUA_TFUNCTION) throw std::out_of_range("No such Lua function");
    for(auto& arg:args) push(s,arg);
    lua_sethook(s,budget,LUA_MASKCOUNT,p_->limit);
    int result=lua_pcall(s,int(args.size()),1,0);
    lua_sethook(s,nullptr,0,0);
    success(s,result);
    int remaining=65536;
    return read(s,-1,remaining);
}
void Script::tick(World& w,const ActionMap& in,float dt) {
    if(p_->running) throw std::logic_error("Recursive script update");
    p_->world=&w; p_->actions=&in;
    struct Reset {Impl& p;~Reset(){p.world=nullptr;p.actions=nullptr;}} reset{*p_};
    call("update",Json::array({dt}));
}
} // namespace px
