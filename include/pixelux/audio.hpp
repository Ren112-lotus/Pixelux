#pragma once
#include <pixelux/canvas.hpp>
#include <memory>
#include <optional>

namespace px {
struct Sound {
    static constexpr int sampleRate=48000;
    std::vector<float> stereo; // 48 kHz interleaved PCM
    size_t frames() const {return stereo.size()/2;}
    size_t memoryBytes() const {return stereo.size()*sizeof(float);}
    static Sound load(const std::filesystem::path& file);
    static Sound tone(float hz,float seconds,float amplitude=.2f);
    void saveWav(const std::filesystem::path& file) const;
};
enum class Bus { Music, Effects, Ambient, Interface };
struct Play {
    Bus bus=Bus::Effects;
    float volume=1,pan=0,pitch=1;
    bool loop=false;
    std::optional<Vec2> position;
    float range=320; // linear attenuation to silence in world pixels
    float fadeIn=0;
    float reverb=0,occlusion=0; // send and obstruction, 0..1
    float lowpass=24000;
};
struct Room {
    float wet=0,decay=1.5f,damping=.38f,preDelay=.012f;
    static Room forest() {return {.18f,.65f,.72f,.006f};}
    static Room cave() {return {.6f,3.1f,.30f,.042f};}
    static Room hall() {return {.36f,2.2f,.45f,.022f};}
};
struct AudioMeter {
    float left=0,right=0,rms=0;
    size_t voices=0;
    uint64_t clipped=0;
};
struct AcousticWall {
    Rect bounds;
    float absorption=.7f;
};
// Calculate once per game update. Overlapping barriers compound transmission.
float obstruction(Vec2 listener,Vec2 emitter,std::span<const AcousticWall> walls);
struct AmbientZone {
    Rect bounds{};
    float falloff=48;
    float weight(Vec2 listener) const;
};
struct Voice {
    uint64_t id=0;
    explicit operator bool() const { return id!=0; }
    bool operator==(const Voice&) const =default;
};
enum class AudioDevice { Default, Null };

// Device startup is explicit. The same stereo mixer can render offline.
// Keep decoded sounds immutable. A stream decodes ahead on its own worker.
class Audio {
public:
    explicit Audio(size_t maxVoices=64);
    ~Audio();
    Audio(const Audio&)=delete;
    Audio& operator=(const Audio&)=delete;
    void open(AudioDevice device=AudioDevice::Default);
    void close();
    bool opened() const;
    Voice play(std::shared_ptr<const Sound> sound,Play options={});
    Voice stream(const std::filesystem::path& file,Play options={.bus=Bus::Music,.loop=true});
    bool playing(Voice voice) const;
    void pause(Voice voice,bool paused=true);
    void stop(Voice voice,float fadeOut=0);
    void stopAll();
    void gain(Voice voice,float volume,float seconds=0);
    void gain(Bus bus,float volume);
    void master(float volume);
    void listener(Vec2 position);
    void locate(Voice voice,std::optional<Vec2> position);
    void filter(Voice voice,float occlusion,float lowpass=24000);
    void send(Voice voice,float reverb);
    void room(Room);
    AudioMeter meter() const;
    Voice crossfade(Voice from,std::shared_ptr<const Sound> next,float seconds,
                    Play options={.bus=Bus::Music,.loop=true});
    Voice crossfade(Voice from,const std::filesystem::path& next,float seconds,
                    Play options={.bus=Bus::Music,.loop=true});
    // Equal-length loops start on the same sample, or none start if capacity is insufficient.
    std::vector<Voice> stems(std::span<const std::shared_ptr<const Sound>> clips,
                             std::span<const float> gains,Bus bus=Bus::Music);
    void collect(); // free completed clips and join finished streaming workers
    void mix(std::span<float> interleavedStereo);
    uint64_t renderedFrames() const;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
} // namespace px
