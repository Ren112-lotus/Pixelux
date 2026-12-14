#pragma once
#include <pixelux/canvas.hpp>
#include <memory>
#include <optional>

namespace px {
struct Sound {
    static constexpr int sampleRate=48000;
    std::vector<float> stereo; // 48 kHz interleaved PCM
    size_t frames() const {return stereo.size()/2;}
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
    void collect(); // free completed clips and join finished streaming workers
    void mix(std::span<float> interleavedStereo);
    uint64_t renderedFrames() const;
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};
} // namespace px
