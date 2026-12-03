#pragma once
#include "MotionSeqSettings.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <limits>
#include <cstdint>
// Monophonic, note-triggered, host-grid sequencer. Disabled path preserves MIDI.
class MotionSeqEngine
{
    struct Key{int count=0,index=-1;std::uint64_t order=0;};
    std::array<Key,2048> held{};
    std::array<int,2048> selected{};std::array<bool,16> sustain{};
    int keys=0,root=-1,rootChannel=1,playingNote=-1,playingChannel=1;
    std::uint64_t order=0;
    std::int64_t cursor=0,offAt=0;
    std::uint32_t random=0x491ca8b5u,probRandom=0x86b9c15du;
    int repeatsLeft=0,repeatNote=0,repeatChannel=1,repeatVelocity=100,repeatGate=70,repeatRoot=-1;
    double repeatQ=0,repeatInterval=0;
    bool enabledBefore=false,prepared=false,pending=false;
    double previousBpm=0,lastBar=std::numeric_limits<double>::quiet_NaN();
    MotionSeqSettings activePattern;
    double previousEndQ=std::numeric_limits<double>::quiet_NaN(),previousLastQ=0;
    int previousRate=-1,previousSwing=-1;
    juce::MidiBuffer scratch;
    void release(int pos){if(playingNote>=0)scratch.addEvent(juce::MidiMessage::noteOff(playingChannel,playingNote),pos);playingNote=-1;}
    void addKey(int id)noexcept
    {auto& k=held[id];if(k.index>=0)return;k.index=keys;selected[keys++]=id;}
    void removeKey(int id)noexcept
    {auto& k=held[id];if(k.index<0)return;const int at=k.index,last=selected[--keys];if(at<keys){selected[at]=last;held[last].index=at;}k=Key{};}
    void findRoot()noexcept
    {
        root=-1;std::uint64_t best=0;
        for(int i=0;i<keys;++i){const int id=selected[i];if(held[id].order>=best){best=held[id].order;root=id%128;rootChannel=id/128+1;}}
    }
    void prunePedal(int channel)noexcept
    {
        for(int i=0;i<keys;){const int id=selected[i];if(id/128+1==channel&&held[id].count==0)removeKey(id);else ++i;}
        findRoot();
    }
    void clear(int channel=0)noexcept
    {
        const int oldRoot=root,oldChannel=rootChannel;
        for(int i=0;i<keys;){const int id=selected[i];if(channel==0||id/128+1==channel)removeKey(id);else ++i;}
        if(channel==0)sustain.fill(false);else sustain[channel-1]=false;
        findRoot();
        // A panic on an unrelated channel must not cancel the retained root's ratchets.
        if(channel==0||channel==oldChannel||root!=oldRoot||rootChannel!=oldChannel)repeatsLeft=0;
    }
    void clearVisual()noexcept{for(auto& x:visualSteps)x.store(0,std::memory_order_relaxed);}
public:
    std::atomic<int> playedStep{-1},heldRoot{-1},playingSlot{-1};
    std::atomic<int> retainedKeys{0};std::array<std::atomic<unsigned>,16> visualSteps{};
    MotionSeqEngine()noexcept{clearVisual();}
    void prepare(){scratch.ensureSize(65536);pending=prepared&&enabledBefore;prepared=true;previousBpm=0;previousEndQ=std::numeric_limits<double>::quiet_NaN();}
    void process(juce::MidiBuffer& midi,int samples,double sampleRate,double bpm,double quarter,const MotionSeqSettings& requested,bool bypass,bool reset,double barQuarter=0,double barOrigin=0,unsigned inputPedalMask=0)
    {
        if(samples<=0)return;const bool enabled=requested.enabled&&!bypass;
        if(!enabled&&!enabledBefore&&!pending){cursor+=samples;return;}
        scratch.clear();
        if(enabled!=enabledBefore||reset||pending)
        {
            release(0);clear();clearVisual();retainedKeys.store(0);playedStep.store(-1);playingSlot.store(-1);lastBar=std::numeric_limits<double>::quiet_NaN();previousEndQ=std::numeric_limits<double>::quiet_NaN();activePattern=requested;
            if(enabled)for(int ch=1;ch<=16;++ch)sustain[ch-1]=(inputPedalMask&(1u<<(ch-1)))!=0;
            for(int ch=1;ch<=16;++ch){scratch.addEvent(juce::MidiMessage::allNotesOff(ch),0);scratch.addEvent(juce::MidiMessage::allSoundOff(ch),0);}
        }
        enabledBefore=enabled;pending=false;
        if(!enabled){for(auto e:midi)scratch.addEvent(e.getMessage(),e.samplePosition);midi.swapWith(scratch);heldRoot.store(-1);cursor+=samples;return;}
        bpm=std::clamp(bpm,20.0,400.0);sampleRate=std::max(1.0,sampleRate);
        if(playingNote>=0&&previousBpm>0&&offAt>cursor&&bpm!=previousBpm)
            offAt=cursor+std::max<std::int64_t>(1,(std::int64_t)std::llround((offAt-cursor)*previousBpm/bpm));
        previousBpm=bpm;const double perSample=bpm/(60.0*sampleRate);
        if(!std::isfinite(quarter))quarter=cursor*perSample;
        const auto barStart=[&](double q){return barQuarter>0?barOrigin+std::floor((q-barOrigin)/barQuarter+1e-9)*barQuarter:q;};
        constexpr double epsilon=1e-9;
        const bool continuous=std::isfinite(previousEndQ)&&std::abs(quarter-previousEndQ)<=epsilon*4;
        const auto startBar=barStart(quarter);
        const bool changedBar=std::isfinite(lastBar)&&std::abs(startBar-lastBar)>1e-7;
        const bool slotChangesNow=activePattern.slot!=requested.slot&&(!keys||barQuarter<=0||changedBar||!std::isfinite(lastBar));
        if(!keys||barQuarter<=0||changedBar||!std::isfinite(lastBar)||activePattern.slot==requested.slot)
        {
            if(activePattern.slot!=requested.slot){release(0);repeatsLeft=0;clearVisual();playedStep.store(-1);}
            activePattern=requested;
        }
        playingSlot.store(activePattern.slot,std::memory_order_relaxed);
        const auto finishBlock=[&](){previousEndQ=quarter+samples*perSample;previousLastQ=quarter+(samples-1)*perSample;previousRate=activePattern.rate;previousSwing=activePattern.swing;lastBar=barStart(previousLastQ);};
        if(!keys&&playingNote<0&&!repeatsLeft&&midi.isEmpty()&&scratch.isEmpty())
        {finishBlock();heldRoot.store(-1,std::memory_order_relaxed);retainedKeys.store(0,std::memory_order_relaxed);cursor+=samples;return;}
        auto a=activePattern;double dq=1.0/(1<<a.rate);
        if(continuous&&previousRate>=0&&(previousRate!=a.rate||previousSwing!=a.swing))repeatsLeft=0;
        auto gridQ=[&](std::int64_t g){return (g+(g%2!=0?a.swing/100.0:0.0))*dq;};
        auto gridAt=[&](double q){auto g=(std::int64_t)std::floor(q/dq)-1;while(gridQ(g)<q-1e-9)++g;return g;};
        // A grid event strictly after the previous last sample belongs to this block,
        // even if its ideal PPQ is before this block's first sample. Never backdate a seek.
        double firstQ=quarter;
        if(continuous&&keys&&previousRate==a.rate&&previousSwing==a.swing)
            firstQ=std::max(previousLastQ+2*epsilon,quarter-std::max(perSample,quarter-previousLastQ));
        if(slotChangesNow&&barQuarter>0)firstQ=std::max(firstQ,startBar);
        auto grid=gridAt(firstQ);
        auto positionFor=[&](double q){return (int)std::clamp(std::ceil((q-quarter-epsilon)/perSample),0.0,(double)std::numeric_limits<int>::max());};
        auto nextPosition=[&](){return positionFor(gridQ(grid));};
        int next=nextPosition(),pos=0;
        const double switchQ=startBar+barQuarter;
        int switchAt=barQuarter>0&&activePattern.slot!=requested.slot?positionFor(switchQ):samples;auto it=midi.begin(),end=midi.end();
        while(pos<samples)
        {
            const auto time=cursor+pos;if(playingNote>=0&&offAt<=time)release(pos);
            if(pos>=switchAt&&activePattern.slot!=requested.slot){release(pos);repeatsLeft=0;clearVisual();activePattern=requested;a=activePattern;dq=1.0/(1<<a.rate);grid=gridAt(switchQ);next=nextPosition();switchAt=samples;playingSlot.store(a.slot,std::memory_order_relaxed);playedStep.store(-1);}
            while(it!=end&&(*it).samplePosition<=pos)
            {
                const auto m=(*it).getMessage();++it;const int ch=m.getChannel();
                if(m.isAllNotesOff()||m.isAllSoundOff()){if(playingChannel==ch)release(pos);clear(ch);scratch.addEvent(m,pos);}
                else if(m.isController()&&m.getControllerNumber()==64)
                {const bool down=m.getControllerValue()>=64;sustain[ch-1]=down;if(!down)prunePedal(ch);}
                else if(m.isController()&&m.getControllerNumber()==121)
                {sustain[ch-1]=false;prunePedal(ch);scratch.addEvent(m,pos);}
                else if(m.isNoteOn())
                {
                    const int id=(ch-1)*128+m.getNoteNumber();auto& k=held[id];addKey(id);k.count=std::min(65535,k.count+1);k.order=++order;root=m.getNoteNumber();rootChannel=ch;
                }
                else if(m.isNoteOff())
                {
                    const int id=(ch-1)*128+m.getNoteNumber();auto& k=held[id];if(k.count>0&&--k.count==0&&!sustain[ch-1]){const bool wasRoot=root==m.getNoteNumber()&&rootChannel==ch;removeKey(id);if(wasRoot)findRoot();}
                }
                else scratch.addEvent(m,pos);
            }
            if(!keys){release(pos);repeatsLeft=0;playedStep.store(-1);}
            if(repeatsLeft&&(root!=repeatRoot||rootChannel!=repeatChannel))repeatsLeft=0;
            if(pos<next&&repeatsLeft&&pos>=positionFor(repeatQ))
            {
                release(pos);playingNote=repeatNote;playingChannel=repeatChannel;scratch.addEvent(juce::MidiMessage::noteOn(playingChannel,playingNote,(juce::uint8)repeatVelocity),pos);
                offAt=time+std::max<std::int64_t>(1,(std::int64_t)std::llround(repeatInterval/perSample*repeatGate/100.0));--repeatsLeft;repeatQ+=repeatInterval;
            }
            if(pos>=next)
            {
                repeatsLeft=0;
                if(keys&&root>=0)
                {
                    release(pos);const int len=a.length;int index=(int)((grid%len+len)%len);
                    if(a.direction==1)index=len-1-index;
                    else if(a.direction==2){const int cycle=2*len-2,phase=(int)((grid%cycle+cycle)%cycle);index=phase<len?phase:cycle-phase;}
                    else if(a.direction==3){random^=random<<13;random^=random>>17;random^=random<<5;index=(int)(random%(unsigned)len);}
                    playedStep.store(index,std::memory_order_relaxed);const auto st=a.steps[index];visualSteps[index].store(1u<<29,std::memory_order_release);
                    probRandom^=probRandom<<13;probRandom^=probRandom>>17;probRandom^=probRandom<<5;
                    if(st.on&&st.probability>0&&(st.probability==100||probRandom%100u<(unsigned)st.probability))
                    {
                        repeatRoot=root;repeatNote=playingNote=std::clamp(root+st.pitch+a.transpose,0,127);repeatChannel=playingChannel=rootChannel;
                        repeatVelocity=std::clamp((st.velocity*a.velocityScale+50)/100,1,127);repeatGate=std::clamp((st.gate*a.gateScale+50)/100,1,100);
                        visualSteps[index].store((1u<<29)|(1u<<30)|(unsigned)repeatNote|((unsigned)repeatVelocity<<7)|((unsigned)repeatGate<<14)|((unsigned)st.ratchet<<21),std::memory_order_release);
                        repeatInterval=(gridQ(grid+1)-gridQ(grid))/st.ratchet;repeatQ=gridQ(grid)+repeatInterval;repeatsLeft=st.ratchet-1;
                        scratch.addEvent(juce::MidiMessage::noteOn(playingChannel,playingNote,(juce::uint8)repeatVelocity),pos);
                        offAt=time+std::max<std::int64_t>(1,(std::int64_t)std::llround(repeatInterval/perSample*repeatGate/100.0));
                    }
                }
                ++grid;next=nextPosition();
            }
            int upcoming=std::min(samples,switchAt);if(it!=end)upcoming=std::min(upcoming,(*it).samplePosition);upcoming=std::min(upcoming,next);
            if(repeatsLeft)upcoming=std::min(upcoming,positionFor(repeatQ));
            if(playingNote>=0)upcoming=std::min(upcoming,(int)std::clamp<std::int64_t>(offAt-cursor,0,samples));
            pos=std::max(pos+1,upcoming);
        }
        finishBlock();
        heldRoot.store(root,std::memory_order_relaxed);retainedKeys.store(keys,std::memory_order_relaxed);midi.swapWith(scratch);cursor+=samples;
    }
};
