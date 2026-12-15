#include <pixelux/animation.hpp>
#include <numbers>

namespace px {
namespace {
constexpr float tau=2*std::numbers::pi_v<float>;
float wrap(float angle) {return std::remainder(angle,tau);}
bool valid(Vec2 v) {return std::isfinite(v.x)&&std::isfinite(v.y);}
float angle(Vec2 v) {return std::atan2(v.y,v.x);}
void check(const Motion& clip) {
    if(!(clip.duration>0&&std::isfinite(clip.duration))) throw std::invalid_argument("Invalid motion duration");
    float last=0;
    for(auto& e:clip.events) {
        if(!(e.time>=last && e.time<=clip.duration) || e.name.empty())
            throw std::invalid_argument("Invalid motion event");
        last=e.time;
    }
}
double localTime(const Motion& m,double t) {
    if(!std::isfinite(t)) throw std::invalid_argument("Invalid playback time");
    if(!m.loop) return std::clamp(t,0.,double(m.duration));
    t=std::fmod(t,double(m.duration));
    return t<0?t+m.duration:t;
}
IKResult result(Vec2 p,Vec2 target,float tolerance=.001f) {
    float d=length(target-p);
    return {p,d,d<=tolerance};
}
}
void MotionCursor::seek(const Motion& m,double seconds) {
    check(m);
    time_=localTime(m,seconds);
    crossed_.clear();
}
std::span<const MotionEvent> MotionCursor::advance(const Motion& m,double delta) {
    check(m);
    const double start=localTime(m,time_),duration=m.duration;
    const double end=m.loop?start+delta:localTime(m,start+delta);
    const double next=localTime(m,end);
    crossed_.clear();
    if(!m.events.empty() && end!=start) {
        if(std::abs(end-start)>duration*65536.) throw std::length_error("Too many animation loops");
        auto record=[&](double offset,const MotionEvent& e) {
            double pos=offset+e.time;
            if((end>start && start<pos && pos<=end) || (end<start && end<=pos && pos<start)) {
                if(crossed_.size()==65536) throw std::length_error("Too many animation events");
                crossed_.push_back(e);
            }
        };
        // Include the preceding cycle for reverse crossings at time zero.
        int first=m.loop?int(std::floor(std::min(start,end)/duration))-1:0;
        int last=m.loop?int(std::floor(std::max(start,end)/duration)):0;
        if(end>start) {
            for(int loop=first;loop<=last;++loop) for(auto& e:m.events) record(loop*duration,e);
        } else {
            for(int loop=last;loop>=first;--loop)
                for(auto it=m.events.rbegin();it!=m.events.rend();++it) record(loop*duration,*it);
        }
    }
    time_=next;
    return crossed_;
}

Pose Skeleton::layer(const Pose& a,const Pose& b,std::span<const float> mask,float weight) const {
    if(mask.size()!=bones_.size() || b.size()!=a.size() || a.size()!=bones_.size() || !std::isfinite(weight))
        throw std::invalid_argument("Invalid animation layer");
    Pose out=a;
    for(size_t i=0;i<a.size();++i) {
        if(!std::isfinite(mask[i])) throw std::invalid_argument("Invalid bone weight");
        float w=std::clamp(mask[i]*weight,0.f,1.f);
        out[i].position=a[i].position+(b[i].position-a[i].position)*w;
        out[i].scale=a[i].scale+(b[i].scale-a[i].scale)*w;
        out[i].rotation=a[i].rotation+wrap(b[i].rotation-a[i].rotation)*w;
    }
    return out;
}
IKResult Skeleton::solveIK(Pose& pose,size_t tip,Vec2 target,float bend,float weight,Affine root) const {
    if(pose.size()!=bones_.size() || tip>=bones_.size() || !valid(target) || !std::isfinite(bend) ||
       !(weight>=0&&weight<=1)) throw std::invalid_argument("Invalid two-bone IK parameters");
    int elbow=bones_[tip].parent;
    int shoulder=elbow<0?-1:bones_[elbow].parent;
    if(shoulder<0) throw std::invalid_argument("Two-bone IK needs two parent joints");
    int parent=bones_[shoulder].parent;
    auto base=parent<0?root:matrices(pose,root)[parent];
    auto& a=pose[shoulder];auto& b=pose[elbow];
    if(!(a.scale.x>0&&b.scale.x>0) || a.scale.x!=a.scale.y || b.scale.x!=b.scale.y)
        throw std::invalid_argument("Two-bone limbs need uniform positive scales");
    Vec2 ray=base.inverse().point(target)-a.position;
    auto first=b.position,second=pose[tip].position;
    float u=length(first)*a.scale.x,v=length(second)*a.scale.x*b.scale.x;
    if(!(u>1.e-6f && v>1.e-6f)) throw std::invalid_argument("Zero-length limb");
    float d=std::clamp(length(ray),std::abs(u-v),u+v);
    float angleB=std::acos(std::clamp((d*d-u*u-v*v)/(2*u*v),-1.f,1.f))*(bend<0?-1.f:1.f);
    float angleA=angle(ray)-std::atan2(v*std::sin(angleB),u+v*std::cos(angleB));
    float ra=angleA-angle(first),rb=angleA+angleB-ra-angle(second);
    a.rotation+=weight*wrap(ra-a.rotation);
    b.rotation+=weight*wrap(rb-b.rotation);
    return result(matrices(pose,root)[tip].origin,target);
}
IKResult Skeleton::solveChain(Pose& pose,size_t base,size_t tip,Vec2 target,std::span<const JointLimit> limits,
                              int iterations,float tolerance,Affine root) const {
    if(pose.size()!=bones_.size() || base>=bones_.size() || tip>=bones_.size() || base==tip ||
       !valid(target) || iterations<1 || iterations>128 || !(tolerance>=0 && std::isfinite(tolerance)))
        throw std::invalid_argument("Invalid IK chain parameters");
    std::vector<int> chain;
    for(int k=bones_[tip].parent;k>=0;k=bones_[k].parent) {
        chain.push_back(k);if(size_t(k)==base) break;
    }
    if(chain.empty() || size_t(chain.back())!=base) throw std::invalid_argument("Unrelated IK joints");
    Pose next=pose;
    std::vector<const JointLimit*> ranges(pose.size());
    for(auto& l:limits) {
        if(l.bone>=pose.size() || ranges[l.bone] || !(l.min<=l.max && std::isfinite(l.min) && std::isfinite(l.max)) ||
           std::find(chain.begin(),chain.end(),int(l.bone))==chain.end())
            throw std::invalid_argument("Invalid IK joint limit");
        ranges[l.bone]=&l;
        auto& a=next[l.bone].rotation;
        a=std::clamp(a,l.min,l.max);
    }
    auto m=matrices(next,root);
    for(int pass=0;pass<iterations && length(m[tip].origin-target)>tolerance;++pass) {
        for(int k:chain) {
            int p=bones_[k].parent;
            auto inv=(p<0?root:m[p]).inverse();
            auto v=inv.point(m[tip].origin)-next[k].position;
            auto w=inv.point(target)-next[k].position;
            if(dot(v,v)<1.e-12f || dot(w,w)<1.e-12f) continue;
            float prior=next[k].rotation;
            float r=prior+wrap(angle(w)-angle(v));
            if(auto l=ranges[k]) r=std::clamp(r,l->min,l->max);
            if(r==prior) continue;
            next[k].rotation=r;
            // Descendants outside the chain do not affect the effector.
            Affine global=p<0?root:m[p];
            for(auto it=std::find(chain.begin(),chain.end(),k);;--it) {
                global=global*next[*it].matrix();m[*it]=global;
                if(it==chain.begin()) break;
            }
            m[tip]=global*next[tip].matrix();
            if(length(m[tip].origin-target)<=tolerance) break;
        }
    }
    pose=std::move(next);
    return result(m[tip].origin,target,tolerance);
}
void BlendTree::add(Vec2 point,Motion clip) {
    check(clip);
    if(!valid(point)) throw std::invalid_argument("Invalid blend parameter");
    for(auto& c:children_) if(point.x==c.point.x && (mode_==Mode::Linear || point.y==c.point.y))
        throw std::invalid_argument("Duplicate blend parameter");
    children_.push_back({point,std::move(clip)});
}
std::vector<float> BlendTree::weights(Vec2 point) const {
    if(children_.empty() || !valid(point)) throw std::invalid_argument("Invalid blend tree");
    std::vector<float> out(children_.size());
    if(mode_==Mode::Linear) {
        size_t a=out.size(),b=a;
        for(size_t i=0;i<out.size();++i) {
            float x=children_[i].point.x;
            if(x<=point.x && (a==out.size() || x>children_[a].point.x)) a=i;
            if(x>=point.x && (b==out.size() || x<children_[b].point.x)) b=i;
        }
        if(a==b || b==out.size()) out[a]=1;
        else if(a==out.size()) out[b]=1;
        else {
            out[b]=(point.x-children_[a].point.x)/(children_[b].point.x-children_[a].point.x);
            out[a]=1-out[b];
        }
    } else {
        double sum=0;
        for(size_t i=0;i<out.size();++i) {
            auto v=children_[i].point-point;
            double d=double(v.x)*v.x+double(v.y)*v.y;
            if(d<1.e-12) {std::fill(out.begin(),out.end(),0);out[i]=1;return out;}
            out[i]=float(1./d);sum+=out[i];
        }
        if(sum==0) throw std::invalid_argument("Blend parameter out of range");
        for(auto& w:out) w=float(w/sum);
    }
    return out;
}
Pose BlendTree::sample(const Skeleton& rig,Vec2 point,float phase) const {
    if(!(phase>=0 && std::isfinite(phase))) throw std::invalid_argument("Invalid blend phase");
    auto w=weights(point);
    auto best=size_t(std::max_element(w.begin(),w.end())-w.begin());
    auto sample=[&](size_t i) {
        auto& m=children_[i].motion;
        return rig.sample(m,(m.loop?std::fmod(phase,1.f):std::min(phase,1.f))*m.duration);
    };
    auto ref=sample(best),out=ref;
    for(size_t i=0;i<w.size();++i) if(i!=best && w[i]>0) {
        auto child=sample(i);
        for(size_t j=0;j<out.size();++j) {
            out[j].position=out[j].position+(child[j].position-ref[j].position)*w[i];
            out[j].scale=out[j].scale+(child[j].scale-ref[j].scale)*w[i];
            out[j].rotation+=wrap(child[j].rotation-ref[j].rotation)*w[i];
        }
    }
    return out;
}
} // namespace px
