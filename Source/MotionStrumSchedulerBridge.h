#pragma once
#include "MotionChordTimingPlan.h"
#include "MotionChordScheduler.h"
#include <limits>
// Schedules a complete fixed-gate chord or leaves the queue unchanged.
// Only a single audio-thread owner may access the queue.
template<std::size_t N> bool motionScheduleChord(MotionChordScheduler<N>& queue,const MotionChordTimingPlan& plan,int channel,std::int64_t gate) noexcept {
 if(plan.count<0||plan.count>5||channel<1||channel>16||gate<=0)return false;
 std::int64_t last=0;
 for(int i=0;i<plan.count;++i){auto e=plan.events[i];if(e.note<0||e.note>127||e.velocity<1||e.velocity>127||e.delay<last||e.delay>std::numeric_limits<std::int64_t>::max()-gate)return false;
 for(int j=0;j<i;++j)if(plan.events[j].note==e.note)return false;last=e.delay;}
 if(!queue.canSchedule(std::size_t(plan.count)*2,last+gate))return false;
 for(int i=0;i<plan.count;++i){auto e=plan.events[i];queue.schedule(e.delay,channel,e.note,e.velocity,true);queue.schedule(e.delay+gate,channel,e.note,0,false);}
 return true;
}
