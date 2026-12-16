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
void deviceContinuity() {
    Audio device(2),reference(1);
    auto clip=std::make_shared<Sound>(Sound::tone(391,.117f));
    Play options{.bus=Bus::Music,.pitch=.85f,.loop=true,.fadeIn=.13f,.reverb=.5f};
    auto music=device.play(clip,options);
    reference.play(clip,options);
    device.room(Room::hall());
    reference.room(Room::hall());
    std::weak_ptr<const Sound> previous;
    for(int pass=0;pass<2;++pass) {
        auto before=device.renderedFrames();
        device.open(AudioDevice::Null);
        auto end=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        while(device.renderedFrames()<before+4800 && std::chrono::steady_clock::now()<end) {
            // Recycle the same slot while the music cursor and reverb advance.
            auto effect=std::make_shared<Sound>(Sound::tone(800,.001f));
            previous=effect;
            auto v=device.play(effect,{.volume=0,.loop=true});
            CHECK(v);
            device.stop(v);
            device.collect();
            device.listener({});
            device.gain(Bus::Music,1);
            std::this_thread::yield();
        }
        device.close();
        device.collect();
        CHECK(previous.expired() && device.playing(music));
        CHECK(device.renderedFrames()>=before+4800);
    }
    std::vector<float> elapsed(device.renderedFrames()*2);
    reference.mix(elapsed);
    std::array<float,960> actual{},expected{};
    reference.mix(expected);
    device.mix(actual);
    CHECK(actual==expected && energy(actual)>0);
    device.gain(music,0);
    device.gain(music,1,1);
    device.room({});
    device.mix(actual);
    CHECK(device.meter().left<.003f);
}
void commandQueue() {
    Audio a(2);
    auto clip=std::make_shared<Sound>();
    clip->stereo={.25f,.25f};
    auto voice=a.play(clip,{.loop=true});
    a.open(AudioDevice::Null);
    // More than two full turns of the queue, with independent producers.
    std::exception_ptr failure;
    std::jthread listener([&]{
        try {
            for(int i=0;i<6000;++i) a.listener({float(i),0});
        } catch(...) {failure=std::current_exception();}
    });
    for(int i=0;i<6000;++i) {
        a.gain(voice,float(i%4)*.25f);
        auto m=a.meter();
        CHECK(m.left==m.right && m.voices<=1);
    }
    listener.join();
    if(failure) std::rethrow_exception(failure);
    a.stop(voice);
    std::array<std::shared_ptr<const Sound>,2> clips{clip,clip};
    auto stems=a.stems(clips,std::array{1.f,.5f});
    CHECK(stems.size()==2);
    a.gain(voice,0); // stale ID must not affect the replacement
    a.close(); // drain pending commands before offline rendering
    std::array<float,128> out{};
    a.mix(out);
    CHECK(std::all_of(out.begin(),out.end(),[](float x){return x==.375f;}));
    CHECK(a.meter().voices==2 && !a.playing(voice));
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
        deviceContinuity();
        commandQueue();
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
