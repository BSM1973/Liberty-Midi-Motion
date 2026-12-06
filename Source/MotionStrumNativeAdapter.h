#pragma once
#include "MotionStrumVoiceQueue.h"
#include <juce_audio_basics/juce_audio_basics.h>
// Fixed gate trigger adapter. Not a held-note strum mode; input note-offs are consumed.
class MotionStrumNativeAdapter {
 MotionStrumVoiceQueue<4096> queue;
 juce::MidiBuffer scratch;
 bool dropped=false;
public:
 void prepare(){scratch.ensureSize(65536);}
 bool overflowed()const noexcept{return dropped;}
 void process(juce::MidiBuffer& midi,int samples,MotionChordSettings s,int spacing,int gate,bool descending,bool reset){
 if(samples<=0)return;
 scratch.clear();int cursor=0;
 auto emit=[&](MotionScheduledNote e,int p){scratch.addEvent(e.on?juce::MidiMessage::noteOn(e.channel,e.note,(juce::uint8)e.velocity):juce::MidiMessage::noteOff(e.channel,e.note),cursor+p);};
 if(reset){queue.panic(emit);dropped=false;}
 for(auto event:midi){
 const int pos=std::clamp(event.samplePosition,cursor,samples-1);
 queue.process(pos-cursor,emit);cursor=pos;
 const auto* d=event.data;const auto n=event.numBytes;
 if(n==3&&d!=nullptr){
 const auto kind=d[0]&0xf0u;const int ch=(d[0]&15u)+1;
 if(kind==0xb0u&&(d[1]==120||d[1]==123)){queue.panic(emit);scratch.addEvent(d,n,pos);continue;}
 if(kind==0x90u&&d[2]!=0){
 auto plan=motionChordTiming(motionBuildChord(d[1],s),spacing,descending,d[2],0,0,0);
 if(!queue.schedule(plan,ch,std::max(1,gate)))dropped=true;continue;
 }
 if(kind==0x80u||kind==0x90u)continue;
 }
 scratch.addEvent(d,n,pos);
 }
 queue.process(samples-cursor,emit);midi.swapWith(scratch);
 }
};
