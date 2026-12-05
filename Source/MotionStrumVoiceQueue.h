#pragma once
#include "MotionStrumSchedulerBridge.h"
#include <array>
// Fixed gate chord emitter. Single audio-thread owner. Shares overlapping output
// notes until all scheduled note lifetimes finish. No dynamic allocation.
template<std::size_t N> class MotionStrumVoiceQueue {
 MotionChordScheduler<N> queue;
 std::array<unsigned,2048> held{};
public:
 bool schedule(const MotionChordTimingPlan& p,int ch,std::int64_t gate) noexcept{return motionScheduleChord(queue,p,ch,gate);}
 std::size_t pending()const noexcept{return queue.size();}
 template<class Emit> bool process(int samples,Emit emit) noexcept{
 return queue.process(samples,[&](MotionScheduledNote e,int pos){auto& n=held[(e.channel-1)*128+e.note];
 if(e.on){if(n++==0)emit(e,pos);}else if(n&&--n==0)emit(e,pos);});}
 template<class Emit> void panic(Emit emit) noexcept{
 queue.clear();for(int i=0;i<2048;++i)if(held[i]){held[i]=0;emit(MotionScheduledNote{0,i/128+1,i%128,0,false},0);}}
};
