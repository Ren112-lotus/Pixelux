#include "check.hpp"
#include <pixelux/audio.hpp>

using namespace px;
using test::near;
namespace {
float energy(std::span<const float> block,size_t side=0) {
    float n=0;
    for(size_t i=side;i<block.size();i+=2) n+=std::abs(block[i]);
    return n;
}
void audio() {
    test::Sandbox tmp("audio");
    auto file=tmp.path/std::filesystem::path(u8"テスト.wav");
    auto sound=std::make_shared<Sound>(Sound::tone(440,.12f));
    sound->saveWav(file);
    auto decoded=Sound::load(file);
    CHECK(decoded.frames()==5760 && near(sound->stereo[90],decoded.stereo[90],.0001f));
    Audio mixer(2);
    std::vector<float> block(960);
    auto first=mixer.play(sound,{.bus=Bus::Effects,.loop=true});
    auto second=mixer.play(sound,{.bus=Bus::Music,.pan=1,.loop=true});
    CHECK(first && second && !mixer.play(sound));
    mixer.gain(Bus::Effects,0);
    mixer.mix(block);
    CHECK(energy(block)==0 && energy(block,1)>10);
    mixer.pause(second);
    mixer.mix(block);
    CHECK(energy(block,1)==0 && !mixer.playing(second));
    mixer.stop(second);
    mixer.gain(Bus::Effects,1);
    mixer.locate(first,Vec2{320,0});
    mixer.mix(block);
    CHECK(energy(block)==0 && energy(block,1)==0);
    mixer.listener({160,0});
    mixer.mix(block);
    CHECK(energy(block)>1 && energy(block,1)>energy(block));
    mixer.stop(first,.01f);
    mixer.mix(block);
    CHECK(!mixer.playing(first));
    auto voice=mixer.stream(file);
    CHECK(voice && voice!=first);
    mixer.stop(first);
    mixer.mix(block);
    CHECK(near(block[20],decoded.stereo[20]) && mixer.playing(voice));
    for(int i=0;i<40;++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        mixer.mix(block);
    }
    CHECK(mixer.playing(voice) && energy(block)>0);
    mixer.stopAll();
    mixer.collect();
    voice=mixer.play(sound,{.pitch=2});
    for(int i=0;i<6;++i) mixer.mix(block);
    CHECK(!mixer.playing(voice));
    auto before=mixer.renderedFrames();
    mixer.open(AudioDevice::Null);
    CHECK(mixer.opened());
    REJECTS(mixer.mix(block));
    for(int i=0;i<200 && mixer.renderedFrames()==before;++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(mixer.renderedFrames()>before);
    mixer.close();
    REJECTS(mixer.play(nullptr));
    REJECTS(mixer.stream(tmp.path/"missing.wav"));
}
void ringBuffer() {
    test::Sandbox tmp("audio-wrap");
    auto file=tmp.path/"long.wav";
    auto source=Sound::tone(523.25f,2.75f,.46f);
    source.saveWav(file);
    auto sample=std::make_shared<Sound>(Sound::load(file));
    for(auto options:{Play{.pitch=1},Play{.pitch=.75f,.loop=true},Play{.pitch=8,.loop=true}}) {
        Audio reference(1),stream(1);
        auto a=reference.play(sample,options);
        auto b=stream.stream(file,options);
        for(int n:{2077,2919,133,4750,173000}) {
            std::vector<float> direct(n*2),output(n*2);
            reference.mix(direct);
            stream.mix(output);
            CHECK(output==direct);
            CHECK(reference.playing(a)==stream.playing(b));
        }
    }
}
}
int main(int argc,char** argv) {
    return test::run([&]{
        audio();
        ringBuffer();
        for(int i=1;i<argc;++i) {
            auto clip=Sound::load(argv[i]);
            CHECK(clip.frames()>1000 && energy(clip.stereo)>1);
            Audio mixer;
            auto v=mixer.stream(argv[i],{.loop=false});
            std::array<float,1024> data;
            mixer.mix(data);
            CHECK(energy(data)>0 && mixer.playing(v));
            std::cout<<argv[i]<<" decoded "<<clip.frames()<<" frames\n";
        }
    });
}
