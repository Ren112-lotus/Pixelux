#include <pixelux/audio.hpp>
#include <miniaudio.h>
#include <atomic>
#include <fstream>
#include <mutex>
#include <numbers>
#include <stdexcept>
#include <thread>

namespace px {
namespace {
constexpr int rate=Sound::sampleRate;
void ok(ma_result result) {
    if(result!=MA_SUCCESS) throw std::runtime_error(std::string("Audio: ")+ma_result_description(result));
}
void range(float x,float minimum,float maximum) {
    if(!(x>=minimum && x<=maximum)) throw std::invalid_argument("Invalid audio parameter");
}
void point(Vec2 p) {range(p.x,-1e15f,1e15f);range(p.y,-1e15f,1e15f);}
void validate(const Play& options) {
    if(unsigned(options.bus)>3) throw std::invalid_argument("Invalid audio bus");
    range(options.volume,0,16);range(options.pan,-1,1);range(options.pitch,.125f,8.f);
    range(options.range,.001f,1e15f);range(options.fadeIn,0,86400);
    if(options.position) point(*options.position);
}
class Decoder {
    ma_decoder state_{};
public:
    explicit Decoder(const std::filesystem::path& file) {
        auto config=ma_decoder_config_init(ma_format_f32,2,rate);
#ifdef _WIN32
        ok(ma_decoder_init_file_w(file.c_str(),&config,&state_));
#else
        ok(ma_decoder_init_file(file.c_str(),&config,&state_));
#endif
    }
    Decoder(const Decoder&)=delete;
    ~Decoder() {ma_decoder_uninit(&state_);}
    size_t read(float* samples,size_t count) {
        ma_uint64 n=0;
        auto result=ma_decoder_read_pcm_frames(&state_,samples,count,&n);
        if(result!=MA_AT_END) ok(result);
        return size_t(n);
    }
    void reset() {ok(ma_decoder_seek_to_pcm_frame(&state_,0));}
};
// Single producer, single consumer. Decoder I/O, allocation, and stream
// destruction never run in the device callback. Empty buffers yield silence.
struct Stream {
    static constexpr size_t capacity=32768;
    Decoder decoder;
    std::array<float,2*capacity> pcm{};
    std::atomic_uint64_t head=0,tail=0,sequence=0;
    std::atomic_bool ended=false;
    std::exception_ptr failure;
    bool loop;
    std::jthread worker;
    bool fill() {
        uint64_t at=tail.load(std::memory_order_relaxed);
        size_t free=capacity-size_t(at-head.load(std::memory_order_acquire));
        if(free<2048) return false;
        auto pos=at%capacity;
        // Never overwrite unread samples when a consumer frees less than
        // one decode block, including at the wraparound point.
        auto read=[&]{return decoder.read(pcm.data()+2*pos,std::min<size_t>({capacity-pos,4096,free}));};
        auto n=read();
        if(!n && loop) { decoder.reset(); n=read(); }
        if(!n) {ended=true;return false;}
        tail.store(at+n,std::memory_order_release);
        return true;
    }
    void signal() {
        sequence.fetch_add(1,std::memory_order_release);
        sequence.notify_all();
    }
    void waitFor(size_t frames) {
        // Only offline rendering waits. Real-time callbacks never block.
        for(;;) {
            auto previous=sequence.load(std::memory_order_acquire);
            if(ended.load(std::memory_order_acquire)) {
                if(failure) std::rethrow_exception(failure);
                return;
            }
            if(tail.load(std::memory_order_acquire)-head.load(std::memory_order_relaxed)>=frames) return;
            sequence.wait(previous,std::memory_order_acquire);
        }
    }
    Stream(const std::filesystem::path& path,bool loop):decoder(path),loop(loop) {
        if(!fill()) throw std::runtime_error("Empty audio stream");
        worker=std::jthread([this](std::stop_token stop) {
            try {
                while(!stop.stop_requested() && !ended) {
                    if(fill()) signal();
                    else if(!ended) std::this_thread::sleep_for(std::chrono::milliseconds(3));
                }
            } catch(...) {failure=std::current_exception();ended=true;}
            signal();
        });
    }
};
struct Channel {
    Voice voice;
    Play options;
    std::shared_ptr<const Sound> sound;
    std::unique_ptr<Stream> stream;
    bool active=false,paused=false,fadeStop=false;
    double cursor=0;
    float current=0;
    uint64_t ramp=0;
    void volume(float target,float seconds,bool stop=false) {
        options.volume=target;
        ramp=uint64_t(double(rate)*seconds);
        fadeStop=stop;
        if(!ramp) {
            current=target;
            if(stop) active=false;
        }
    }
    void render(std::span<float> out,Vec2 listener,float mix) {
        if(!active || paused) return;
        float pan=options.pan;
        if(options.position) {
            Vec2 d=(*options.position-listener)/options.range;
            mix*=std::max(0.f,1-length(d));
            pan=std::clamp(pan+d.x,-1.f,1.f);
        }
        float left=mix*std::sqrt(1-std::max(pan,0.f));
        float right=mix*std::sqrt(1+std::min(pan,0.f));
        const float* samples=stream?stream->pcm.data():sound->stereo.data();
        uint64_t base=stream?stream->head.load(std::memory_order_relaxed):0;
        bool final=!stream || stream->ended.load();
        uint64_t available=stream?stream->tail.load(std::memory_order_acquire)-base:sound->frames();
        for(size_t f=0;f<out.size();f+=2) {
            if(cursor>=double(available)) {
                if(!stream && options.loop) cursor=std::fmod(cursor,double(available));
                else {if(final) active=false;break;}
            }
            uint64_t i=uint64_t(cursor),j=i+1;
            if(j>=available) {
                if(!final) break;
                j=!stream && options.loop?0:i;
            }
            float fraction=float(cursor-double(i));
            size_t a=2*(stream?((base+i)%Stream::capacity):i);
            size_t b=2*(stream?((base+j)%Stream::capacity):j);
            if(ramp) {
                current+=(options.volume-current)/float(ramp);
                if(--ramp==0) current=options.volume;
            }
            out[f]+=current*left*std::lerp(samples[a],samples[b],fraction);
            out[f+1]+=current*right*std::lerp(samples[a+1],samples[b+1],fraction);
            cursor+=options.pitch;
            if(fadeStop && !ramp) {active=false;break;}
        }
        if(final && (stream || !options.loop) && cursor>=double(available)) active=false;
        if(stream) {
            uint64_t used=std::min(available,uint64_t(cursor));
            cursor-=double(used);
            stream->head.store(base+used,std::memory_order_release);
        }
    }
};
}
Sound Sound::load(const std::filesystem::path& path) {
    Sound clip;
    Decoder decoder(path);
    std::array<float,8192> buffer{};
    while(auto count=decoder.read(buffer.data(),buffer.size()/2)) {
        if(clip.frames()+count>size_t(rate)*3600) throw std::length_error("Use Audio::stream for long files");
        clip.stereo.insert(clip.stereo.end(),buffer.data(),buffer.data()+2*count);
    }
    if(clip.frames()==0) throw std::runtime_error("Empty audio clip");
    return clip;
}
Sound Sound::tone(float hz,float seconds,float amplitude) {
    range(hz,1,rate*.5f);
    range(seconds,1.f/rate,3600);
    range(amplitude,0,1);
    Sound result;
    result.stereo.resize(2*size_t(std::round(double(seconds)*rate)));
    for(size_t i=0;i<result.frames();++i) {
        auto v=float(amplitude*std::sin(2*std::numbers::pi*double(i)*hz/rate));
        result.stereo[2*i]=result.stereo[2*i+1]=v;
    }
    return result;
}
void Sound::saveWav(const std::filesystem::path& file) const {
    if(stereo.size()%2 || frames()>(UINT32_MAX-36)/4) throw std::length_error("Invalid PCM size");
    std::ofstream out;
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out.open(file,std::ios::binary);
    auto write=[&](uint32_t value,int bytes=4){
        for(int i=0;i<bytes;++i) out.put(char(value>>(8*i)));
    };
    out<<"RIFF";write(36+uint32_t(frames()*4));out<<"WAVEfmt ";write(16);
    write(1,2);write(2,2);write(rate);write(4*rate);write(4,2);write(16,2);
    out<<"data";write(uint32_t(frames()*4));
    for(float v:stereo) write(uint16_t(std::lround(std::clamp(v,-1.f,1.f)*32767)),2);
    out.close();
}
struct Audio::Impl {
    std::mutex mutex;
    std::vector<Channel> channels;
    std::array<float,4> buses{1,1,1,1};
    float volume=1;
    Vec2 ear{};
    ma_context backend{};
    ma_device device{};
    bool live=false;
    std::atomic_uint64_t frames=0;
    Channel* find(Voice id) {
        for(auto& c:channels) if(c.active && c.voice==id) return &c;
        return nullptr;
    }
    Voice insert(Channel c) {
        static std::atomic_uint64_t next{1};
        Channel retired;
        std::lock_guard lock(mutex);
        for(auto& slot:channels) if(!slot.active) {
            c.voice={next.fetch_add(1,std::memory_order_relaxed)};
            c.active=true;
            if(!c.options.fadeIn) c.current=c.options.volume;
            c.volume(c.options.volume,c.options.fadeIn);
            retired=std::move(slot);
            slot=std::move(c);
            return slot.voice;
        }
        return {};
    }
    void render(std::span<float> out,bool realtime) {
        std::fill(out.begin(),out.end(),0.f);
        std::unique_lock lock(mutex,std::defer_lock);
        if(realtime) {
            if(!lock.try_lock()) return;
        } else lock.lock();
        for(auto& c:channels) if(c.active && !c.paused) {
            float gain=volume*buses[size_t(c.options.bus)];
            if(realtime || !c.stream) c.render(out,ear,gain);
            else {
                // At the maximum 8x pitch this consumes at most 16384
                // source frames per block, leaving room for interpolation.
                auto remaining=out;
                while(!remaining.empty() && c.active) {
                    auto n=std::min<size_t>(2048,remaining.size()/2);
                    c.stream->waitFor(size_t(std::ceil(c.cursor+double(n)*c.options.pitch))+1);
                    c.render(remaining.first(2*n),ear,gain);
                    remaining=remaining.subspan(2*n);
                }
            }
        }
        for(float& v:out) v=std::isfinite(v)?std::clamp(v,-1.f,1.f):0.f;
        frames.fetch_add(out.size()/2,std::memory_order_relaxed);
    }
    static void output(ma_device* dev,void* dst,const void*,ma_uint32 n) {
        auto* self=static_cast<Impl*>(dev->pUserData);
        self->render({static_cast<float*>(dst),size_t(n)*2},true);
    }
};
Audio::Audio(size_t limit):p_(std::make_unique<Impl>()) {
    if(limit<1 || limit>4096) throw std::invalid_argument("Invalid voice limit");
    p_->channels.resize(limit);
}
Audio::~Audio() { close(); }
void Audio::open(AudioDevice backend) {
    if(p_->live) throw std::logic_error("Playback device already open");
    ma_backend silent=ma_backend_null;
    if(backend==AudioDevice::Null) ok(ma_context_init(&silent,1,nullptr,&p_->backend));
    else ok(ma_context_init(nullptr,0,nullptr,&p_->backend));
    auto config=ma_device_config_init(ma_device_type_playback);
    config.sampleRate=rate;
    config.playback.format=ma_format_f32;
    config.playback.channels=2;
    config.dataCallback=Impl::output;
    config.pUserData=p_.get();
    auto result=ma_device_init(&p_->backend,&config,&p_->device);
    if(result!=MA_SUCCESS) {ma_context_uninit(&p_->backend);ok(result);}
    p_->live=true;
    result=ma_device_start(&p_->device);
    if(result!=MA_SUCCESS) {close();ok(result);}
}
void Audio::close() {
    if(!p_->live) return;
    ma_device_uninit(&p_->device);
    ma_context_uninit(&p_->backend);
    p_->live=false;
}
bool Audio::opened() const {return p_->live;}
Voice Audio::play(std::shared_ptr<const Sound> sound,Play options) {
    if(!sound || !sound->frames() || sound->stereo.size()%2) throw std::invalid_argument("Invalid sound");
    validate(options);
    Channel c;
    c.options=options;
    c.sound=std::move(sound);
    return p_->insert(std::move(c));
}
Voice Audio::stream(const std::filesystem::path& file,Play options) {
    validate(options);
    Channel c;
    c.options=options;
    c.stream=std::make_unique<Stream>(file,options.loop);
    return p_->insert(std::move(c));
}
bool Audio::playing(Voice v) const {
    std::lock_guard lock(p_->mutex);
    auto* c=p_->find(v);
    return c && !c->paused;
}
void Audio::pause(Voice v,bool paused) {
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(v)) c->paused=paused;
}
void Audio::stop(Voice v,float fadeOut) {
    range(fadeOut,0,86400);
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(v)) c->volume(0,c->paused?0:fadeOut,true);
}
void Audio::stopAll() {
    std::lock_guard lock(p_->mutex);
    for(auto& c:p_->channels) c.active=false;
}
void Audio::gain(Voice v,float volume,float seconds) {
    range(volume,0,16);range(seconds,0,86400);
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(v)) c->volume(volume,seconds);
}
void Audio::gain(Bus bus,float volume) {
    range(volume,0,16);
    std::lock_guard lock(p_->mutex);
    p_->buses.at(size_t(bus))=volume;
}
void Audio::master(float volume) {
    range(volume,0,16);
    std::lock_guard lock(p_->mutex);
    p_->volume=volume;
}
void Audio::listener(Vec2 pos) {
    point(pos);
    std::lock_guard lock(p_->mutex);
    p_->ear=pos;
}
void Audio::locate(Voice v,std::optional<Vec2> pos) {
    if(pos) point(*pos);
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(v)) c->options.position=pos;
}
void Audio::collect() {
    std::vector<Channel> retired;
    retired.reserve(p_->channels.size());
    std::lock_guard lock(p_->mutex);
    for(auto& c:p_->channels) if(!c.active && (c.sound || c.stream)) retired.push_back(std::move(c));
}
void Audio::mix(std::span<float> data) {
    if(p_->live) throw std::logic_error("Close playback device before offline mixing");
    if(data.size()%2) throw std::invalid_argument("Expected stereo pairs");
    p_->render(data,false);
}
uint64_t Audio::renderedFrames() const {return p_->frames.load(std::memory_order_relaxed);}
} // namespace px
