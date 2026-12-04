#pragma once
#include "MotionChordEngine.h"
#include <atomic>
enum class MotionChordParameter{Enabled,Type,Inversion,Voicing,Progression,Tonic,Minor};
inline constexpr int motionChordParamMax(MotionChordParameter p) noexcept{
 switch(p){case MotionChordParameter::Enabled:case MotionChordParameter::Minor:return 1;case MotionChordParameter::Type:return 15;case MotionChordParameter::Inversion:return 4;case MotionChordParameter::Voicing:return 5;case MotionChordParameter::Progression:return 8;case MotionChordParameter::Tonic:return 11;}return 0;
}
inline MotionChordSettings motionChordApplyCC(MotionChordSettings s,MotionChordParameter p,int cc) noexcept{
 int value=(std::clamp(cc,0,127)*motionChordParamMax(p)+63)/127;
 switch(p){case MotionChordParameter::Enabled:s.enabled=value!=0;break;case MotionChordParameter::Type:s.type=value;break;case MotionChordParameter::Inversion:s.inversion=value;break;case MotionChordParameter::Voicing:s.voicing=value;break;case MotionChordParameter::Progression:s.progression=value;break;case MotionChordParameter::Tonic:s.tonic=value;break;case MotionChordParameter::Minor:s.minor=value!=0;break;}s.sanitize();return s;
}
// A bounded attempt prevents an unbounded retry loop in an audio callback.
// Caller can defer the event when another writer wins the race.
inline bool motionTryChordCC(std::atomic<unsigned>& word,MotionChordParameter p,int cc) noexcept{
 unsigned expected=word.load(std::memory_order_relaxed);
 unsigned desired=motionChordApplyCC(MotionChordSettings::decode(expected),p,cc).pack();
 return word.compare_exchange_strong(expected,desired,std::memory_order_relaxed);
}
