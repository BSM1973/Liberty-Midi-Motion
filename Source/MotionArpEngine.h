#pragma once
#include "MotionArpSettings.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>

// Monophonic arpeggiator. Original channels are retained. Fixed audio-thread storage.
class MotionArpEngine
{
    struct Key{int count=0,velocity=1;std::uint64_t order=0;};
    struct Candidate{int note=0,ch=1,velocity=1,oct=0;std::uint64_t order=0;};
    std::array<Key,2048> held{};
    std::array<Candidate,16384> choices{};
    std::uint64_t order=0,index=0;
    std::uint32_t random=0x5c82a491u;
    int soundingNote=-1,soundingChannel=1,heldCount=0;
    std::int64_t cursor=0,offAt=0;
    bool wasEnabled=false,prepared=false,resetPending=false;
    int previousMode=-1,previousOctaves=0;
    juce::MidiBuffer scratch;
    void release(int pos)
    {
        if(soundingNote>=0)scratch.addEvent(juce::MidiMessage::noteOff(soundingChannel,soundingNote),pos);
        soundingNote=-1;
    }
    void clear(int channel=0)
    {
        if(channel==0){for(auto& k:held)k=Key{};heldCount=0;index=0;}
        else for(int n=0;n<128;++n){auto& k=held[(channel-1)*128+n];if(k.count>0)--heldCount;k=Key{};}
        if(!heldCount)index=0;
    }
    void step(int pos,std::int64_t t,double stepSamples,const MotionArpSettings& a)
    {
        release(pos);
        if(!heldCount)return;
        int n=0;
        for(int pitch=0;pitch<128;++pitch)for(int oct=0;oct<a.octaves&&oct*12<=pitch;++oct)for(int ch=1;ch<=16;++ch)
        {
            const auto& k=held[(ch-1)*128+pitch-oct*12];
            if(k.count>0)choices[n++]={pitch,ch,k.velocity,oct,k.order};
        }
        if(!n)return;
        int which=0;
        if(a.mode==5)
        {
            std::sort(choices.begin(),choices.begin()+n,[](const Candidate& x,const Candidate& y){return x.oct!=y.oct?x.oct<y.oct:x.order!=y.order?x.order<y.order:x.ch<y.ch;});
            which=(int)(index%(std::uint64_t)n);
        }
        else if(a.mode==4)
        {
            random^=random<<13;random^=random>>17;random^=random<<5;which=(int)(random%(unsigned)n);
        }
        else if(a.mode==2||a.mode==3)
        {
            const int cycle=std::max(1,n*2-2),phase=(int)(index%(std::uint64_t)cycle);
            which=phase<n?phase:cycle-phase;if(a.mode==3)which=n-1-which;
        }
        else {which=(int)(index%(std::uint64_t)n);if(a.mode==1)which=n-1-which;}
        const auto c=choices[which];++index;
        scratch.addEvent(juce::MidiMessage::noteOn(c.ch,c.note,(juce::uint8)c.velocity),pos);
        soundingNote=c.note;soundingChannel=c.ch;offAt=t+std::max<std::int64_t>(1,(std::int64_t)std::llround(stepSamples*a.gate/100.0));
        playedNote.store(c.note);playedStep.store((int)((index-1)%32));
    }
public:
    std::atomic<int> playedNote{-1},playedStep{-1},heldKeys{0};
    void prepare(){scratch.ensureSize(65536);resetPending=prepared&&wasEnabled;prepared=true;}
    void process(juce::MidiBuffer& midi,int samples,double sampleRate,double bpm,double quarter,MotionArpSettings a,bool bypass,bool discontinuity)
    {
        if(samples<=0)return;
        a.sanitize();const bool enabled=a.enabled&&!bypass;
        const bool transition=enabled!=wasEnabled;
        if(!enabled&&!wasEnabled&&!resetPending){cursor+=samples;return;}
        scratch.clear();
        if(transition||discontinuity||resetPending)
        {
            release(0);clear();playedNote.store(-1);playedStep.store(-1);
            // Stop the previous mode's notes and cancel downstream deferred voices.
            for(int ch=1;ch<=16;++ch){scratch.addEvent(juce::MidiMessage::allNotesOff(ch),0);scratch.addEvent(juce::MidiMessage::allSoundOff(ch),0);}
        }
        resetPending=false;wasEnabled=enabled;
        if(!enabled)
        {
            for(auto e:midi)scratch.addEvent(e.getMessage(),e.samplePosition);
            midi.swapWith(scratch);heldKeys.store(0);cursor+=samples;return;
        }
        if(a.mode!=previousMode||a.octaves!=previousOctaves){index=0;previousMode=a.mode;previousOctaves=a.octaves;}
        const double qStep=MotionArpSettings::quarters[(size_t)a.rate];
        const double perSample=std::clamp(bpm,20.0,400.0)/(60.0*sampleRate),stepSamples=qStep/perSample;
        if(!std::isfinite(quarter))quarter=cursor*perSample;
        double nextQ=std::ceil(quarter/qStep-1e-9)*qStep;
        auto nextPosition=[&](){return (int)std::max(0.0,std::ceil((nextQ-quarter)/perSample-1e-7));};
        int next=nextPosition();
        auto it=midi.begin(),end=midi.end();
        for(int pos=0;pos<samples;++pos)
        {
            const auto t=cursor+pos;
            if(soundingNote>=0&&offAt<=t)release(pos);
            while(it!=end&&(*it).samplePosition<=pos)
            {
                const auto m=(*it).getMessage();++it;
                const int ch=m.getChannel();
                if(m.isAllNotesOff()||m.isAllSoundOff())
                {
                    if(soundingNote>=0&&soundingChannel==ch)release(pos);
                    clear(ch);scratch.addEvent(m,pos);
                }
                else if(m.isNoteOn())
                {
                    auto& k=held[(ch-1)*128+m.getNoteNumber()];
                    if(k.count==0){++heldCount;k.order=++order;}k.count=std::min(k.count+1,65535);k.velocity=m.getVelocity();
                }
                else if(m.isNoteOff())
                {
                    auto& k=held[(ch-1)*128+m.getNoteNumber()];
                    if(k.count>0&&--k.count==0)--heldCount;
                    if(!heldCount){release(pos);index=0;playedNote.store(-1);playedStep.store(-1);}
                }
                else scratch.addEvent(m,pos);
            }
            if(pos>=next)
            {
                if(heldCount)step(pos,t,stepSamples,a);
                nextQ+=qStep;next=nextPosition();
            }
        }
        heldKeys.store(heldCount);
        midi.swapWith(scratch);cursor+=samples;
    }
};
