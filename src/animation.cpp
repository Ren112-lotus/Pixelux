#include <pixelux/animation.hpp>
#include <pixelux/frame.hpp>
#include <pixelux/data.hpp>
#include <fstream>
#include <numbers>

namespace px {
namespace {
void timeCheck(float dt) {
    if(!std::isfinite(dt) || dt<0) throw std::invalid_argument("Invalid animation time");
}
float clampAxis(float value,float start,float size,float view) {
    if(view>=size) return start+size*.5f;
    return std::clamp(value,start+.5f*view,start+size-.5f*view);
}
Transform lerp(Transform a,Transform b,float t) {
    auto delta=std::remainder(b.rotation-a.rotation,2*std::numbers::pi_v<float>);
    return {a.position+(b.position-a.position)*t,a.rotation+delta*t,a.scale+(b.scale-a.scale)*t};
}
}
void CameraRig::shake(float amplitude,float seconds,uint32_t seed) {
    timeCheck(seconds); timeCheck(amplitude);
    amplitude_=amplitude; duration_=remaining_=seconds; seed_=seed; shakeOffset_={};
}
void CameraRig::follow(Vec2 target,Size screen,float dt) {
    timeCheck(dt);
    if(!(zoom>0) || !std::isfinite(zoom)) throw std::invalid_argument("Invalid camera zoom");
    auto track=[](float d,float size){return std::copysign(std::max(0.f,std::abs(d)-.5f*std::max(0.f,size)),d);};
    float alpha=response<=0?1.f:-std::expm1(-response*dt);
    center.x+=track(target.x-center.x,deadZone.x)*alpha;
    center.y+=track(target.y-center.y,deadZone.y)*alpha;
    if(bounds) {
        center.x=clampAxis(center.x,bounds->x,bounds->w,screen.w/zoom);
        center.y=clampAxis(center.y,bounds->y,bounds->h,screen.h/zoom);
    }
    remaining_=std::max(0.f,remaining_-dt);
    shakeOffset_={};
    if(remaining_>0) {
        float t=duration_-remaining_;
        float phase=float(seed_%128);
        float a=amplitude_*remaining_/duration_;
        shakeOffset_={a*std::cos(t*121.f+phase),a*std::sin(t*173.f-phase)};
    }
}
Camera CameraRig::camera(Size screen) const {
    if(!(zoom>0) || !std::isfinite(zoom)) throw std::invalid_argument("Invalid camera zoom");
    return {center+(shakeOffset_-Vec2{screen.w*.5f,screen.h*.5f})/zoom,zoom};
}
Camera CameraRig::pixelCamera(Frame& frame,Size output) const {
    auto c=camera(frame.canvas.size());
    if(frame.overlayImage() && frame.outputSize()!=output)
        throw std::invalid_argument("Camera and UI output sizes must match");
    frame.overlay(output);
    Vec2 exact=c.origin*zoom;
    Vec2 snapped{std::round(exact.x),std::round(exact.y)};
    frame.fx.cameraOffset=exact-snapped;
    c.origin=snapped/zoom;
    return c;
}
Vec2 CameraRig::worldPoint(Vec2 p,Size screen) const {return camera(screen).origin+p/zoom;}
void drawAffine(Canvas& c,const Sprite& sprite,Rect src,Affine matrix,Color tint) {
    if(src.w<=0 || src.h<=0 || src.x<0 || src.y<0 || src.x>sprite.w-src.w || src.y>sprite.h-src.h ||
       sprite.pixels.size()!=size_t(sprite.w)*sprite.h) throw std::invalid_argument("Invalid sprite region");
    Vec2 a=matrix.x*float(src.w),b=matrix.y*float(src.h);
    auto edge=[](float origin,float x,float y,int maximum,bool high) {
        float value=origin+(high?std::max(x,0.f)+std::max(y,0.f):std::min(x,0.f)+std::min(y,0.f));
        if(!std::isfinite(value)) throw std::invalid_argument("Invalid transformed bounds");
        return int(std::clamp(high?std::ceil(value):std::floor(value),0.f,float(maximum)));
    };
    int x0=edge(matrix.origin.x,a.x,b.x,c.width(),false);
    int x1=edge(matrix.origin.x,a.x,b.x,c.width(),true);
    int y0=edge(matrix.origin.y,a.y,b.y,c.height(),false);
    int y1=edge(matrix.origin.y,a.y,b.y,c.height(),true);
    if(x0>=x1 || y0>=y1 || std::abs(matrix.x.x*matrix.y.y-matrix.x.y*matrix.y.x)<1e-10f) return;
    auto inverse=matrix.inverse();
    for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
        auto uv=inverse.point({x+.5f,y+.5f});
        if(uv.x<0 || uv.y<0 || uv.x>=src.w || uv.y>=src.h) continue;
        Color v=sprite.pixels[size_t(src.y+int(uv.y))*sprite.w+src.x+int(uv.x)];
        if(tint!=0xffffffffu) {
            Color product=0;
            for(int shift=0;shift<=24;shift+=8)
                product|=((((v>>shift)&255)*((tint>>shift)&255)+127)/255)<<shift;
            v=product;
        }
        c.pixel(x,y,v);
    }
}
float Clip::duration() const {
    if(frames.empty()) throw std::invalid_argument("Empty animation clip");
    float total=0;
    for(auto& frame:frames) {
        if(!(frame.seconds>0)) throw std::invalid_argument("Invalid frame duration");
        total+=frame.seconds;
    }
    timeCheck(total);
    return total;
}
const Cel& Clip::sample(float t) const {
    timeCheck(t);
    float end=duration();
    if(loop) t=std::fmod(t,end);
    for(auto& f:frames) {
        if(t<f.seconds) return f;
        t-=f.seconds;
    }
    return frames.back();
}
SpriteSheet SpriteSheet::aseprite(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot read Aseprite JSON");
    auto doc=nlohmann::ordered_json::parse(in);
    auto& meta=doc.at("meta");
    SpriteSheet out;
    out.image=meta.value("image","");
    Clip all;
    for(auto& frame:doc.at("frames")) {
        if(frame.value("rotated",false)) throw std::invalid_argument("Rotated atlas frame");
        auto& f=frame.at("frame");
        Cel cel{{f.at("x"),f.at("y"),f.at("w"),f.at("h")},frame.at("duration").get<float>()*.001f};
        if(cel.source.x<0 || cel.source.y<0 || cel.source.w<=0 || cel.source.h<=0)
            throw std::invalid_argument("Invalid sprite bounds");
        if(frame.contains("spriteSourceSize")) {
            auto& s=frame.at("spriteSourceSize");
            cel.offset={s.at("x"),s.at("y")};
        }
        all.frames.push_back(cel);
    }
    all.duration();
    if(meta.contains("frameTags")) for(auto& tag:meta.at("frameTags")) {
        int from=tag.at("from"),to=tag.at("to");
        if(from<0 || to<from || size_t(to)>=all.frames.size()) throw std::invalid_argument("Invalid Aseprite tag");
        Clip clip;
        for(int i=from;i<=to;++i) clip.frames.push_back(all.frames[i]);
        auto dir=tag.value("direction","forward");
        if(dir=="reverse" || dir=="pingpong_reverse") std::reverse(clip.frames.begin(),clip.frames.end());
        if(dir=="pingpong" || dir=="pingpong_reverse")
            for(int i=to-from-1;i>0;--i) clip.frames.push_back(clip.frames[i]);
        auto name=tag.at("name").get<std::string>();
        if(!out.clips.emplace(name,std::move(clip)).second) throw std::invalid_argument("Duplicate Aseprite tag");
    }
    if(out.clips.empty()) out.clips.emplace("default",std::move(all));
    return out;
}
void Animator::state(std::string name,Clip clip) {
    clip.duration();
    if(name.empty() || !states_.emplace(name,std::move(clip)).second) throw std::invalid_argument("Invalid state");
    if(current_.empty()) play(name);
}
void Animator::transition(std::string from,std::string to,Condition condition,bool onFinish) {
    if(!states_.contains(from) || !states_.contains(to)) throw std::invalid_argument("Unknown transition state");
    edges_.push_back({std::move(from),std::move(to),std::move(condition),onFinish});
}
void Animator::play(std::string_view name,bool restart) {
    if(!states_.contains(name)) throw std::out_of_range("Unknown animation state");
    if(!restart && name==current_) return;
    current_=name;
    index_=0;
    elapsed_=inFrame_=0;
    markers_.clear();
    if(!frame().marker.empty()) markers_.push_back(frame().marker);
}
bool Animator::finished() const {
    auto& clip=states_.at(current_);
    return !clip.loop && index_+1==clip.frames.size() && inFrame_>=clip.frames.back().seconds;
}
const Cel& Animator::frame() const {return states_.at(current_).frames[index_];}
void Animator::update(float dt) {
    timeCheck(dt);
    markers_.clear();
    auto& clip=states_.at(current_);
    elapsed_+=dt;
    inFrame_+=dt;
    unsigned steps=0;
    while(inFrame_>=clip.frames[index_].seconds) {
        if(!clip.loop && index_+1==clip.frames.size()) {
            inFrame_=clip.frames[index_].seconds;
            elapsed_=clip.duration();
            break;
        }
        if(++steps>65536) throw std::length_error("Too many animation frames in one update");
        inFrame_-=clip.frames[index_].seconds;
        index_=(index_+1)%clip.frames.size();
        auto& marker=clip.frames[index_].marker;
        if(!marker.empty()) markers_.push_back(marker);
    }
    for(auto& edge:edges_) {
        if(edge.from!=current_ || (edge.onFinish && !finished())) continue;
        if(edge.condition && !edge.condition()) continue;
        auto passed=std::move(markers_);
        play(edge.to,true);
        markers_.insert(markers_.begin(),passed.begin(),passed.end());
        break;
    }
}
void Animator::draw(Canvas& c,const Sprite& sheet,Affine pose,Color tint) const {
    const auto& cel=frame();
    pose.origin=pose.point({float(cel.offset.x),float(cel.offset.y)});
    drawAffine(c,sheet,cel.source,pose,tint);
}
size_t Skeleton::add(Bone bone) {
    if(bone.parent<-1 || bone.parent>=int(bones_.size())) throw std::invalid_argument("Invalid parent bone");
    bones_.push_back(bone);
    return bones_.size()-1;
}
Pose Skeleton::sample(const Motion& m,float seconds) const {
    timeCheck(seconds); timeCheck(m.duration);
    if(m.duration==0 || m.tracks.size()>bones_.size()) throw std::invalid_argument("Invalid bone animation");
    float t=m.loop?std::fmod(seconds,m.duration):std::min(m.duration,seconds);
    Pose out;
    out.reserve(bones_.size());
    for(size_t i=0;i<bones_.size();++i) {
        Transform local=bones_[i].bind;
        if(i<m.tracks.size() && !m.tracks[i].empty()) {
            auto& frames=m.tracks[i];
            float last=-1;
            for(auto& k:frames) {
                if(!(k.time>=0 && k.time<=m.duration && k.time>last)) throw std::invalid_argument("Invalid key time");
                last=k.time;
            }
            auto it=std::upper_bound(frames.begin(),frames.end(),t,[](float t,auto& k){return t<k.time;});
            if(it==frames.begin() || it==frames.end()) {
                if(!m.loop || frames.size()==1) local=(it==frames.begin()?frames.front():frames.back()).local;
                else {
                    float gap=m.duration-frames.back().time+frames.front().time;
                    float u=t-frames.back().time+(it==frames.begin()?m.duration:0);
                    local=gap>0?lerp(frames.back().local,frames.front().local,u/gap):frames.front().local;
                }
            } else {
                auto& a=*(it-1);
                local=lerp(a.local,it->local,(t-a.time)/(it->time-a.time));
            }
        }
        out.push_back(local);
    }
    return out;
}
Pose Skeleton::blend(const Pose& a,const Pose& b,float weight) const {
    if(a.size()!=bones_.size() || b.size()!=a.size()) throw std::invalid_argument("Wrong pose size");
    Pose out=a;
    for(size_t i=0;i<a.size();++i) out[i]=lerp(a[i],b[i],std::clamp(weight,0.f,1.f));
    return out;
}
std::vector<Affine> Skeleton::matrices(const Pose& pose,Affine root) const {
    if(pose.size()!=bones_.size()) throw std::invalid_argument("Wrong pose size");
    std::vector<Affine> result(pose.size());
    for(size_t i=0;i<pose.size();++i) {
        int p=bones_[i].parent;
        result[i]=(p<0?root:result[p])*pose[i].matrix();
    }
    return result;
}
void Skeleton::draw(Canvas& c,const Sprite& sprite,std::span<const Attachment> attachments,const Pose& pose,Affine root) const {
    auto transforms=matrices(pose,root);
    for(auto& item:attachments) {
        auto m=transforms.at(item.bone);
        m.origin=m.point(item.pivot*-1);
        drawAffine(c,sprite,item.source,m,item.tint);
    }
}
} // namespace px
