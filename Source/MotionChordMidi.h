#pragma once
#include "MotionChordEngine.h"
#include <juce_audio_basics/juce_audio_basics.h>
class MotionChordMidi
{
    MotionChordEngine engine;
    juce::MidiBuffer scratch;
    bool wasActive=false,pending=false;
public:
    void prepare(){scratch.ensureSize(65536);pending=wasActive;}
    void process(juce::MidiBuffer& midi,int samples,MotionChordSettings s,bool disabled,bool reset,unsigned pedalMask)
    {
        if(samples<=0)return;const bool active=s.enabled&&!disabled;
        if(!active&&!wasActive&&!pending)return;
        scratch.clear();
        int pos=0;
        auto emit=[&](int ch,int n,int v,bool on){scratch.addEvent(on?juce::MidiMessage::noteOn(ch,n,(juce::uint8)v):juce::MidiMessage::noteOff(ch,n),pos);};
        if(active!=wasActive||reset||pending)
        {
            engine.panic(0,emit);
            for(int ch=1;ch<=16;++ch){scratch.addEvent(juce::MidiMessage::controllerEvent(ch,64,0),0);scratch.addEvent(juce::MidiMessage::allNotesOff(ch),0);scratch.addEvent(juce::MidiMessage::allSoundOff(ch),0);if(active)engine.pedal(ch,(pedalMask&(1u<<(ch-1)))!=0,emit);}
        }
        wasActive=active;pending=false;
        for(auto event:midi)
        {
            pos=std::clamp(event.samplePosition,0,samples-1);
            // Forward unaffected MIDI directly; avoid constructing heap-backed SysEx messages.
            const auto kind=event.numBytes>0&&event.data?event.data[0]&0xf0u:0u;
            if(!active||event.numBytes!=3||(kind!=0x80u&&kind!=0x90u&&kind!=0xb0u)){if(event.numBytes>0&&event.data)scratch.addEvent(event.data,event.numBytes,pos);continue;}
            const auto m=event.getMessage();const int ch=m.getChannel();
            if(m.isAllNotesOff()||m.isAllSoundOff()){engine.panic(ch,emit);scratch.addEvent(m,pos);}
            else if(m.isController()&&m.getControllerNumber()==64)engine.pedal(ch,m.getControllerValue()>=64,emit);
            else if(m.isController()&&m.getControllerNumber()==121){engine.pedal(ch,false,emit);scratch.addEvent(m,pos);}
            else if(m.isNoteOn())engine.noteOn(ch,m.getNoteNumber(),m.getVelocity(),s,emit);
            else if(m.isNoteOff())engine.noteOff(ch,m.getNoteNumber(),emit);
            else scratch.addEvent(m,pos);
        }
        midi.swapWith(scratch);
    }
    unsigned activeOutputs()const noexcept{return engine.activeOutputs();}
};
