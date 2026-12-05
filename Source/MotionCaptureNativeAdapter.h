#pragma once
#include "MotionCaptureExportBridge.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
// Audio-thread-owned recorder; no UI reads before explicit ownership handoff.
// Accumulates musical time at 480 PPQ across tempo and block changes.
template<std::size_t N> class MotionCaptureNativeAdapter{
 MotionChordCapture<N> capture;
 double cursor=0;bool invalid=false;
public:
 void start()noexcept{capture.start();cursor=0;invalid=false;}
 void stop()noexcept{capture.stop();}
 bool record(const juce::MidiBuffer& m,int samples,double sampleRate,double bpm)noexcept{
 if(!capture.isRecording())return false;
 if(samples<0||!std::isfinite(sampleRate)||sampleRate<1||!std::isfinite(bpm)||bpm<=0){invalid=true;capture.stop();return false;}
 const double step=bpm*8.0/sampleRate,end=cursor+samples*step;
 if(!std::isfinite(end)||end>double(0x0fffffffu)){invalid=true;capture.stop();return false;}
 for(auto e:m){const auto msg=e.getMessage();if(!msg.isNoteOnOrOff())continue;
 if(e.samplePosition<0||e.samplePosition>=samples||!capture.append({std::int64_t(std::llround(cursor+e.samplePosition*step)),msg.getChannel(),msg.getNoteNumber(),msg.getVelocity(),msg.isNoteOn()})){invalid=true;capture.stop();return false;}
 }cursor=end;return true;
 }
 bool exportMidi(std::vector<std::uint8_t>& out)const{return !invalid&&motionExportCapture(capture,out,480);}
};
