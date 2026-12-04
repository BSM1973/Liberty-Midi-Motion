#pragma once
#include "MotionChordEngine.h"
#include "MotionProgressionClock.h"
#include <juce_audio_basics/juce_audio_basics.h>
class MotionProgressionPlayer
{
    juce::MidiBuffer scratch;
    MotionChordNotes held{};
    int previousStep=-1,previousCh=1;
    unsigned previousWord=0;
    bool wasActive=false,pending=false;
public:
    void prepare(){scratch.ensureSize(65536);pending=wasActive;}
    void process(juce::MidiBuffer& midi,int samples,double q,double perSample,MotionChordSettings s,int ch,bool enabled,bool playing,bool reset)
    {
        if(samples<=0)return;
        const bool active=enabled&&s.enabled&&s.autoPlay&&s.progression>0;
        if(!active&&!wasActive&&!pending)return;
        ch=std::clamp(ch,1,16);s.sanitize();scratch.clear();
        auto release=[&](int pos){for(int i=0;i<held.count;++i)scratch.addEvent(juce::MidiMessage::noteOff(previousCh,held.notes[i]),pos);held={};previousStep=-1;};
        const bool changed=active!=wasActive||reset||pending||previousWord!=s.pack()||ch!=previousCh;
        if(changed||!playing)release(0);
        wasActive=active;pending=false;previousWord=s.pack();previousCh=ch;
        if(!active){scratch.addEvents(midi,0,samples,0);midi.swapWith(scratch);return;}
        const double duration=double(1<<s.duration);
        const bool run=playing&&std::isfinite(q)&&std::isfinite(perSample)&&perSample>0&&std::abs(q)<1e9;
        auto play=[&](int pos,int step){
            if(previousStep==step)return;
            auto next=motionBuildChord(60+step,s);
            auto contains=[](MotionChordNotes a,int n){for(int i=0;i<a.count;++i)if(a.notes[i]==n)return true;return false;};
            for(int i=0;i<held.count;++i)if(!contains(next,held.notes[i]))scratch.addEvent(juce::MidiMessage::noteOff(ch,held.notes[i]),pos);
            for(int i=0;i<next.count;++i)if(!contains(held,next.notes[i]))scratch.addEvent(juce::MidiMessage::noteOn(ch,next.notes[i],(juce::uint8)100),pos);
            held=next;previousStep=step;
        };
        auto it=midi.begin(),end=midi.end();bool blocked=false;
        auto through=[&](int pos){while(it!=end&&(*it).samplePosition<=pos){auto e=*it;++it;auto m=e.getMessage();int at=std::clamp(e.samplePosition,0,samples-1);
            if(m.isAllNotesOff()||m.isAllSoundOff()){if(m.getChannel()==ch){release(at);blocked=true;}scratch.addEvent(m,at);}
            else if(!m.isNoteOnOrOff()&&!(m.isController()&&m.getControllerNumber()==64))scratch.addEvent(m,at);
        }};
        through(0);
        if(run&&changed&&!blocked){auto n=(std::int64_t)std::floor(q/duration+1e-10);play(0,int((n%4+4)%4));}
        if(run)motionProgressionBoundaries(samples,q,perSample,0.,duration,[&](int pos,int step){through(pos);if(!blocked)play(pos,step);});
        through(samples-1);midi.swapWith(scratch);
    }
    int activeNotes()const noexcept{return held.count;}
};
