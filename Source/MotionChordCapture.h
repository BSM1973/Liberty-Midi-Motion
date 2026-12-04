#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
// Audio-thread-owned bounded capture. Read or reset only after recording stops.
struct MotionCapturedNote { std::int64_t tick=0; int channel=1,note=0,velocity=0; bool on=false; };
template<std::size_t Capacity> class MotionChordCapture {
 static_assert(Capacity>0,"Capture needs storage");
 std::array<MotionCapturedNote,Capacity> events{};
 std::size_t used=0; bool recording=false,overflow=false;
public:
 void start() noexcept {used=0;overflow=false;recording=true;}
 void stop() noexcept {recording=false;}
 bool isRecording()const noexcept{return recording;}
 bool overflowed()const noexcept{return overflow;}
 std::size_t size()const noexcept{return used;}
 const MotionCapturedNote* data()const noexcept{return events.data();}
 bool append(MotionCapturedNote e) noexcept {
  if(!recording||e.tick<0||e.channel<1||e.channel>16||e.note<0||e.note>127||e.velocity<0||e.velocity>127||(e.on&&e.velocity==0))return false;
  if(used&&e.tick<events[used-1].tick)return false;
  if(used==Capacity){overflow=true;recording=false;return false;}
  if(!e.on)e.velocity=0;
  events[used++]=e;return true;
 }
};
