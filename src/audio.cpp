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
    range(options.reverb,0,1);range(options.occlusion,0,1);range(options.lowpass,20,24000);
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
    uint64_t ramp=0,total=0;
    float initial=0,filterL=0,filterR=0,filterAlpha=1,transmission=1;
    bool power=false;
    void volume(float target,float seconds,bool stop=false,bool equalPower=false) {
        initial=current;
        power=equalPower;
        options.volume=target;
        ramp=total=uint64_t(double(rate)*seconds);
        fadeStop=stop;
        if(!ramp) {
            current=target;
            if(stop) active=false;
        }
    }
    void render(std::span<float> out,std::span<float> send,Vec2 listener,float mix) {
        if(!active || paused) return;
        float pan=options.pan;
        if(options.position) {
            Vec2 d=(*options.position-listener)/options.range;
            mix*=std::max(0.f,1-length(d));
            pan=std::clamp(pan+d.x,-1.f,1.f);
        }
        float left=mix*std::sqrt(1-std::max(pan,0.f));
        float right=mix*std::sqrt(1+std::min(pan,0.f));
        float cutoff=std::min(options.lowpass,24000.f*std::pow(.025f,options.occlusion));
        float target=cutoff>=24000?1.f:1-std::exp(-2*std::numbers::pi_v<float>*cutoff/rate);
        float gain=1-.83f*options.occlusion;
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
                if(power) {
                    float t=float(total-ramp+1)/float(total);
                    current=std::sqrt(std::lerp(initial*initial,options.volume*options.volume,t));
                } else current+=(options.volume-current)/float(ramp);
                if(--ramp==0) current=options.volume;
            }
            float l=std::lerp(samples[a],samples[b],fraction),r=std::lerp(samples[a+1],samples[b+1],fraction);
            filterAlpha+=(target-filterAlpha)*.01f;
            transmission+=(gain-transmission)*.01f;
            if(target==1 && filterAlpha>.9999f) filterAlpha=1;
            filterL=filterAlpha==1?l:std::lerp(filterL,l,filterAlpha);
            filterR=filterAlpha==1?r:std::lerp(filterR,r,filterAlpha);
            l=filterL*current*left*transmission;r=filterR*current*right*transmission;
            out[f]+=l;out[f+1]+=r;
            send[f]+=l*options.reverb;send[f+1]+=r*options.reverb;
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
namespace {
// Stereo input, four decorrelated delays and an orthogonal feedback matrix.
// Fixed storage: no heap allocations in the audio callback.
struct Reverb {
    static constexpr std::array<int,4> length{1429,1789,1999,2333};
    std::array<std::array<float,2333>,4> lines{};
    std::array<int,4> at{};
    std::array<float,4> filtered{},feedback{};
    std::array<float,9601> pre{};
    int write=0,delay=0;
    Room room;
    void reset() {
        for(auto& line:lines) line.fill(0);
        pre.fill(0);filtered.fill(0);
    }
    void configure(Room r) {
        range(r.wet,0,1);range(r.decay,.1f,30);range(r.damping,0,.99f);range(r.preDelay,0,.2f);
        for(size_t i=0;i<4;++i) feedback[i]=std::pow(.001f,float(length[i])/(r.decay*rate));
        delay=int(std::round(r.preDelay*rate));
        if(r.wet==0 && room.wet>0) reset();
        room=r;
    }
    void process(std::span<float> dry,std::span<const float> send) {
        if(room.wet==0) return;
        for(size_t n=0;n<dry.size();n+=2) {
            float mono=.5f*(send[n]+send[n+1]);
            pre[write]=std::isfinite(mono)?mono:0.f;
            float input=pre[(write+int(pre.size())-delay)%pre.size()];
            write=(write+1)%pre.size();
            for(int i=0;i<4;++i) {
                float x=std::lerp(lines[i][at[i]],filtered[i],room.damping);
                filtered[i]=std::abs(x)<1e-18f?0.f:x;
            }
            auto [a,b,c,d]=filtered;
            float h[4]={a+b+c+d,a-b+c-d,a+b-c-d,a-b-c+d};
            for(int i=0;i<4;++i) {
                lines[i][at[i]]=(i==2?-input:input)+h[i]*.5f*feedback[i];
                at[i]=(at[i]+1)%length[i];
            }
            dry[n]+=(a+c)*.38f*room.wet;
            dry[n+1]+=(b-d)*.38f*room.wet;
        }
    }
};
}
float obstruction(Vec2 listener,Vec2 emitter,std::span<const AcousticWall> walls) {
    point(listener);point(emitter);
    float transmission=1;
    for(auto& wall:walls) {
        auto r=wall.bounds;
        range(wall.absorption,0,1);
        if(r.w<=0 || r.h<=0) throw std::invalid_argument("Invalid acoustic wall");
        float enter=0,leave=1;
        auto slab=[&](float p,float d,float lo,float span) {
            if(d==0) return p>=lo && p<=lo+span;
            float a=(lo-p)/d,b=(lo+span-p)/d;
            enter=std::max(enter,std::min(a,b));leave=std::min(leave,std::max(a,b));
            return enter<leave;
        };
        if(slab(listener.x,emitter.x-listener.x,r.x,r.w) && slab(listener.y,emitter.y-listener.y,r.y,r.h))
            transmission*=1-wall.absorption;
    }
    return 1-transmission;
}
float AmbientZone::weight(Vec2 listener) const {
    point(listener);range(falloff,0,1e15f);
    if(bounds.w<=0||bounds.h<=0) throw std::invalid_argument("Invalid ambient zone");
    Vec2 nearest{std::clamp(listener.x,float(bounds.x),float(bounds.x)+bounds.w),
                 std::clamp(listener.y,float(bounds.y),float(bounds.y)+bounds.h)};
    float distance=length(nearest-listener);
    if(!falloff) return float(distance==0);
    float t=std::clamp(1-distance/falloff,0.f,1.f);
    return t*t*(3-2*t);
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
    Reverb reverb;
    AudioMeter meter;
    std::array<float,4096> wet{};
    Voice allocate(Channel&& c,Channel& retired,bool equalPower=false) {
        static std::atomic_uint64_t next{1};
        for(auto& slot:channels) if(!slot.active) {
            c.voice={next.fetch_add(1,std::memory_order_relaxed)};
            c.active=true;
            if(!c.options.fadeIn) c.current=c.options.volume;
            if(c.options.occlusion || c.options.lowpass<24000) {
                float cutoff=std::min(c.options.lowpass,24000.f*std::pow(.025f,c.options.occlusion));
                c.filterAlpha=1-std::exp(-2*std::numbers::pi_v<float>*cutoff/rate);
                c.transmission=1-.83f*c.options.occlusion;
            }
            c.volume(c.options.volume,c.options.fadeIn,false,equalPower);
            retired=std::move(slot);
            slot=std::move(c);
            return slot.voice;
        }
        return {};
    }
    Voice insert(Channel c,Voice from={}) {
        Channel retired;
        std::lock_guard lock(mutex);
        auto* old=find(from);
        float seconds=c.options.fadeIn;
        auto result=allocate(std::move(c),retired,old!=nullptr);
        if(result && old) old->volume(0,old->paused?0:seconds,true,true);
        return result;
    }
    void render(std::span<float> out,bool realtime) {
        std::fill(out.begin(),out.end(),0.f);
        std::unique_lock lock(mutex,std::defer_lock);
        if(realtime) {
            if(!lock.try_lock()) return;
        } else lock.lock();
        meter={};
        for(auto& c:channels) if(c.active && !c.paused) ++meter.voices;
        double energy=0;
        // At maximum pitch, 2048 frames take 16384 source frames plus lookahead.
        for(size_t begin=0;begin<out.size();begin+=wet.size()) {
            auto chunk=out.subspan(begin,std::min(out.size()-begin,wet.size()));
            auto send=std::span(wet).first(chunk.size());
            std::fill(send.begin(),send.end(),0.f);
            for(auto& c:channels) if(c.active && !c.paused) {
                if(!realtime && c.stream)
                    c.stream->waitFor(size_t(std::ceil(c.cursor+double(chunk.size()/2)*c.options.pitch))+1);
                c.render(chunk,send,ear,buses[size_t(c.options.bus)]);
            }
            reverb.process(chunk,send);
            for(size_t i=0;i<chunk.size();++i) {
                float value=chunk[i]*volume;
                if(std::abs(value)>1) ++meter.clipped;
                chunk[i]=std::isfinite(value)?std::clamp(value,-1.f,1.f):0.f;
                auto& peak=i%2?meter.right:meter.left;
                peak=std::max(peak,std::abs(chunk[i]));
                energy+=chunk[i]*chunk[i];
            }
        }
        meter.rms=out.empty()?0:float(std::sqrt(energy/out.size()));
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
    p_->reverb.reset();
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
void Audio::filter(Voice id,float amount,float cutoff) {
    range(amount,0,1);range(cutoff,20,24000);
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(id)) {c->options.lowpass=cutoff;c->options.occlusion=amount;}
}
void Audio::send(Voice id,float reverb) {
    range(reverb,0,1);
    std::lock_guard lock(p_->mutex);
    if(auto* c=p_->find(id)) c->options.reverb=reverb;
}
void Audio::room(Room room) {
    std::lock_guard lock(p_->mutex);
    p_->reverb.configure(room);
}
AudioMeter Audio::meter() const {
    std::lock_guard lock(p_->mutex);
    return p_->meter;
}
Voice Audio::crossfade(Voice old,std::shared_ptr<const Sound> sound,float seconds,Play options) {
    if(!sound||!sound->frames()||sound->stereo.size()%2) throw std::invalid_argument("Invalid sound");
    options.fadeIn=seconds;validate(options);
    Channel c;c.sound=std::move(sound);c.options=options;
    return p_->insert(std::move(c),old);
}
Voice Audio::crossfade(Voice old,const std::filesystem::path& path,float seconds,Play options) {
    options.fadeIn=seconds;validate(options);
    Channel c;c.stream=std::make_unique<Stream>(path,options.loop);c.options=options;
    return p_->insert(std::move(c),old);
}
std::vector<Voice> Audio::stems(std::span<const std::shared_ptr<const Sound>> clips,
                                std::span<const float> gains,Bus bus) {
    if(clips.empty() || clips.size()!=gains.size() || unsigned(bus)>3)
        throw std::invalid_argument("Invalid stem group");
    for(size_t i=0;i<clips.size();++i) {
        if(!clips[i]||!clips[i]->frames()||clips[i]->stereo.size()%2||clips[i]->frames()!=clips[0]->frames())
            throw std::invalid_argument("Stem lengths must match");
        range(gains[i],0,16);
    }
    if(clips.size()>p_->channels.size()) return {};
    std::vector<Channel> retired(clips.size());
    std::vector<Voice> result(clips.size());
    std::lock_guard lock(p_->mutex);
    auto free=std::count_if(p_->channels.begin(),p_->channels.end(),[](auto& c){return !c.active;});
    if(size_t(free)<clips.size()) return {};
    for(size_t i=0;i<clips.size();++i) {
        Channel c;c.sound=clips[i];c.options={.bus=bus,.volume=gains[i],.loop=true};
        result[i]=p_->allocate(std::move(c),retired[i]);
    }
    return result;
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
