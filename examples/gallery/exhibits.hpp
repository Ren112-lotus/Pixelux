#pragma once
#include "gallery.hpp"
#include "art.hpp"
namespace gallery {
inline constexpr px::Size stage{480,270}, dashboard{1440,810};
inline constexpr px::Size integerStage{384,216};
inline constexpr px::Rect preview{436,138,960,540};
inline constexpr px::Size solo{960,540};
inline bool scaledOutput(Id id) { return int(id)<=3; }
inline int historyFrames(Id id) {
    return id==Id::PhosphorPersistence || id==Id::LCDGhosting || id==Id::Datamoshing ||
           id==Id::TemporalFeedback || id==Id::GPUParticle?8:1;
}

class Exhibits {
public:
    void paint(px::Frame& frame,Id id,bool enabled,float time,bool panel,bool reset);
private:
    lake::Scenery landscape_;
    px::WaveField water_{{160,40}};
    float waveTime_=-1;
    void scenic(px::Frame& f,Id id,bool enabled,float time);
    void water(px::Frame& f,Id id,bool enabled,float time,bool reset);
};
void foundation(px::Frame&,Id,bool,float);
void observatory(px::Frame&,Id,bool,float);
void island(lake::Art&);
void bank(lake::Art&);
void materials(px::Frame&,Id,bool,float);
void particles(px::Frame&,Id,bool,float);
void filters(px::Frame&,Id,bool,float);
} // namespace gallery
