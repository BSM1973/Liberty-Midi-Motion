#pragma once
#include "MotionStrum.h"
#include "MotionHumanize.h"
struct MotionChordTimingEvent{int note=0,velocity=1;std::int64_t delay=0;};
struct MotionChordTimingPlan{std::array<MotionChordTimingEvent,5> events{};int count=0;};
inline MotionChordTimingPlan motionChordTiming(MotionChordNotes chord,int spacing,bool descending,int velocity,int jitter,int dynamics,std::uint32_t seed) noexcept{
 auto strum=motionStrum(chord,spacing,descending);MotionChordTimingPlan out;out.count=strum.count;std::int64_t last=0;
 for(int i=0;i<out.count;++i){auto h=motionHumanize(seed,std::uint32_t(i),velocity,jitter,dynamics);
  // Preserve the requested note order, including simultaneous events.
  auto delay=std::max(last,strum.events[i].delay+std::int64_t(h.offset));out.events[i]={strum.events[i].note,h.velocity,delay};last=delay;
 }return out;
}
