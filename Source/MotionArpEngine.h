#pragma once
#include "MotionArpSettings.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>

// Bounded event-driven arpeggiator. One output per step except chord mode.
class MotionArpEngine
{
    struct Key{int count=0,velocity=1;bool selected=false;std::uint64_t order=0;};
    struct Candidate{int note=0,ch=1,velocity=1,oct=0;std::uint64_t order=0;};
    std::array<Key,2048> held{};
    std::array<Candidate,16384> choices{};
    std::array<Candidate,512> sounding{},repeated{};
    int repeatCount=0,repeatGate=100;std::int64_t repeatGrid=std::numeric_limits<std::int64_t>::min();
    std::array<bool,16> sustain{};
    std::uint64_t order=0,index=0;
    std::uint32_t random=0x5c82a491u,probRandom=0x76a43c91u;
    int soundingCount=0,heldCount=0,physicalCount=0,choiceCount=0;
    std::int64_t cursor=0,offAt=0;
    bool wasEnabled=false,prepared=false,resetPending=false,dirty=true,previousHold=false,previousLatch=false;
    int previousMode=-1,previousOctaves=0,previousPattern=-1;
    MotionArpPattern previousPatternData;
    double lastBar=std::numeric_limits<double>::quiet_NaN();
    double previousBpm=0;
    double previousEndQ=std::numeric_limits<double>::quiet_NaN(),previousLastQ=0;
    int previousRate=-1,previousSwing=-1,previousRepeat=-1;
    juce::MidiBuffer scratch,singleEvent;
    bool useFastAppend=true;
    int appendLast=std::numeric_limits<int>::min();
    void append(const juce::MidiMessage& msg,int pos)
    {
#if JUCE_MAJOR_VERSION == 8 && JUCE_MINOR_VERSION == 0 && JUCE_BUILDNUMBER == 6
        if(useFastAppend&&pos>=appendLast&&msg.getRawDataSize()<=3)
        {
            // JUCE serializes the complete record in a one-event buffer. The pinned
            // implementation stores a contiguous concatenation of such records.
            // No hard-coded header layout; equivalence is verified by A/B qualification.
            singleEvent.clear();singleEvent.addEvent(msg,pos);
            scratch.data.addArray(singleEvent.data.begin(),singleEvent.data.size());
        }
        else
#endif
            scratch.addEvent(msg,pos);
        appendLast=std::max(appendLast,pos);
    }
    void select(Key& k,bool value)
    {if(k.selected!=value){heldCount+=value?1:-1;k.selected=value;dirty=true;}}
    void release(int pos,int channel=0)
    {
        int keep=0;
        for(int i=0;i<soundingCount;++i)
        {
            const auto c=sounding[i];
            if(channel==0||c.ch==channel)append(juce::MidiMessage::noteOff(c.ch,c.note),pos);
            else sounding[keep++]=c;
        }
        soundingCount=keep;
    }
    void clear(int channel=0)
    {
        for(int ch=1;ch<=16;++ch)if(channel==0||ch==channel)
        {
            sustain[ch-1]=false;
            for(int n=0;n<128;++n){auto& k=held[(ch-1)*128+n];if(k.count>0)--physicalCount;select(k,false);k=Key{};}
        }
        int keep=0;for(int i=0;i<repeatCount;++i)if(channel!=0&&repeated[i].ch!=channel)repeated[keep++]=repeated[i];repeatCount=keep;
        if(!heldCount)index=0;
    }
    void prune(const MotionArpSettings& a,bool replaceLatch=false)
    {
        for(int ch=1;ch<=16;++ch)for(int n=0;n<128;++n)
        {
            auto& k=held[(ch-1)*128+n];
            if(k.count==0&&(replaceLatch||(!a.hold&&!a.latch&&!sustain[ch-1])))select(k,false);
        }
    }
    void rebuild(const MotionArpSettings& a)
    {
        if(!dirty)return;choiceCount=0;
        for(int pitch=0;pitch<128;++pitch)for(int oct=0;oct<a.octaves&&oct*12<=pitch;++oct)for(int ch=1;ch<=16;++ch)
        {
            const auto& k=held[(ch-1)*128+pitch-oct*12];
            if(k.selected)choices[choiceCount++]={pitch,ch,k.velocity,oct,k.order};
        }
        if(a.mode==5)std::sort(choices.begin(),choices.begin()+choiceCount,[](const Candidate& x,const Candidate& y){return x.oct!=y.oct?x.oct<y.oct:x.order!=y.order?x.order<y.order:x.ch<y.ch;});
        dirty=false;
    }
    void clearVisual()noexcept{for(auto& cell:visualSteps)cell.store(0,std::memory_order_relaxed);}
    void emit(const Candidate& c,int pos)
    {
        if(soundingCount>=512)return;
        append(juce::MidiMessage::noteOn(c.ch,c.note,(juce::uint8)c.velocity),pos);
        sounding[soundingCount++]=c;
    }
    void step(int pos,std::int64_t t,double stepSamples,const MotionArpSettings& a,std::int64_t grid,int pulse,const MotionArpPattern& pattern)
    {
        release(pos);
        if(!heldCount){repeatCount=0;return;}
        if(pulse>0)
        {
            if(repeatGrid!=grid)return;
            // A ratchet must never retrigger a source key released since the main pulse.
            // Retain pedal/hold/latch-selected keys, including octave-transposed candidates.
            int keep=0;
            for(int i=0;i<repeatCount;++i)
            {
                const auto c=repeated[i];
                const int source=c.note-c.oct*12;
                if(source>=0&&source<128&&held[(c.ch-1)*128+source].selected)
                {repeated[keep++]=c;emit(c,pos);}
            }
            repeatCount=keep;
            offAt=t+std::max<std::int64_t>(1,(std::int64_t)std::llround(stepSamples*a.gate*repeatGate/10000.0));
            return;
        }
        repeatCount=0;repeatGrid=grid;
        visualLength.store(pattern.length,std::memory_order_relaxed);
        const int patternStep=(int)((grid%pattern.length+pattern.length)%pattern.length);
        playedStep.store(patternStep);
        repeatGate=pattern.gate(patternStep);
        const int chance=(a.probability*pattern.probability(patternStep)+50)/100;
        const unsigned visualBase=(1u<<29)|((unsigned)chance<<14)|((unsigned)((a.gate*repeatGate+50)/100)<<21)|(pattern.accent(patternStep)?1u<<28:0u);
        visualSteps[patternStep].store(visualBase,std::memory_order_release);
        probRandom^=probRandom<<13;probRandom^=probRandom>>17;probRandom^=probRandom<<5;
        if(chance==0||(chance<100&&probRandom%100u>=(unsigned)chance))
        {++index;playedNote.store(-1);return;}
        const int emphasis=pattern.accent(patternStep)?100+a.accent:100;
        const int velocityScale=a.velocity*emphasis*pattern.velocity(patternStep);
        auto generate=[&](Candidate c)
        {
            c.velocity=std::clamp((c.velocity*velocityScale+500000)/1000000,1,127);
            if(repeatCount<512){repeated[repeatCount++]=c;emit(c,pos);}
        };
        if(a.mode==6)
        {
            const int oct=(int)(index%(unsigned)a.octaves);
            for(int pitch=0;pitch+oct*12<128;++pitch)for(int ch=1;ch<=16;++ch)
            {
                const auto& k=held[(ch-1)*128+pitch];
                if(k.selected)generate({pitch+oct*12,ch,k.velocity,oct,k.order});
            }
        }
        else
        {
            rebuild(a);const int n=choiceCount;if(!n)return;
            int which=0;
            if(a.mode==4){random^=random<<13;random^=random>>17;random^=random<<5;which=(int)(random%(unsigned)n);}
            else if(a.mode==2||a.mode==3||a.mode==7||a.mode==8)
            {
                // Exclusive: endpoints once. Inclusive: endpoints repeated.
                const bool inclusive=a.mode==8;
                const int cycle=inclusive?2*n:std::max(1,n*2-2),phase=(int)(index%(unsigned)cycle);
                which=phase<n?phase:(inclusive?cycle-1-phase:cycle-phase);
                if(a.mode==3)which=n-1-which;
            }
            else {which=(int)(index%(unsigned)n);if(a.mode==1)which=n-1-which;}
            generate(choices[which]);
        }
        if(repeatCount>0){const auto& representative=repeated[repeatCount-1];playedNote.store(representative.note,std::memory_order_relaxed);visualSteps[patternStep].store(visualBase|(1u<<30)|(unsigned)representative.note|((unsigned)representative.velocity<<7),std::memory_order_release);}
        else playedNote.store(-1,std::memory_order_relaxed);
        ++index;offAt=t+std::max<std::int64_t>(1,(std::int64_t)std::llround(stepSamples*a.gate*repeatGate/10000.0));

    }
public:
    std::atomic<int> playedNote{-1},playedStep{-1},heldKeys{0},playingPattern{-1};
    std::array<std::atomic<unsigned>,32> visualSteps{};
    std::atomic<int> visualLength{16};
    explicit MotionArpEngine(bool fast=true)noexcept:useFastAppend(fast){clearVisual();}
    static constexpr bool fastAppendAvailable()noexcept
    {
#if JUCE_MAJOR_VERSION == 8 && JUCE_MINOR_VERSION == 0 && JUCE_BUILDNUMBER == 6
        return true;
#else
        return false;
#endif
    }
    void prepare(){scratch.ensureSize(65536);singleEvent.ensureSize(256);resetPending=prepared&&wasEnabled;prepared=true;previousBpm=0;previousEndQ=std::numeric_limits<double>::quiet_NaN();}
    void process(juce::MidiBuffer& midi,int samples,double sampleRate,double bpm,double quarter,MotionArpSettings a,bool bypass,bool discontinuity,MotionArpPattern pattern={},double barQuarter=0,double barOrigin=0,unsigned inputPedalMask=0)
    {
        if(samples<=0)return;
        a.sanitize();pattern.sanitize();const bool enabled=a.enabled&&!bypass,transition=enabled!=wasEnabled;
        if(!enabled&&!wasEnabled&&!resetPending){cursor+=samples;return;}
        scratch.clear();appendLast=std::numeric_limits<int>::min();
        if(transition||discontinuity||resetPending)
        {
            release(0);clear();clearVisual();playedNote.store(-1);playedStep.store(-1);previousPattern=-1;lastBar=std::numeric_limits<double>::quiet_NaN();previousEndQ=std::numeric_limits<double>::quiet_NaN();playingPattern.store(-1);
            if(enabled)for(int ch=1;ch<=16;++ch)sustain[ch-1]=(inputPedalMask&(1u<<(ch-1)))!=0;
            for(int ch=1;ch<=16;++ch){append(juce::MidiMessage::allNotesOff(ch),0);append(juce::MidiMessage::allSoundOff(ch),0);}
        }
        resetPending=false;wasEnabled=enabled;
        if(!enabled){for(auto e:midi)append(e.getMessage(),e.samplePosition);midi.swapWith(scratch);heldKeys.store(0);cursor+=samples;return;}
        if(previousPattern<0||barQuarter<=0||a.pattern==previousPattern){if(a.pattern!=previousPattern||pattern!=previousPatternData){repeatCount=0;if(previousPattern!=a.pattern)clearVisual();previousPattern=a.pattern;previousPatternData=pattern;}playingPattern.store(previousPattern);}
        if(a.mode!=previousMode||a.octaves!=previousOctaves){index=0;repeatCount=0;previousMode=a.mode;previousOctaves=a.octaves;dirty=true;}
        if(a.hold!=previousHold||a.latch!=previousLatch){prune(a);previousHold=a.hold;previousLatch=a.latch;}
        if(!heldCount){release(0);repeatCount=0;index=0;playedNote.store(-1);playedStep.store(-1);}
        bpm=std::clamp(bpm,20.0,400.0);sampleRate=std::max(1.0,sampleRate);
        if(soundingCount&&previousBpm>0&&offAt>cursor&&!discontinuity&&bpm!=previousBpm)
            offAt=cursor+std::max<std::int64_t>(1,(std::int64_t)std::llround((offAt-cursor)*previousBpm/bpm));
        previousBpm=bpm;
        const double qStep=MotionArpSettings::quarters[(size_t)a.rate];
        const double perSample=bpm/(60.0*sampleRate),stepSamples=qStep/perSample;
        if(!std::isfinite(quarter))quarter=cursor*perSample;
        auto barStart=[&](double q){return barOrigin+std::floor((q-barOrigin)/barQuarter+1e-9)*barQuarter;};
        if(barQuarter>0&&!std::isfinite(lastBar))lastBar=barStart(quarter);
        // Preserve the clock bookkeeping while avoiding scheduler work when idle.
        if(!heldCount&&!soundingCount&&!repeatCount&&midi.isEmpty()&&scratch.isEmpty())
        {
            previousEndQ=quarter+samples*perSample;previousLastQ=quarter+(samples-1)*perSample;
            previousRate=a.rate;previousSwing=a.swing;previousRepeat=a.repeat;
            heldKeys.store(0,std::memory_order_relaxed);cursor+=samples;return;
        }
        // Grid positions are recomputed from musical phase, including odd-step swing.
        auto gridQ=[&](std::int64_t g){return (g+(g%2!=0?a.swing/100.0:0.0))*qStep;};
        auto intervalQ=[&](std::int64_t g){return (gridQ(g+1)-gridQ(g))/a.repeat;};
        constexpr double epsilon=1e-9;
        const bool continuous=std::isfinite(previousEndQ)&&std::abs(quarter-previousEndQ)<=4*epsilon;
        const bool sameGrid=previousRate==a.rate&&previousSwing==a.swing&&previousRepeat==a.repeat;
        if(continuous&&!sameGrid)repeatCount=0;
        const double firstQ=continuous&&heldCount&&sameGrid?previousLastQ+2*epsilon:quarter;
        auto grid=(std::int64_t)std::floor(firstQ/qStep)-1;int pulse=0;
        auto eventQ=[&](){return gridQ(grid)+pulse*intervalQ(grid);};
        auto advance=[&](){if(++pulse>=a.repeat){pulse=0;++grid;}};
        while(eventQ()<firstQ-epsilon)advance();
        auto nextPosition=[&](){return (int)std::clamp(std::ceil((eventQ()-quarter-epsilon)/perSample),0.0,(double)std::numeric_limits<int>::max());};
        int next=nextPosition();
        auto it=midi.begin(),end=midi.end();
        int pos=0;
        while(pos<samples)
        {
            const auto t=cursor+pos;
            if(soundingCount&&offAt<=t)release(pos);
            while(it!=end&&(*it).samplePosition<=pos)
            {
                const auto m=(*it).getMessage();++it;
                const int ch=m.getChannel();
                if(m.isAllNotesOff()||m.isAllSoundOff()){release(pos,ch);clear(ch);append(m,pos);}
                else if(m.isNoteOn())
                {
                    if(!physicalCount){if(a.latch)prune(a,true);if(a.retrigger||!heldCount)index=0;}
                    auto& k=held[(ch-1)*128+m.getNoteNumber()];
                    if(k.count==0){++physicalCount;k.order=++order;}k.count=std::min(k.count+1,65535);k.velocity=m.getVelocity();select(k,true);dirty=true;
                }
                else if(m.isNoteOff())
                {
                    auto& k=held[(ch-1)*128+m.getNoteNumber()];
                    if(k.count>0&&--k.count==0){--physicalCount;if(!a.hold&&!a.latch&&!sustain[ch-1])select(k,false);}
                }
                else if(m.isController()&&m.getControllerNumber()==64&&ch>=1&&ch<=16)
                {
                    // In active ARP, CC64 sustains the input chord, not generated gate tails.
                    sustain[ch-1]=m.getControllerValue()>=64;if(!sustain[ch-1])prune(a);
                }
                else
                {
                    if(m.isController()&&m.getControllerNumber()==121&&ch>=1&&ch<=16){sustain[ch-1]=false;prune(a);}
                    append(m,pos);
                }
            }
            if(!heldCount){release(pos);repeatCount=0;index=0;playedNote.store(-1);playedStep.store(-1);}
            if(pos>=next)
            {
                if(pulse==0&&barQuarter>0)
                {
                    const auto bar=barStart(gridQ(grid));
                    if(std::abs(bar-lastBar)>1e-7){lastBar=bar;if(previousPattern!=a.pattern){repeatCount=0;clearVisual();previousPattern=a.pattern;previousPatternData=pattern;playingPattern.store(previousPattern);}}
                }
                if(heldCount)step(pos,t,intervalQ(grid)/perSample,a,grid,pulse,previousPatternData);
                advance();next=nextPosition();
            }
            int upcoming=samples;
            if(it!=end)upcoming=std::min(upcoming,(*it).samplePosition);
            upcoming=std::min(upcoming,next);
            if(soundingCount)upcoming=std::min(upcoming,(int)std::clamp<std::int64_t>(offAt-cursor,0,samples));
            pos=std::max(pos+1,upcoming);
        }
        previousEndQ=quarter+samples*perSample;previousLastQ=quarter+(samples-1)*perSample;previousRate=a.rate;previousSwing=a.swing;previousRepeat=a.repeat;
        heldKeys.store(heldCount);midi.swapWith(scratch);cursor+=samples;
    }
};
