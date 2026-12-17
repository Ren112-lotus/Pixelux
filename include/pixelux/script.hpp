#pragma once
#include <pixelux/data.hpp>
#include <pixelux/input.hpp>

namespace px {
struct ScriptEvent { std::string name; Json data; };

// Trusted, text-only game code. Each Script owns a private Lua state. Calls
// cross the boundary as JSON values, not pointers to components or the VM.
class Script {
public:
    using Native=std::function<Json(const Json& args)>;
    explicit Script(int instructionBudget=500000,uint32_t seed=0);
    explicit Script(const InputTape&,int instructionBudget=500000);
    explicit Script(const ActionTape&,int instructionBudget=500000);
    ~Script();
    Script(const Script&)=delete;
    Script& operator=(const Script&)=delete;
    void bind(std::string name,Native fn);
    void load(std::string_view text,std::string_view label="game");
    void file(const std::filesystem::path&);
    bool has(std::string_view function) const;
    Json call(std::string_view name,const Json& args=Json::array());
    // Calls Lua update(dt) with px.action, px.getPosition, px.setPosition,
    // px.spawn, px.despawn and px.emit bound to this world for that call only.
    void tick(World& world,const ActionMap& actions,float dt);
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
} // namespace px
