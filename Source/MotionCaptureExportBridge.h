#pragma once
#include "MotionChordCapture.h"
#include "MotionChordMidiExport.h"
#include <array>
#include <limits>
// Offline: only export completed, non-overflowed captures after the recording
// thread has handed ownership to the caller. Reject unmatched note lifetimes.
template<std::size_t N> bool motionExportCapture(const MotionChordCapture<N>& capture,std::vector<std::uint8_t>& out,int ppq=480){
 if(capture.isRecording()||capture.overflowed()||!capture.size()||capture.size()>1000000)return false;
 std::array<unsigned,2048> held{};std::vector<MotionExportEvent> events;events.reserve(capture.size());
 const auto origin=capture.data()[0].tick;
 for(std::size_t i=0;i<capture.size();++i){auto e=capture.data()[i];auto tick=e.tick-origin;
 if(tick<0||tick>std::numeric_limits<std::uint32_t>::max())return false;
 auto& n=held[(e.channel-1)*128+e.note];if(e.on)++n;else{if(!n)return false;--n;}
 events.push_back({std::uint32_t(tick),e.channel,e.note,e.velocity,e.on});}
 for(auto n:held)if(n)return false;
 return motionExportChordMidi(events.data(),events.size(),out,ppq);
}
