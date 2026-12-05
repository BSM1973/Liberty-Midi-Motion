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
 for(auto e:m){if(e.numBytes!=3||e.data==nullptr)continue;const auto status=e.data[0];const auto kind=status&0xf0u;if(kind!=0x80u&&kind!=0x90u)continue;const int channel=(status&15u)+1,note=e.data[1],velocity=e.data[2];const bool on=kind==0x90u&&velocity!=0;
 if(e.samplePosition<0||e.samplePosition>=samples||!capture.append({std::int64_t(std::llround(cursor+e.samplePosition*step)),channel,note,velocity,on})){invalid=true;capture.stop();return false;}
 }cursor=end;return true;
 }
 bool exportMidi(std::vector<std::uint8_t>& out)const{return !invalid&&motionExportCapture(capture,out,480);}
};
