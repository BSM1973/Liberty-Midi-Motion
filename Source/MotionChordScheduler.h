#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
struct MotionScheduledNote {std::int64_t sample=0; int channel=1,note=0,velocity=0;bool on=false;};
template<std::size_t Capacity> class MotionChordScheduler {
 std::array<MotionScheduledNote,Capacity> queue{};std::size_t used=0;std::int64_t cursor=0;
public:
 std::size_t size()const noexcept{return used;}
 bool canSchedule(std::size_t n,std::int64_t maxDelay)const noexcept{return n<=Capacity-used&&maxDelay>=0&&maxDelay<=std::numeric_limits<std::int64_t>::max()-cursor;}
 void clear() noexcept{used=0;cursor=0;}
 bool schedule(std::int64_t delay,int ch,int note,int velocity,bool on) noexcept{
 if(used==Capacity||delay<0||delay>std::numeric_limits<std::int64_t>::max()-cursor||ch<1||ch>16||note<0||note>127||velocity<0||velocity>127||(on&&!velocity))return false;
 MotionScheduledNote e{cursor+delay,ch,note,on?velocity:0,on};std::size_t i=used++;
 while(i&&queue[i-1].sample>e.sample){queue[i]=queue[i-1];--i;}queue[i]=e;return true;
 }
 template<class Emit> bool process(int samples,Emit emit) noexcept{
 if(samples<0||samples>std::numeric_limits<std::int64_t>::max()-cursor)return false;
 auto end=cursor+samples;std::size_t i=0;
 for(;i<used&&queue[i].sample<end;++i)emit(queue[i],int(queue[i].sample-cursor));
 for(std::size_t j=i;j<used;++j)queue[j-i]=queue[j];used-=i;cursor=end;return true;
 }
};
