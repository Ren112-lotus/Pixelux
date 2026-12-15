#pragma once
#include <pixelux/ecs.hpp>
#include <map>
#include <optional>

namespace px {
class Frame;
struct CameraRig {
    Vec2 center{};
    float zoom=1,response=8; // exponential tracking, 0 for an instant cut
    Vec2 deadZone{}; // full extents, world units
    std::optional<Rect> bounds;
    void shake(float amplitude,float seconds,uint32_t seed=0);
    void follow(Vec2 target,Size screen,float dt);
    Camera camera(Size screen) const;
    Camera pixelCamera(Frame&,Size output) const;
    Vec2 worldPoint(Vec2 screenPoint,Size screen) const;
private:
    Vec2 shakeOffset_{};
    float amplitude_=0,remaining_=0,duration_=0;
    uint32_t seed_=0;
};

// Source coordinates start at (0,0) inside the supplied frame rectangle.
void drawAffine(Canvas&,const Sprite&,Rect source,Affine localToScreen,Color tint=rgb(0xffffff));
struct Cel {
    Rect source{};
    float seconds=.1f;
    Point offset{}; // position of trimmed sprite in original frame
    std::string marker;
};
struct Clip {
    std::vector<Cel> frames;
    bool loop=true;
    float duration() const;
    const Cel& sample(float seconds) const;
};
struct SpriteSheet {
    std::string image;
    std::map<std::string,Clip,std::less<>> clips;
    // Aseprite's JSON array and hash exports. Retains tags, trim offsets
    // and non-uniform frame durations. Rotated atlas packing is rejected.
    static SpriteSheet aseprite(const std::filesystem::path&);
};
class Animator {
public:
    using Condition=std::function<bool()>;
    void state(std::string name,Clip clip);
    void transition(std::string from,std::string to,Condition condition={},bool onFinish=false);
    void play(std::string_view name,bool restart=false);
    void update(float dt);
    std::string_view current() const {return current_;}
    float time() const {return elapsed_;}
    bool finished() const;
    const Cel& frame() const;
    std::span<const std::string> markers() const {return markers_;}
    void draw(Canvas&,const Sprite&,Affine pose,Color tint=rgb(0xffffff)) const;
private:
    struct Transition {std::string from,to; Condition condition; bool onFinish;};
    std::map<std::string,Clip,std::less<>> states_;
    std::vector<Transition> edges_;
    std::vector<std::string> markers_;
    std::string current_;
    float elapsed_=0,inFrame_=0;
    size_t index_=0;
};
struct Bone {
    int parent=-1;
    Transform bind;
};
struct Keyframe { float time=0; Transform local; };
struct MotionEvent {
    float time=0;
    std::string name,payload;
};
struct Motion {
    float duration=1;
    bool loop=true;
    std::vector<std::vector<Keyframe>> tracks;
    std::vector<MotionEvent> events; // ascending seconds, equal times preserve insertion order
};
class MotionCursor {
public:
    void seek(const Motion&,double seconds);
    // Positive or negative seconds. Only events crossed by this call are returned.
    std::span<const MotionEvent> advance(const Motion&,double delta);
    double time() const { return time_; }
private:
    double time_=0;
    std::vector<MotionEvent> crossed_;
};
struct Attachment {
    size_t bone=0;
    Rect source{};
    Vec2 pivot{};
    Color tint=rgb(0xffffff);
};
using Pose=std::vector<Transform>;
struct IKResult {
    Vec2 tip{};
    float error=0;
    bool reached=false;
};
struct JointLimit {
    size_t bone=0;
    float min=-3.14159265f,max=3.14159265f;
};
class Skeleton {
    std::vector<Bone> bones_;
public:
    size_t add(Bone bone);
    Pose sample(const Motion&,float seconds) const;
    Pose blend(const Pose& a,const Pose& b,float weight) const;
    Pose layer(const Pose& base,const Pose& overlay,std::span<const float> mask,float weight=1) const;
    std::vector<Affine> matrices(const Pose&,Affine root={}) const;
    // End effector is the origin of tip. Target is in the same space as root.
    IKResult solveIK(Pose&,size_t tip,Vec2 target,float bend=1,float weight=1,Affine root={}) const;
    // CCD, from the parent of tip back to the inclusive base joint.
    IKResult solveChain(Pose&,size_t base,size_t tip,Vec2 target,std::span<const JointLimit> limits={},
                        int iterations=12,float tolerance=.05f,Affine root={}) const;
    void draw(Canvas&,const Sprite&,std::span<const Attachment>,const Pose&,Affine root={}) const;
};
class BlendTree {
public:
    enum class Mode { Linear, Directional };
    explicit BlendTree(Mode mode=Mode::Linear):mode_(mode) {}
    void add(Vec2 parameter,Motion clip);
    std::vector<float> weights(Vec2 parameter) const;
    // phase is in cycles. Each motion samples its own duration.
    Pose sample(const Skeleton&,Vec2 parameter,float phase) const;
private:
    Mode mode_;
    struct Child {Vec2 point;Motion motion;};
    std::vector<Child> children_;
};
} // namespace px
