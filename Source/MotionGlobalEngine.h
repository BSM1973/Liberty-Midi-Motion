#pragma once
#include "PerformanceState.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <limits>
#include <cmath>
#include <bitset>

// Bounded causal note scheduler. Only the audio thread touches these voices.
class MotionGlobalEngine
{
    using Time=std::int64_t;
    static constexpr Time never=std::numeric_limits<Time>::max();
    struct Voice
    {
        bool used=false,started=false,released=false,inputReleased=false;
        int channel=1,input=0,output=0,velocity=1,releaseVelocity=0;
        bool zeroVelocityOff=false;
        Time on=0,off=never,delay=0,serial=0;
        Voice* inputNext=nullptr;
    };
    std::array<Voice,512> voices{};
    std::array<Voice*,2048> sounding{},inputHead{},inputTail{};
    std::array<int,512> freeSlots{};int freeCount=512;
    juce::MidiBuffer scratch;
    std::array<bool,16> sustain{};
    Time cursor=0,serial=0,nextDue=never;
    double previousBpm=0;
    bool deadlineDirty=true;
    bool prepared=false,flushOnStart=false;
    void freeVoice(Voice& v) noexcept
    {
        if(!v.used)return;
        v.used=false;freeSlots[freeCount++]=(int)(&v-voices.data());
    }
    Voice* allocateVoice() noexcept {return freeCount>0?&voices[freeSlots[--freeCount]]:nullptr;}
    void enqueueInput(Voice& v) noexcept
    {
        const int key=(v.channel-1)*128+v.input;
        if(inputTail[key])inputTail[key]->inputNext=&v;else inputHead[key]=&v;
        inputTail[key]=&v;
    }
    Voice* dequeueInput(int key) noexcept
    {
        auto* v=inputHead[key];if(!v)return nullptr;
        inputHead[key]=v->inputNext;if(!inputHead[key])inputTail[key]=nullptr;
        v->inputNext=nullptr;return v;
    }
    void clearChannel(int ch) noexcept
    {
        if(freeCount!=512)for(auto& v:voices)if(v.used&&v.channel==ch)freeVoice(v);
        for(int n=0;n<128;++n){const int k=(ch-1)*128+n;sounding[k]=nullptr;inputHead[k]=nullptr;inputTail[k]=nullptr;}
        deadlineDirty=true;
    }
    void startVoice(Voice& v,int pos)
    {
        auto& current=sounding[(v.channel-1)*128+v.output];
        if(current&&current!=&v)
        {
            auto& old=*current;
            scratch.addEvent(juce::MidiMessage::noteOff(old.channel,old.output),pos);
            old.released=true;if(old.inputReleased)freeVoice(old);
        }
        scratch.addEvent(juce::MidiMessage::noteOn(v.channel,v.output,(juce::uint8)v.velocity),pos);
        v.started=true;current=&v;
    }
    void endVoice(Voice& v,int pos)
    {
        const auto msg=v.zeroVelocityOff?juce::MidiMessage::noteOn(v.channel,v.output,(juce::uint8)0):
                    juce::MidiMessage::noteOff(v.channel,v.output,(juce::uint8)v.releaseVelocity);
        scratch.addEvent(msg,pos);v.released=true;
        auto& current=sounding[(v.channel-1)*128+v.output];if(current==&v)current=nullptr;
        if(v.inputReleased)freeVoice(v);
    }
    // Only identity bursts with no pending events or collisions. Keep original
    // MIDI bytes and positions, while updating exactly the same voice index.
    bool identityBurst(juce::MidiBuffer& midi,int samples,Time base)
    {
        if(freeCount==512){nextDue=never;deadlineDirty=false;}
        if(deadlineDirty||nextDue!=never||!scratch.isEmpty())return false;
        std::bitset<2048> seen;int kind=0,count=0;
        for(auto event:midi)
        {
            const auto m=event.getMessage();
            if(event.samplePosition<0||event.samplePosition>=samples)return false;
            const int ch=m.getChannel();
            if(m.isAllNotesOff()||m.isAllSoundOff())
            {if(kind||freeCount!=512||sustain[ch-1])return false;continue;}
            if(m.isController()&&(m.getControllerNumber()==64||m.getControllerNumber()==121))return false;
            if(!m.isNoteOnOrOff())continue;
            const int current=m.isNoteOn()?1:2,key=(ch-1)*128+m.getNoteNumber();
            if((kind&&kind!=current)||seen.test(key))return false;
            kind=current;seen.set(key);++count;
            if(kind==1){if(inputHead[key]||sounding[key]||count>freeCount)return false;}
            else
            {
                auto* v=inputHead[key];
                if(!v||v->inputNext||!v->started||v->released||v->inputReleased||v->output!=v->input||v->delay||v->off!=never||sounding[key]!=v)return false;
            }
        }
        if(!kind)return false;
        for(auto event:midi)
        {
            const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
            const int ch=m.getChannel(),note=m.getNoteNumber(),key=(ch-1)*128+note;
            if(kind==1)
            {
                auto* v=allocateVoice();*v=Voice{};v->used=true;v->started=true;v->channel=ch;v->input=v->output=note;v->velocity=m.getVelocity();v->on=base+event.samplePosition;v->serial=serial++;enqueueInput(*v);sounding[key]=v;
            }
            else {auto* v=dequeueInput(key);sounding[key]=nullptr;freeVoice(*v);}
        }
        return true;
    }
    void emitDue(Time limit,bool inclusive,Time base)
    {
        if(!deadlineDirty&&(nextDue>limit||(!inclusive&&nextDue==limit)))return;
        for(;;)
        {
            Voice* best=nullptr;Time due=never;bool isOn=false;
            for(auto& v:voices)if(v.used&&!v.released)
            {
                const bool on=!v.started;const Time t=on?v.on:v.off;
                if(t==never)continue;
                if(!best||t<due||(t==due&&((!on&&isOn)||(on==isOn&&v.serial<best->serial))))
                {best=&v;due=t;isOn=on;}
            }
            nextDue=due;deadlineDirty=false;
            if(!best||due>limit||(!inclusive&&due==limit))break;
            const int pos=(int)std::max<Time>(0,due-base);
            auto& v=*best;
            if(isOn)startVoice(v,pos);else endVoice(v,pos);
        }
    }
public:
    MotionGlobalEngine() noexcept {for(int i=0;i<512;++i)freeSlots[i]=511-i;}
    int allocatedVoices() const noexcept {return 512-freeCount;}
    MotionGlobalEngine(const MotionGlobalEngine&)=delete;
    MotionGlobalEngine& operator=(const MotionGlobalEngine&)=delete;
    void prepare(int maxBlock)
    {
        juce::ignoreUnused(maxBlock);
        scratch.ensureSize(65536);
        if(prepared)flushOnStart=true;
        previousBpm=0;deadlineDirty=true;
        prepared=true;
    }
    void process(juce::MidiBuffer& midi,int samples,double sampleRate,double bpm,double phaseQuarter,
                 const PerformanceState::Values& values,bool bypass,int division=16,bool discontinuity=false)
    {
        if(samples<=0)return;
        scratch.clear();
        const Time base=cursor;
        bpm=std::clamp(bpm,20.0,400.0);
        const double step=std::max(1.0,sampleRate*60.0/bpm*4.0/std::clamp(division,4,32));
        // Retiming remaining deadlines, not elapsed time or already emitted notes.
        if(previousBpm>0&&std::abs(previousBpm-bpm)>1e-8&&!discontinuity&&!flushOnStart)
        {
            const double ratio=previousBpm/bpm;
            auto rescale=[&](Time t){return t==never||t<=base?t:base+(Time)std::llround((t-base)*ratio);};
            for(auto& v:voices)if(v.used&&!v.released)
            {
                if(!v.started)v.on=rescale(v.on);
                v.off=rescale(v.off);
                v.delay=(Time)std::llround(v.delay*ratio);
                if(!v.started&&v.off!=never)v.off=std::max(v.off,v.on+1);
            }
            deadlineDirty=true;
        }
        previousBpm=bpm;
        const int transpose=bypass?0:values[0],velocity=bypass?100:values[1],gate=bypass?100:values[2],swing=bypass?0:values[3];
        if(flushOnStart||discontinuity)
        {
            for(int ch=1;ch<=16;++ch){clearChannel(ch);if(sustain[ch-1])scratch.addEvent(juce::MidiMessage::controllerEvent(ch,64,0),0);sustain[ch-1]=false;scratch.addEvent(juce::MidiMessage::allNotesOff(ch),0);scratch.addEvent(juce::MidiMessage::allSoundOff(ch),0);}
            flushOnStart=false;
        }
        if(transpose==0&&velocity==100&&gate==100&&swing==0&&!discontinuity&&identityBurst(midi,samples,base)){cursor+=samples;return;}
        for(const auto e:midi)
        {
            const auto m=e.getMessage();const int pos=std::clamp(e.samplePosition,0,samples-1);const Time t=base+pos;
            const int ch=m.getChannel();
            const bool reset=m.isAllNotesOff()||m.isAllSoundOff();
            emitDue(t,!reset,base);
            if(reset)
            {
                clearChannel(ch);
                if(sustain[ch-1]){scratch.addEvent(juce::MidiMessage::controllerEvent(ch,64,0),pos);sustain[ch-1]=false;}
                scratch.addEvent(m,pos);continue;
            }
            if(m.isController()&&m.getControllerNumber()==64&&ch>=1&&ch<=16)sustain[ch-1]=m.getControllerValue()>=64;
            if(m.isController()&&m.getControllerNumber()==121&&ch>=1&&ch<=16)sustain[ch-1]=false;
            if(m.isNoteOn())
            {
                Voice* v=allocateVoice();
                if(!v)
                {
                    // Fail closed on bounded queue overflow, rather than leave notes stuck.
                    clearChannel(ch);
                    if(sustain[ch-1]){scratch.addEvent(juce::MidiMessage::controllerEvent(ch,64,0),pos);sustain[ch-1]=false;}
                    scratch.addEvent(juce::MidiMessage::allNotesOff(ch),pos);
                    scratch.addEvent(juce::MidiMessage::allSoundOff(ch),pos);
                    v=allocateVoice();
                    if(!v)continue;
                }
                const double q=std::isfinite(phaseQuarter)?phaseQuarter*division/4.0+pos/step:(double)t/step;
                const bool odd=std::fmod(std::floor(q+1e-8),2.0)!=0.0;
                const Time delay=odd?(Time)std::llround(step*swing/100.0):0;
                *v=Voice{};v->used=true;v->channel=ch;v->input=m.getNoteNumber();
                v->output=std::clamp(v->input+transpose,0,127);
                v->velocity=std::clamp((m.getVelocity()*velocity+50)/100,1,127);
                v->serial=serial++;v->delay=delay;v->on=t+delay;enqueueInput(*v);
                if(gate<100)v->off=v->on+std::max<Time>(1,(Time)std::llround(step*gate/100.0));
                if(delay==0)
                {
                    startVoice(*v,pos);
                    if(v->off!=never)nextDue=std::min(nextDue,v->off);
                }
                else nextDue=std::min(nextDue,v->on);
            }
            else if(m.isNoteOff())
            {
                Voice* v=dequeueInput((ch-1)*128+m.getNoteNumber());
                if(!v){if(!sounding[(ch-1)*128+m.getNoteNumber()])scratch.addEvent(m,pos);continue;}
                v->inputReleased=true;
                if(v->released){freeVoice(*v);continue;}
                const Time release=std::max(v->on,t+v->delay);
                if(release<=v->off)
                {
                    v->off=release;v->releaseVelocity=m.getVelocity();v->zeroVelocityOff=(m.getRawData()[0]&0xf0)==0x90;
                }
                if(v->started&&v->off<=t)endVoice(*v,pos);
                else if(v->started)nextDue=std::min(nextDue,v->off);
            }
            else scratch.addEvent(m,pos);
        }
        emitDue(base+samples,false,base);
        midi.swapWith(scratch);cursor+=samples;
    }
};
