#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include "MotionChordEngine.h"
struct MotionStrumEvent { int note=0; std::int64_t delay=0; };
struct MotionStrumPlan { std::array<MotionStrumEvent,5> events{}; int count=0; };
inline MotionStrumPlan motionStrum(MotionChordNotes chord,int spacing,bool descending) noexcept {
 MotionStrumPlan out; out.count=std::clamp(chord.count,0,5);
 std::sort(chord.notes.begin(),chord.notes.begin()+out.count);
 for(int i=0;i<out.count;++i) out.events[i]={std::clamp(chord.notes[descending?out.count-1-i:i],0,127),std::int64_t(i)*std::max(0,spacing)};
 return out;
}
