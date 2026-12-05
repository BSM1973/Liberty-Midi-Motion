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
 const auto m=event.getMessage();
 if(m.isAllNotesOff()||m.isAllSoundOff()){queue.panic(emit);scratch.addEvent(m,pos);}
 else if(m.isNoteOn()){
 auto plan=motionChordTiming(motionBuildChord(m.getNoteNumber(),s),spacing,descending,m.getVelocity(),0,0,0);
 if(!queue.schedule(plan,m.getChannel(),std::max(1,gate)))dropped=true;
 }else if(!m.isNoteOff())scratch.addEvent(m,pos);
 }
 queue.process(samples-cursor,emit);midi.swapWith(scratch);
 }
};
