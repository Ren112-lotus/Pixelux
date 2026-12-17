#include <pixelux/scene.hpp>

namespace px {
Director::Director(std::filesystem::path root,unsigned workers):
    jobs(workers),assets(jobs,std::move(root)) {}
Director::~Director() {
    closing_=true;
    for(auto& c:queued_) if(c.future.valid()) c.future.wait();
    while(!stack_.empty()) {
        stack_.back()->leave(*this);
        stack_.pop_back();
    }
}
void Director::push(std::unique_ptr<Scene> scene) {
    if(!scene) throw std::invalid_argument("Null scene");
    if(!closing_) queued_.push_back({Change::Push,std::move(scene),{}});
}
void Director::replace(std::unique_ptr<Scene> scene) {
    if(!scene) throw std::invalid_argument("Null replacement scene");
    if(!closing_) queued_.push_back({Change::Replace,std::move(scene),{}});
}
void Director::pop() {
    if(!closing_) queued_.push_back({Change::Pop,{},{}});
}
void Director::load(Factory prepare,bool replaceTop) {
    if(!prepare) throw std::invalid_argument("Empty scene loader");
    if(!closing_) queued_.push_back({replaceTop?Change::Replace:Change::Push,{},jobs.submit(std::move(prepare))});
}
bool Director::loading() const {
    return std::any_of(queued_.begin(),queued_.end(),[](auto& c){return c.future.valid();});
}
void Director::transition(Context& context) {
    if(queued_.empty()) return;
    auto& future=queued_.front().future;
    if(future.valid()) {
        // A future may finish on different wall-clock frames. On replay,
        // publish exactly when the recording did, waiting here if necessary.
        if(context.expectedLoad==SceneLoad::Wait ||
           (context.expectedLoad==SceneLoad::None && !context.deterministic &&
            future.wait_for(std::chrono::seconds(0))!=std::future_status::ready)) {
            context.sceneLoad=SceneLoad::Wait;
            return;
        }
        context.sceneLoad=SceneLoad::Commit;
    }
    auto change=std::move(queued_.front());
    queued_.pop_front();
    error_.clear();
    if(change.kind==Change::Pop) {
        if(!current()) return;
        current()->leave(*this);
        stack_.pop_back();
        if(current()) current()->resume(*this);
    } else {
        if(change.future.valid()) {
            try {
                change.ready=change.future.get();
                if(!change.ready) throw std::runtime_error("Loader returned a null scene");
            } catch(const std::exception& e) { error_=e.what(); return; }
              catch(...) { error_="Unknown scene load error"; return; }
        }
        auto* old=current();
        stack_.reserve(stack_.size()+1);
        if(old) old->suspend(*this);
        stack_.push_back(std::move(change.ready));
        size_t pending=queued_.size();
        try { current()->enter(*this); }
        catch(...) {
            current()->leave(*this);
            stack_.pop_back();
            while(queued_.size()>pending) queued_.pop_back();
            if(old) old->resume(*this);
            throw;
        }
        if(old && change.kind==Change::Replace) {
            old->leave(*this);
            stack_.erase(stack_.end()-2);
        }
    }
    reset_=true;
}
void Director::update(Context& context,float dt) {
    poll_+=dt;
    const bool fixed=context.deterministic || context.recording || context.replaying;
    bool scan=hotReload && !fixed && poll_>=.25f;
    if(scan || fixed || !hotReload) poll_=0;
    assets.pump(scan,fixed);
    transition(context);
    if(auto* scene=current()) {
        scene->update(*this,context,dt);
        scene->world.flush();
        scene->systems.run(scene->world,dt);
    }
    persistent.events.dispatch();
    persistent.flush();
}
void Director::draw(Frame& frame,const Context& context) {
    size_t start=stack_.size();
    while(start>0 && stack_[--start]->transparent) {}
    for(;start<stack_.size();++start) stack_[start]->draw(frame,context);
    if(reset_) {frame.fx.resetHistory=true; reset_=false;}
}
} // namespace px
