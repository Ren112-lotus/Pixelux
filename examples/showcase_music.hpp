#pragma once
#include <pixelux/runtime.hpp>
#include <numbers>

namespace showcase {
#ifdef PIXELUX_WITH_AUDIO
// Two original, equal-length phrases. Tails wrap into the start of each loop.
inline std::shared_ptr<const px::Sound> phrase(bool bells) {
    auto pcm=std::make_shared<px::Sound>();
    constexpr int hz=px::Sound::sampleRate;
    constexpr int frames=hz*12;
    pcm->stereo.resize(frames*2);
    auto note=[&](float start,int key,float pan,float volume) {
        const float freq=440.f*std::exp2((key-69)/12.f);
        int span=int(hz*(bells?3.1f:5.4f));
        for(int i=0;i<span;++i) {
            float t=float(i)/hz;
            float phase=2*std::numbers::pi_v<float>*freq*t;
            float envelope=(1-std::exp(-t*(bells?118:3)))*std::exp(-t*(bells?2.6f:.68f));
            float fade=std::min(1.f,(span-i)/(hz*.35f));
            float osc=std::sin(phase)+.29f*std::sin(phase*(bells?2.012f:2.002f));
            osc+=bells?.15f*std::sin(phase*4.05f)*std::exp(-6*t):.45f*std::sin(phase*1.003f);
            float v=osc*volume*envelope*fade;
            int n=(i+int(start*hz))%frames;
            pcm->stereo[n*2]+=v*(1-pan);
            pcm->stereo[n*2+1]+=v*(1+pan);
        }
    };
    if(bells) {
        constexpr int melody[]{76,81,83,88,0,83,81,76,74,78,81,83,0,86,81,78,
                               73,76,80,83,88,0,83,80,78,76,73,71,0,76,0,83};
        for(int i=0;i<32;++i) if(melody[i]) note(i*.375f,melody[i],.36f*std::sin(float(i)*2.3f),.107f);
    } else {
        constexpr int chords[][4]{{45,52,59,64},{38,45,54,61},{42,49,56,61},{40,47,54,59}};
        for(int i=0;i<4;++i) for(int j=0;j<4;++j)
            note(i*3.f+.13f*j,chords[i][j],(j-1.5f)*.21f,.065f);
    }
    return pcm;
}
struct Music {
    px::Audio audio{8};
    std::vector<px::Voice> layers;
    int space=0;
    bool playing=false;
    void room(int index) {
        space=index;
        constexpr std::array<px::Room(*)(),3> presets{px::Room::forest,px::Room::hall,px::Room::cave};
        audio.room(presets.at(index)());
    }
    void start(bool device) {
        std::array clips{phrase(false),phrase(true)};
        room(space);
        layers=audio.stems(clips,std::array{.85f,.78f});
        for(auto v:layers) audio.send(v,.68f);
        if(device) audio.open();
        playing=true;
    }
    void toggle() {
        if(layers.empty()) {start(true);return;}
        playing=!playing;
        for(auto v:layers) audio.pause(v,!playing);
    }
    void vary(bool full) {
        if(layers.size()==2) audio.gain(layers[1],full?.84f:.08f,.65f);
    }
    void render(const std::filesystem::path& output) {
        start(false);
        px::Sound song;
        constexpr size_t block=4*px::Sound::sampleRate*2;
        song.stereo.resize(block*3);
        for(int k=0;k<3;++k) {
            room(k);vary(k!=1);
            audio.mix(std::span(song.stereo).subspan(block*k,block));
        }
        song.saveWav(output);
    }
};
#endif
} // namespace showcase
