#pragma once
#include <pixelux/headless.hpp>
#include <pixelux/inspect.hpp>
#include <pixelux/observation.hpp>
#include <pixelux/tape.hpp>
#include <iosfwd>

namespace px {
// A factory creates a fresh game and registers only its development controls.
// Callbacks may refer to the game by address. Validate before mutating it.
struct AgentGame {
    std::unique_ptr<Game> game;
    Config config;
    Observation state;
    // Additional input names alongside the standard InputTape members.
    std::map<std::string,std::function<void(Input&,const Json&)>> controls;
    std::map<std::string,std::function<void(const Json&)>> parameters;
    std::map<std::string,std::function<Json(const Json&)>> commands;
    // One line of help for a field, control, parameter or command, by name.
    // info returns them, so a caller need not read the game's source.
    std::map<std::string,std::string> notes;
    // Shapes for the current state, in capture pixels. Read-only, like a field.
    // Name every layer here with a short description. Captures draw the
    // layers that the request asks for with "debug".
    std::function<void(DebugDraw&)> debug;
    std::map<std::string,std::string> debugLayers;
};
using AgentFactory=std::function<AgentGame(const std::vector<std::string>& args,uint32_t seed)>;
struct AgentOptions {
    std::string app="Pixelux";
    std::vector<std::string> args;
    uint32_t seed=0;
    std::filesystem::path directory="."; // capture and tape files, no subpaths
    unsigned maxTicks=100000,maxSamples=4096;
    // events returns at most maxEvents rows. One request writes at most maxFrames images.
    unsigned maxEvents=256,maxFrames=64;
    // Optional desktop readback. Otherwise capture() returns the CPU canvas.
    std::function<Sprite(Game&,const Context&)> capture;
    std::string captureBackend="custom"; // name returned by info and capture
};

// Synchronous, paused at tick zero. No socket, shell or background reader.
// A reset first constructs and validates the replacement before swapping it in.
class Agent {
public:
    explicit Agent(AgentFactory,AgentOptions={});
    ~Agent();
    Json request(const Json&);
    // One flushed response per input line, including rejected requests.
    // Stops on quit or EOF. Only I/O failures terminate the stream with an error.
    int serve(std::istream&,std::ostream&);
    bool closed() const;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
Json agentHelp();
} // namespace px
