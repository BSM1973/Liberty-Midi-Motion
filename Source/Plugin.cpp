#include <juce_audio_utils/juce_audio_utils.h>
#include "MidiFoundation.h"
#include "PerformanceState.h"
#include "MotionPresetBrowser.h"
#include "MotionLiveMonitor.h"
#include "MotionGlobalEngine.h"
#include "MotionOutputFeel.h"
#include "MotionArpEngine.h"
#include "MotionSeqEngine.h"
#include "MotionChordMidi.h"
#include "MotionChordLearn.h"
#include "MotionStrumNativeAdapter.h"
#include "MotionStrumGate.h"
#include "MotionCaptureNativeAdapter.h"
#include "MotionChordPresets.h"
#include "MotionProgressionPlayer.h"
#include <vector>
#include <array>
#include <atomic>
#include <mutex>
class MotionProcessor final : public juce::AudioProcessor
{
public:
    MotionProcessor() : AudioProcessor(motionBuses()) {setArpBank(motionDefaultArpBank());setSeq({});}
    static BusesProperties motionBuses()
    {
#if defined(MOTION_VST3_INSTRUMENT)
        return BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true);
#else
        return BusesProperties();
#endif
    }
    MidiFoundation monitor;
    MotionNoteTrace inputTrace,outputTrace;
    MotionTransport transport;
    double traceSampleRate=44100.0,traceMs=0.0;
    int lastTraceSample=-1;unsigned lastTraceTick=0;
    PerformanceState performance;
    MotionGlobalEngine globalEngine;
    MotionOutputFeel outputFeel;std::atomic<int> outputFeelWord{0};
    MotionArpEngine arpEngine;
    MotionSeqEngine seqEngine;
    MotionChordMidi chordEngine;MotionStrumNativeAdapter strumEngine;juce::MidiBuffer strumCleanup;int lastChordRoute=0;bool strumWasActive=false;
    MotionProgressionPlayer progressionPlayer;
    MotionCaptureNativeAdapter<16384> chordCapture;
    // 0 idle, 1 start requested, 2 recording, 3 stop requested, 4 ready, 5 exporting, 6 invalid.
    std::atomic<int> captureState{0};
    void toggleCapture() noexcept {int expected=captureState.load();if(expected==0||expected==4||expected==6)captureState.compare_exchange_strong(expected,1);else if(expected==2)captureState.compare_exchange_strong(expected,3);}
    bool exportCapturedMidi(std::vector<std::uint8_t>& out){int expected=4;if(!captureState.compare_exchange_strong(expected,5))return false;try{bool ok=chordCapture.exportMidi(out);captureState.store(ok?4:6);return ok;}catch(...){captureState.store(6);return false;}}
    void recordCapture(const juce::MidiBuffer& data,int samples,double tempo) noexcept {int state=captureState.load();if(state==1){chordCapture.start();captureState.store(2);state=2;}if(state==3){chordCapture.stop();captureState.store(4);return;}if(state==2&&!chordCapture.record(data,samples,traceSampleRate,tempo))captureState.store(6);}
    std::atomic<unsigned> chordWord{0};std::atomic<int> chordHumanizeAmount{8},strumGateChoice{1};
    MotionChordLearn chordLearn;
    void armMacroLearn(int parameter) noexcept {chordLearn.cancel();performance.learnTarget.store(parameter>=0&&parameter<8?parameter:-1);}
    void armChordLearn(int parameter) noexcept {performance.learnTarget.store(-1);chordLearn.arm(parameter>=1&&parameter<=6?parameter:-1);}
    MotionChordSettings chordSettings()const noexcept{auto s=MotionChordSettings::decode(chordWord.load());s.humanizeAmount=chordHumanizeAmount.load();s.strumGateChoice=strumGateChoice.load();return s;}
    void setChord(MotionChordSettings v)noexcept{v.sanitize();chordHumanizeAmount.store(v.humanizeAmount);strumGateChoice.store(v.strumGateChoice);chordWord.store(v.pack());}
    unsigned inputPedalMask=0;juce::MidiBuffer engineCleanup;
    mutable std::mutex seqWriter;
    MotionSeqBank seqBankData=motionDefaultSeqBank();
    std::atomic<unsigned> seqHead{0},seqFeel{0};std::atomic<std::uint64_t> seqEpoch{0};std::array<std::atomic<unsigned>,16> seqSteps{};
    MotionSeqSettings audioSeq;std::uint64_t audioSeqEpoch=~std::uint64_t(0);
    MotionSeqSettings readSeqFields()const noexcept{MotionSeqSettings v;v.read(seqHead.load());v.readFeel(seqFeel.load());for(int i=0;i<16;++i)v.steps[i]=MotionSeqStep::decode(seqSteps[i].load());return v;}
    MotionSeqSettings seqSettings()const{std::lock_guard<std::mutex> lock(seqWriter);auto v=readSeqFields();v.name=seqBankData[v.slot].name;return v;}
    // Control-side bank is protected by seqWriter; only selected immutable snapshot is published to audio.
    void publishSeq(MotionSeqSettings v)noexcept
    {v.sanitize();seqBankData[v.slot]=motionSeqStored(v,v.slot);seqEpoch.fetch_add(1);seqHead.store(v.pack());seqFeel.store(v.feelPack());for(int i=0;i<16;++i)seqSteps[i].store(v.steps[i].pack());seqEpoch.fetch_add(1);}
    void setSeq(MotionSeqSettings v){std::lock_guard<std::mutex> lock(seqWriter);publishSeq(v);}
    void selectSeqSlot(int slot){std::lock_guard<std::mutex> lock(seqWriter);auto v=seqBankData[std::clamp(slot,0,15)];v.enabled=readSeqFields().enabled;publishSeq(v);}
    void readSeqConfiguration(MotionSeqSettings& v,MotionSeqBank& bank)const{std::lock_guard<std::mutex> lock(seqWriter);v=readSeqFields();v.name=seqBankData[v.slot].name;bank=seqBankData;}
    void setSeqConfiguration(MotionSeqSettings v,MotionSeqBank bank){std::lock_guard<std::mutex> lock(seqWriter);for(int i=0;i<16;++i)seqBankData[i]=motionSeqStored(bank[i],i);publishSeq(v);}
    void updateAudioSeq()noexcept{const auto first=seqEpoch.load();if((first&1u)||first==audioSeqEpoch)return;const auto v=readSeqFields();if(seqEpoch.load()==first){audioSeq=v;audioSeqEpoch=first;}}
    static std::uint64_t packArp(MotionArpSettings a)noexcept
    {a.sanitize();return (std::uint64_t)(unsigned)a.pack()|((std::uint64_t)(unsigned)a.dynamicsPack()<<32);}
    static MotionArpSettings unpackArp(std::uint64_t v)noexcept
    {return MotionArpSettings::decode((int)(v&0xffffffffu),(int)(v>>32));}
    std::atomic<std::uint64_t> arpState{packArp({})},arpEpoch{0};
    mutable std::mutex arpWriter;
    struct ArpPatternSlot
    {
        std::array<std::atomic<std::uint32_t>,4> words{};
        std::atomic<int> length{16};
        std::array<std::atomic<std::uint32_t>,32> details{};
        std::array<std::atomic<char>,64> name{};
    };
    std::array<ArpPatternSlot,16> arpPatterns{};
    MotionArpSettings audioArp;
    MotionArpPattern audioPattern=MotionArpPattern::factory(0);
    std::uint64_t audioEpoch=~std::uint64_t(0);
    MotionArpSettings arpSettings()const noexcept{return unpackArp(arpState.load());}
    MotionArpPattern readPatternFields(int i,bool includeName)const noexcept
    {
        MotionArpPattern v;i=std::clamp(i,0,15);
        for(int j=0;j<4;++j)v.words[j]=arpPatterns[i].words[j].load();
        v.length=arpPatterns[i].length.load();
        for(int j=0;j<32;++j)v.details[j]=arpPatterns[i].details[j].load();
        if(includeName)for(int j=0;j<64;++j)v.name[j]=arpPatterns[i].name[j].load();
        return v;
    }
    void writePatternFields(int i,MotionArpPattern v)noexcept
    {
        v.sanitize();for(int j=0;j<4;++j)arpPatterns[i].words[j].store(v.words[j]);
        for(int j=0;j<32;++j)arpPatterns[i].details[j].store(v.details[j]);
        for(int j=0;j<64;++j)arpPatterns[i].name[j].store(v.name[j]);arpPatterns[i].length.store(v.length);
    }
    void setArp(MotionArpSettings a)
    {std::lock_guard<std::mutex> lock(arpWriter);arpEpoch.fetch_add(1);arpState.store(packArp(a));arpEpoch.fetch_add(1);}
    MotionArpPattern arpPattern(int i,bool includeName=true)const
    {std::lock_guard<std::mutex> lock(arpWriter);return readPatternFields(i,includeName);}
    void setArpPattern(int i,MotionArpPattern v)
    {if(i<0||i>=16)return;std::lock_guard<std::mutex> lock(arpWriter);arpEpoch.fetch_add(1);writePatternFields(i,v);arpEpoch.fetch_add(1);}
    void readArpConfiguration(MotionArpSettings& a,MotionArpBank& v)const
    {std::lock_guard<std::mutex> lock(arpWriter);a=arpSettings();for(int i=0;i<16;++i)v[i]=readPatternFields(i,true);}
    MotionArpBank arpBank()const {MotionArpSettings a;MotionArpBank v;readArpConfiguration(a,v);return v;}
    void setArpBank(const MotionArpBank& v)
    {std::lock_guard<std::mutex> lock(arpWriter);arpEpoch.fetch_add(1);for(int i=0;i<16;++i)writePatternFields(i,v[i]);arpEpoch.fetch_add(1);}
    void setArpConfiguration(MotionArpSettings a,const MotionArpBank& v)
    {std::lock_guard<std::mutex> lock(arpWriter);arpEpoch.fetch_add(1);for(int i=0;i<16;++i)writePatternFields(i,v[i]);arpState.store(packArp(a));arpEpoch.fetch_add(1);}
    // Audio thread only: one bounded snapshot attempt; never waits for a writer.
    bool updateAudioArp()noexcept
    {
        const auto first=arpEpoch.load();
        if(first&1u)return false;if(first==audioEpoch)return true;
        const auto a=arpSettings();const auto pattern=readPatternFields(a.pattern,false);
        if(arpEpoch.load()!=first)return false;
        audioArp=a;audioPattern=pattern;audioEpoch=first;return true;
    }
    MotionClock clock;
    std::atomic<bool> internalSync{false},effectiveInternal{true};
    std::atomic<int> internalBpm{12000},internalSignature{44},syncDivision{16};
    bool syncReset=false;
    MotionSyncSettings syncSettings() const {return {internalSync.load(),internalBpm.load(),internalSignature.load(),syncDivision.load()};}
    void setSync(MotionSyncSettings settings){settings.sanitize();internalBpm.store(settings.bpm100);internalSignature.store(settings.signature);syncDivision.store(settings.division);internalSync.store(settings.internal);}
    double blockQuarter=std::numeric_limits<double>::quiet_NaN(),blockBarOrigin=0.0;
    std::atomic<int> uiScale{100};
    std::atomic<bool> french{true};
    juce::MidiKeyboardState keys;
    std::atomic<int> channel{1}, pitch{8192}, modulation{0};
    std::atomic<bool> panicRequested{false}, pitchDirty{false}, modDirty{false};
    const juce::String getName() const override { return "Liberty MIDI Motion"; }
    void prepareToPlay(double rate, int block) override {traceSampleRate=rate>0?rate:44100.0;globalEngine.prepare(block);outputFeel.prepare();arpEngine.prepare();seqEngine.prepare();chordEngine.prepare();strumEngine.prepare();strumCleanup.ensureSize(65536);lastChordRoute=0;progressionPlayer.prepare();clock=MotionClock{};inputPedalMask=0;engineCleanup.ensureSize(65536);}
    void releaseResources() override {}
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override
    {
#if defined(MOTION_VST3_INSTRUMENT)
        return false;
#else
        return true;
#endif
    }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override
    {
#if defined(MOTION_VST3_INSTRUMENT)
        return l.getMainInputChannelSet().isDisabled() && l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();
#else
        return l.getMainInputChannelSet().isDisabled() && l.getMainOutputChannelSet().isDisabled();
#endif
    }
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
#if defined(MOTION_VST3_INSTRUMENT)
        // The compatibility audio output never synthesizes or forwards audio.
        for(int ch=0;ch<audio.getNumChannels();++ch)
            juce::FloatVectorOperations::clear(audio.getWritePointer(ch),audio.getNumSamples());
#endif
        lastTraceSample=-1;updateTransport(audio.getNumSamples());
        for (const auto metadata : midi)
        {
            auto msg = metadata.getMessage();
            recordNote(inputTrace,msg,metadata.samplePosition);
            if(msg.isController()){
                const int ch=msg.getChannel(),cc=msg.getControllerNumber(),v=msg.getControllerValue();
                const bool macroLearning=performance.learnTarget.load()>=0;
                performance.observe(ch,cc,v,channel.load());
                bool macroMapped=false;const int key=MotionChordLearn::key(ch,cc);
                if(key>=0)for(int i=0;i<8;++i)macroMapped|=performance.routeFor(i).load()==key;
                if(!macroLearning&&!macroMapped&&!performance.bypass.load())chordLearn.observe(ch,cc,v,chordWord);
            }
            monitor.observe(msg.isNoteOn() ? msg.getNoteNumber() : -1,
                            msg.isNoteOn() ? msg.getVelocity() : 0);
        }
        const int samples = audio.getNumSamples();
        if (samples > 0)
        {
            keys.processNextMidiBuffer(midi, 0, samples, true);
            const auto ch = channel.load();
            const auto changed = performance.takeDirty();
            for(int i=0;i<4;++i) if(changed & (1u<<i))
                midi.addEvent(juce::MidiMessage::controllerEvent(ch,PerformanceState::outputCC[i],performance.values[i].load()),0);
            if (pitchDirty.exchange(false))
                midi.addEvent(juce::MidiMessage::pitchWheel(ch, pitch.load()), 0);
            if (modDirty.exchange(false))
                midi.addEvent(juce::MidiMessage::controllerEvent(ch, 1, modulation.load()), 0);
            if (panicRequested.exchange(false))
            {
                for (int c = 1; c <= 16; ++c)
                {
                    midi.addEvent(juce::MidiMessage::allNotesOff(c), samples - 1);
                    midi.addEvent(juce::MidiMessage::allSoundOff(c), samples - 1);
                }
            }
        }
        const int bpm=transport.bpm100.load();
        updateAudioArp();updateAudioSeq();
        const int numerator=transport.numerator.load(),denominator=transport.denominator.load();
        const double barQ=4.0*(numerator>0&&numerator<=64?numerator:4)/(denominator>0&&denominator<=64?denominator:4);
        // Keep physical pedal state independently of the engines' generated cleanup.
        // On transition, seed the incoming engine with the state at block entry, not future events.
        const unsigned pedalsAtStart=inputPedalMask;
        for(auto event:midi)
        {
            const auto m=event.getMessage();const int ch=m.getChannel();
            if(ch<1||ch>16)continue;
            const unsigned bit=1u<<(ch-1);
            if(m.isController()&&m.getControllerNumber()==64)
            {if(m.getControllerValue()>=64)inputPedalMask|=bit;else inputPedalMask&=~bit;}
            else if(m.isAllNotesOff()||m.isAllSoundOff()||(m.isController()&&m.getControllerNumber()==121))inputPedalMask&=~bit;
        }
        const bool bypass=performance.bypass.load(),seqActive=audioSeq.enabled&&!bypass,arpActive=audioArp.enabled&&!bypass&&!seqActive;
        const double tempo=bpm>0?bpm/100.0:120.0;
        const auto chord=chordSettings();
        const bool linkedArp=chord.enabled&&!bypass&&chord.route==1&&arpActive;
        const bool linkedSeq=chord.enabled&&!bypass&&chord.route==2&&seqActive;
        const bool chordActive=chord.enabled&&!bypass&&!seqActive&&!arpActive;
        const bool playerActive=chordActive&&chord.autoPlay&&chord.progression>0;
        const bool strumActive=chordActive&&!playerActive&&chord.route==0&&chord.strum;
        const int routing=linkedArp?2:linkedSeq?3:playerActive?4:strumActive?5:chordActive?1:0;
        const bool routeChanged=routing!=lastChordRoute;
        const bool arpReset=routeChanged&&(linkedArp||lastChordRoute==2);
        const bool seqReset=routeChanged&&(linkedSeq||lastChordRoute==3);
        lastChordRoute=routing;
        auto processArp=[&](juce::MidiBuffer& data,bool disabled){arpEngine.process(data,samples,traceSampleRate,tempo,blockQuarter,audioArp,disabled,syncReset||arpReset,audioPattern,barQ,blockBarOrigin,linkedArp?0u:pedalsAtStart);};
        auto processSeq=[&](juce::MidiBuffer& data,bool disabled){seqEngine.process(data,samples,traceSampleRate,tempo,blockQuarter,audioSeq,disabled,syncReset||seqReset,barQ,blockBarOrigin,pedalsAtStart);};
        auto processChord=[&](juce::MidiBuffer& data,bool disabled){chordEngine.process(data,samples,chord,disabled,syncReset||routeChanged,linkedSeq?0u:pedalsAtStart);};
        auto processPlayer=[&](juce::MidiBuffer& data,bool enabled){progressionPlayer.process(data,samples,blockQuarter,tempo/(60.0*traceSampleRate),chord,channel.load(),enabled,transport.playing.load()!=0,syncReset);};
        engineCleanup.clear();
        if(!playerActive)processPlayer(engineCleanup,false);
        if(!strumActive&&strumWasActive&&samples>0){strumCleanup.clear();strumEngine.process(strumCleanup,samples,chord,0,1,false,true);engineCleanup.addEvents(strumCleanup,0,samples,0);}
        if(samples>0)strumWasActive=strumActive;
        if(seqActive){processArp(engineCleanup,true);if(linkedSeq){processSeq(midi,false);processChord(midi,false);}else{processChord(engineCleanup,true);processSeq(midi,false);}}
        else if(arpActive){processSeq(engineCleanup,true);if(linkedArp){processChord(midi,false);processArp(midi,false);}else{processChord(engineCleanup,true);processArp(midi,false);}}
        else if(chordActive){processArp(engineCleanup,true);processSeq(engineCleanup,true);if(playerActive){processChord(engineCleanup,true);processPlayer(midi,true);}else if(strumActive){processChord(engineCleanup,true);strumEngine.process(midi,samples,chord,std::max(1,int(traceSampleRate*motionStrumSpacingMs(chord)/1000.0)),motionStrumGateSamples(chord.strumGateChoice,traceSampleRate),chord.strumDown,syncReset||routeChanged);}else processChord(midi,false);}
        else{processArp(midi,true);processSeq(midi,true);processChord(midi,true);}
        if(!engineCleanup.isEmpty())
        {engineCleanup.addEvents(midi,0,samples,0);midi.swapWith(engineCleanup);}
        globalEngine.process(midi,samples,traceSampleRate,bpm>0?bpm/100.0:120.0,blockQuarter,performance.effectiveGlobals(),performance.bypass.load(),syncDivision.load(),syncReset);
        outputFeel.process(midi,outputFeelWord.load(),performance.bypass.load());
        recordCapture(midi,samples,tempo);
        for (const auto metadata : midi)
        {
            recordNote(outputTrace,metadata.getMessage(),metadata.samplePosition);
            monitor.forwarded();
        }
        traceMs+=1000.0*audio.getNumSamples()/traceSampleRate;
        transport.elapsedMs.store((unsigned)std::fmod(traceMs,4294967296.0),std::memory_order_relaxed);
    }
    void recordNote(MotionNoteTrace& trace,const juce::MidiMessage& msg,int sample) noexcept
    {
        if(!msg.isNoteOnOrOff()&&!msg.isAllNotesOff()&&!msg.isAllSoundOff())return;
        if(sample!=lastTraceSample){lastTraceSample=sample;lastTraceTick=(unsigned)std::fmod(traceMs+1000.0*juce::jmax(0,sample)/traceSampleRate,4294967296.0);}
        const auto time=lastTraceTick;
        if(msg.isNoteOnOrOff())
            trace.push(time,msg.getNoteNumber(),msg.getVelocity(),msg.getChannel(),msg.isNoteOn());
        else if(msg.isAllNotesOff()||msg.isAllSoundOff())
            trace.push(time,0,0,msg.getChannel(),false,true);
    }
    void updateTransport(int samples)
    {
        blockQuarter=std::numeric_limits<double>::quiet_NaN();blockBarOrigin=0.0;
        transport.available.store(false);transport.bpm100.store(0);transport.numerator.store(0);transport.denominator.store(0);
        transport.playing.store(0);transport.bar.store(-1);transport.beat.store(-1);transport.tick.store(-1);transport.barPhaseMs.store(-1);
        if(auto* ph=getPlayHead())if(auto pos=ph->getPosition())
        {
            transport.available.store(true);transport.playing.store(pos->getIsPlaying()?1:0);
            if(pos->getIsPlaying())if(auto q=pos->getPpqPosition())if(std::isfinite(*q)&&std::abs(*q)<1e9)blockQuarter=*q;
            if(auto bpm=pos->getBpm())if(std::isfinite(*bpm)&&*bpm>=20&&*bpm<=400)transport.bpm100.store((int)std::round(*bpm*100));
            if(auto sig=pos->getTimeSignature())
            {
                transport.numerator.store(sig->numerator);transport.denominator.store(sig->denominator);
                if(auto ppq=pos->getPpqPosition())if(auto start=pos->getPpqPositionOfLastBarStart())
                {
                    if(std::isfinite(*ppq)&&std::isfinite(*start)&&sig->denominator>0)
                    {
                        if(pos->getIsPlaying()&&std::abs(*start)<1e9)blockBarOrigin=*start;
                        const double beats=(*ppq-*start)*sig->denominator/4.0;
                        if(beats>=0&&beats<10000)
                        {
                            transport.beat.store((int)beats+1);transport.tick.store((int)((beats-std::floor(beats))*960));
                            const auto bpm=transport.bpm100.load();
                            if(bpm>0&&sig->numerator>0&&sig->numerator<=64&&sig->denominator<=64)
                            {
                                const double barMs=6000000.0/bpm*4*sig->numerator/sig->denominator;
                                const double phase=(*ppq-*start)*6000000.0/bpm+(pos->getIsPlaying()?1000.0*samples/traceSampleRate:0.0);
                                if(phase>=0&&phase<1e10&&barMs>0)transport.barPhaseMs.store((int)std::fmod(phase,barMs));
                            }
                        }
                    }
                }
            }
            if(auto bars=pos->getBarCount())if(*bars>=0&&*bars<100000000)transport.bar.store((int)*bars+1);
        }
        const auto settings=syncSettings();
        const bool hostTempo=transport.bpm100.load()>0,hostPlaying=transport.playing.load()!=0;
        const bool useInternal=settings.internal||!hostTempo;
        effectiveInternal.store(useInternal);
        const double bpm=useInternal?settings.bpm100/100.0:transport.bpm100.load()/100.0;
        syncReset=clock.update(settings.internal,hostTempo,hostPlaying,blockQuarter,bpm,traceSampleRate,samples,blockQuarter);
        if(useInternal)
        {
            blockBarOrigin=0.0;
            const int n=settings.numerator(),d=settings.denominator();
            transport.bpm100.store(settings.bpm100);transport.numerator.store(n);transport.denominator.store(d);
            transport.playing.store(samples>0?1:0);
            const double barQ=4.0*n/d;
            const double q=blockQuarter+samples*bpm/(60.0*traceSampleRate);
            const double phase=std::fmod(std::fmod(q,barQ)+barQ,barQ);
            const double beats=phase*d/4.0;
            transport.bar.store(q>=0&&q/barQ<100000000?(int)(q/barQ)+1:-1);
            transport.beat.store((int)beats+1);transport.tick.store((int)((beats-std::floor(beats))*960));
            transport.barPhaseMs.store((int)(phase*60000.0/bpm));
        }
    }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock& b) override
    {
        juce::XmlElement state("MidiMotionState");
        state.setAttribute("language", french.load() ? "fr" : "en");
        state.setAttribute("channel", channel.load());
        state.setAttribute("scale",uiScale.load());state.setAttribute("outputFeel",outputFeelWord.load());
        const auto learnRoutes=chordLearn.snapshot();for(int i=1;i<7;++i)state.setAttribute("chordLearn"+juce::String(i),learnRoutes[i]);state.setAttribute("strumGateChoice",strumGateChoice.load());state.setAttribute("chordHumanizeAmount",chordHumanizeAmount.load());state.setAttribute("chord",(int)chordSettings().pack());state.setAttribute("bypass",performance.bypass.load());MotionArpSettings arp;MotionArpBank bank;readArpConfiguration(arp,bank);state.setAttribute("arp",arp.pack());state.setAttribute("arpDynamics",arp.dynamicsPack());motionWriteArpBank(state,bank);MotionSeqSettings seq;MotionSeqBank seqBank;readSeqConfiguration(seq,seqBank);motionWriteSeq(state,seq);motionWriteSeqBank(state,seqBank);
        const auto sync=syncSettings();state.setAttribute("internal",sync.internal);state.setAttribute("bpm100",sync.bpm100);state.setAttribute("signature",sync.signature);state.setAttribute("division",sync.division);
        for(int i=0;i<4;++i)
        {
            state.setAttribute("macro"+juce::String(i),performance.values[i].load());
            state.setAttribute("route"+juce::String(i),performance.routes[i].load());
            state.setAttribute("global"+juce::String(i),performance.globalValues[i].load());
            state.setAttribute("globalRoute"+juce::String(i),performance.globalRoutes[i].load());
            state.setAttribute("macroMap"+juce::String(i),performance.maps[i].load());
            state.setAttribute("matrix"+juce::String(i),performance.matrix[i].load());
        }
        copyXmlToBinary(state, b);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto state = getXmlFromBinary(data, size))
            if (state->hasTagName("MidiMotionState"))
            {
                french.store(state->getStringAttribute("language", "fr") != "en");
                channel.store(juce::jlimit(1, 16, state->getIntAttribute("channel", 1)));
                outputFeelWord.store(MotionOutputFeel::sanitize(state->getIntAttribute("outputFeel",0)));
                const int scale=state->getIntAttribute("scale",100);
                uiScale.store(scale==75||scale==125||scale==150?scale:100);
                auto restoredChord=MotionChordSettings::decode((unsigned)state->getIntAttribute("chord",0));restoredChord.humanizeAmount=state->getIntAttribute("chordHumanizeAmount",8);restoredChord.strumGateChoice=state->getIntAttribute("strumGateChoice",1);setChord(restoredChord);performance.setBypass(state->getBoolAttribute("bypass",false));setArpConfiguration(MotionArpSettings::decode(state->getIntAttribute("arp",MotionArpSettings{}.pack()),state->getIntAttribute("arpDynamics",MotionArpSettings{}.dynamicsPack())),motionReadArpBank(*state));const auto seq=motionReadSeq(*state);setSeqConfiguration(seq,motionReadSeqBank(*state,seq));
                setSync({state->getBoolAttribute("internal",false),state->getIntAttribute("bpm100",12000),state->getIntAttribute("signature",44),state->getIntAttribute("division",16)});
                performance.learnTarget.store(-1);std::array<int,7> learnRoutes{};learnRoutes.fill(-1);for(int i=1;i<7;++i)learnRoutes[i]=state->getIntAttribute("chordLearn"+juce::String(i),-1);chordLearn.restore(learnRoutes);
                for(int i=0;i<4;++i)
                {
                    performance.set(i,state->getIntAttribute("macro"+juce::String(i),PerformanceState::defaults[i]));
                    const int r=state->getIntAttribute("route"+juce::String(i),-1);
                    performance.routes[i].store(r>=0&&r<2048&&r%128<=119?r:-1);
                    performance.setGlobal(i,state->getIntAttribute("global"+juce::String(i),PerformanceState::globalDefaults[i]));
                    const auto gr=state->getIntAttribute("globalRoute"+juce::String(i),-1);performance.globalRoutes[i].store(gr>=0&&gr<2048&&gr%128<=119?gr:-1);
                }
                for(int i=0;i<4;++i){auto r=performance.globalRoutes[i].load();if(r>=0){for(int j=0;j<4;++j)if(performance.routes[j].load()==r)performance.globalRoutes[i].store(-1);for(int j=0;j<i;++j)if(performance.globalRoutes[j].load()==r)performance.globalRoutes[i].store(-1);}}
                PerformanceState::Values mapping{};for(int i=0;i<4;++i)mapping[i]=state->getIntAttribute("macroMap"+juce::String(i),PerformanceState::defaultMap);performance.applyMaps(mapping);PerformanceState::Matrix matrix{};for(int i=0;i<4;++i)matrix[i]=state->getIntAttribute("matrix"+juce::String(i),0);performance.applyMatrix(matrix);
                panicRequested.store(true);
            }
    }
};
class MotionLook final : public juce::LookAndFeel_V4
{
public:
    MotionLook()
    {
        setColour(juce::PopupMenu::backgroundColourId,juce::Colour(0xff101821));
        setColour(juce::PopupMenu::textColourId,juce::Colour(0xffeffcfd));
        setColour(juce::PopupMenu::highlightedBackgroundColourId,juce::Colour(0xff14545e));
        setColour(juce::PopupMenu::highlightedTextColourId,juce::Colour(0xffeffcfd));
        setColour(juce::TooltipWindow::backgroundColourId,juce::Colour(0xff101821));
        setColour(juce::TooltipWindow::textColourId,juce::Colour(0xffeffcfd));
        setColour(juce::TooltipWindow::outlineColourId,juce::Colour(0xff34414d));
        setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff080e14));
        setColour(juce::TextEditor::outlineColourId,juce::Colour(0xff34414d));
        setColour(juce::TextEditor::focusedOutlineColourId,juce::Colour(0xff32c5d5));
        setColour(juce::TextEditor::textColourId,juce::Colour(0xffeffcfd));
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& button,const juce::Colour& colour,bool hover,bool down) override
    {
        const auto r=button.getLocalBounds().toFloat().reduced(.6f);
        const bool active=button.getToggleState();
        auto top=colour.interpolatedWith(juce::Colour(0xff34414d),.22f);
        auto bottom=colour.darker(.48f);
        if(hover)top=top.brighter(.12f);
        if(down)top=bottom;
        if(!button.isEnabled()){top=top.darker(.35f);bottom=bottom.darker(.25f);}
        g.setGradientFill(juce::ColourGradient(top,0,r.getY(),bottom,0,r.getBottom(),false));
        g.fillRoundedRectangle(r,4);
        g.setColour(juce::Colour(active?0xff32c5d5:0xff34414d));
        g.drawRoundedRectangle(r,4,1);
        if(active){g.setColour(juce::Colour(0xff32c5d5).withAlpha(.65f));g.fillRoundedRectangle(r.getX()+r.getWidth()*.18f,r.getBottom()-3,r.getWidth()*.64f,2,1);}
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& button,bool,bool) override
    {
        auto font=motionButtonFont(button);
        auto r=button.getLocalBounds().reduced(3,2);
        while(font.getHeight()>10.0f&&font.getStringWidthFloat(button.getButtonText())>r.getWidth())font.setHeight(font.getHeight()-.5f);
        g.setFont(font);
        g.setColour(juce::Colour(button.getToggleState()?0xffeffcfd:0xffaebdc9).withMultipliedAlpha(button.isEnabled()?1.0f:.45f));
        g.drawFittedText(button.getButtonText(),r,juce::Justification::centred,1,1.0f);
    }
    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        auto font=motionComboFont(box);
        while(font.getHeight()>10.0f&&font.getStringWidthFloat(box.getText())>box.getWidth()-22)font.setHeight(font.getHeight()-.5f);
        return font;
    }
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label) override
    {
        label.setBounds(4,1,juce::jmax(1,box.getWidth()-22),juce::jmax(1,box.getHeight()-2));
        label.setFont(getComboBoxFont(box));
        label.setColour(juce::Label::textColourId,juce::Colour(0xffeffcfd));
    }
    void drawComboBox(juce::Graphics& g,int width,int height,bool,int,int,int,int,juce::ComboBox& box) override
    {
        const auto r=juce::Rectangle<float>(0,0,(float)width,(float)height).reduced(.6f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff111a23),0,0,juce::Colour(0xff080e14),0,(float)height,false));
        g.fillRoundedRectangle(r,4);
        g.setColour(juce::Colour(box.hasKeyboardFocus(true)?0xff32c5d5:0xff34414d));g.drawRoundedRectangle(r,4,1);
        juce::Path arrow;arrow.startNewSubPath(width-13.0f,height*.45f);arrow.lineTo(width-9.0f,height*.57f);arrow.lineTo(width-5.0f,height*.45f);
        g.setColour(juce::Colour(0xffb7a16e));g.strokePath(arrow,juce::PathStrokeType(1.3f));
    }
    void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider& slider) override
    {
        const bool arpDial=slider.getName().startsWith("ARP-DYNAMICS-");
        const float r=juce::jmax(2.0f,(float)juce::jmin(w,h)*(arpDial?.45f:.43f));
        const float cx=x+w*.5f,cy=y+h*.5f;
        juce::Rectangle<float> face(cx-r,cy-r,2*r,2*r);
        g.setColour(juce::Colour(0xff080e14));g.fillEllipse(face.expanded(2));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff65717b),cx,cy-r,juce::Colour(0xff17212b),cx,cy+r,false));
        g.fillEllipse(face.reduced(4));
        for(int i=0;i<36;++i){const float a=juce::MathConstants<float>::twoPi*i/36.0f;g.setColour(juce::Colour(0xff080e14).withAlpha(.7f));g.drawLine(cx+std::sin(a)*(r-3),cy-std::cos(a)*(r-3),cx+std::sin(a)*(r-6),cy-std::cos(a)*(r-6),1);}
        const auto inner=face.reduced(r*.28f);
        juce::ColourGradient metal(juce::Colour(0xff9aa6b0),cx-r*.4f,cy-r*.4f,juce::Colour(0xff15202b),cx+r*.55f,cy+r*.55f,false);
        metal.addColour(.30,juce::Colour(0xff586775));metal.addColour(.55,juce::Colour(0xff283642));metal.addColour(.73,juce::Colour(0xff65727c));
        g.setGradientFill(metal);g.fillEllipse(inner);
        g.setColour(juce::Colour(0xff080e14));g.drawEllipse(inner,1.1f);
        g.setColour(juce::Colour(0xff34414d));g.drawEllipse(face.reduced(4),1);
        const auto accent=slider.findColour(juce::Slider::rotarySliderFillColourId);
        if(arpDial){juce::Path track;track.addCentredArc(cx,cy,r,r,0,start,end,true);g.setColour(juce::Colour(0xff34414d));g.strokePath(track,juce::PathStrokeType(1.5f));g.setColour(juce::Colour(0xffaebdc9).withAlpha(.25f));g.drawEllipse(inner.reduced(1),.6f);}
        juce::Path arc;arc.addCentredArc(cx,cy,r,r,0,start,start+(end-start)*pos,true);
        g.setColour(accent);g.setColour(accent.withAlpha(.18f));g.strokePath(arc,juce::PathStrokeType(5));g.setColour(accent);g.strokePath(arc,juce::PathStrokeType(2));
        const float angle=start+(end-start)*pos;
        g.drawLine(cx+std::sin(angle)*r*.35f,cy-std::cos(angle)*r*.35f,cx+std::sin(angle)*r*.72f,cy-std::cos(angle)*r*.72f,2);
    }
    void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float min,float max,juce::Slider::SliderStyle style,juce::Slider& slider) override
    {
        if(style!=juce::Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,min,max,style,slider);return;}
        juce::Rectangle<float> r((float)x,(float)y,(float)w,(float)h);
        g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(r,4);
        auto roller=r.reduced(2,3);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff121a22),roller.getX(),0,juce::Colour(0xff42515f),roller.getCentreX(),0,false));
        g.fillRoundedRectangle(roller,3);
        for(int yy=y+4;yy<y+h-2;yy+=5)
        {
            g.setColour(juce::Colour(0xff65717e).withAlpha(.5f));g.drawHorizontalLine(yy,x+3.0f,x+w-3.0f);
            g.setColour(juce::Colour(0xff080e14));g.drawHorizontalLine(yy+1,x+3.0f,x+w-3.0f);
        }
        g.setColour(slider.findColour(juce::Slider::trackColourId));g.fillRoundedRectangle((float)x+2,juce::jlimit((float)y,(float)(y+h-3),pos-1.5f),(float)juce::jmax(1,w-4),3,1);
    }
};
class MotionKeyboard final : public juce::MidiKeyboardComponent
{
public:
    using MidiKeyboardComponent::MidiKeyboardComponent;
    void drawWhiteNote(int note,juce::Graphics& g,juce::Rectangle<float> r,bool down,bool over,juce::Colour line,juce::Colour text) override
    {
        const auto top=juce::Colour(down?0xff32c5d5:over?0xffd0f0f3:0xfff5f7f8);
        const auto bottom=juce::Colour(down?0xff167986:0xffaeb9c4);
        g.setGradientFill(juce::ColourGradient(top,r.getX(),r.getY(),bottom,r.getX(),r.getBottom(),false));
        g.fillRect(r);
        g.setColour(line);g.drawRect(r,0.65f);
        g.setColour(juce::Colours::white.withAlpha(.28f));g.drawLine(r.getX()+1,r.getY()+2,r.getX()+1,r.getBottom()-2,1);
        g.setColour(juce::Colour(0xff6d7780));g.drawLine(r.getX()+1,r.getBottom()-2,r.getRight()-1,r.getBottom()-2,1);
        const auto label=getWhiteNoteText(note);
        if(label.isNotEmpty())
        {
            g.setColour(text);g.setFont(juce::jlimit(9.0f,13.0f,r.getWidth()*.7f));
            g.drawFittedText(label,r.toNearestInt().reduced(1).removeFromBottom(15),juce::Justification::centred,1);
        }
    }
    void drawBlackNote(int,juce::Graphics& g,juce::Rectangle<float> r,bool down,bool over,juce::Colour) override
    {
        g.setColour(juce::Colours::black.withAlpha(.7f));g.fillRoundedRectangle(r,1.8f);
        auto face=r.reduced(.8f,1.0f).withTrimmedBottom(3);
        g.setGradientFill(juce::ColourGradient(juce::Colour(down?0xff32c5d5:over?0xff526575:0xff3c4855),face.getX(),face.getY(),juce::Colour(down?0xff0f5a67:0xff080c11),face.getRight(),face.getBottom(),false));
        g.fillRoundedRectangle(face,1.5f);
        g.setColour(juce::Colour(0xff7c8994).withAlpha(.35f));g.drawLine(face.getX()+1,face.getY()+1,face.getX()+1,face.getBottom()-2,1);
    }
};
class MotionArpModeButton final : public juce::TextButton
{
public:
    int mode=0;
    void paintButton(juce::Graphics& g,bool over,bool down) override
    {
        if(getHeight()<22){juce::TextButton::paintButton(g,over,down);return;}
        auto area=getLocalBounds().reduced(1);
        auto colour=juce::Colour(getToggleState()?0xff153c46:0xff202c38);
        if(over||down)colour=colour.brighter(down?.12f:.06f);
        g.setColour(colour);g.fillRoundedRectangle(area.toFloat(),4);
        g.setColour(juce::Colour(getToggleState()?0xff32c5d5:0xff34414d));g.drawRoundedRectangle(area.toFloat(),4,1);
        if(getHeight()>=44){g.setColour(juce::Colour(0xff81919f));g.setFont(9);g.drawFittedText(juce::String(mode+1).paddedLeft('0',2),area.getX()+3,area.getY()+2,17,10,juce::Justification::centredLeft,1);g.setColour(juce::Colour(getToggleState()?0xff69e4e8:0xff34414d));g.fillEllipse((float)area.getRight()-9,(float)area.getY()+4,5,5);area.removeFromTop(8);}
        auto label=area.removeFromBottom(getHeight()>=44?15:12).reduced(1,0);g.setColour(juce::Colour(0xffeffcfd));g.setFont(10);
        g.drawFittedText(getButtonText(),label,juce::Justification::centred,1);
        area=area.reduced(8,2);if(area.isEmpty())return;
        const int shape[9][8]={{0,1,2,3,4,5,6,7},{7,6,5,4,3,2,1,0},{0,2,4,6,7,5,3,1},{7,5,3,1,0,2,4,6},{1,6,3,7,2,5,0,4},{2,0,4,1,3,7,5,6},{0,3,6,0,3,6,0,3},{0,2,4,6,4,2,0,2},{0,2,4,6,6,4,2,0}};
        g.setColour(juce::Colour(getToggleState()?0xff32c5d5:0xff81919f));
        const float radius=getHeight()>=44?1.8f:1.1f;
        if(mode==6)
        {
            for(int col=0;col<3;++col)for(int row=0;row<3;++row){const float x=area.getX()+area.getWidth()*(col+1)/4.0f,y=area.getY()+area.getHeight()*(row+1)/4.0f;g.fillEllipse(x-radius,y-radius,radius*2,radius*2);}
        }
        else
        {
            juce::Path line;
            for(int n=0;n<8;++n){float x=area.getX()+area.getWidth()*n/7.0f,y=area.getBottom()-area.getHeight()*shape[mode][n]/7.0f;if(n==0)line.startNewSubPath(x,y);else line.lineTo(x,y);g.fillEllipse(x-radius,y-radius,radius*2,radius*2);}
            g.strokePath(line,juce::PathStrokeType(.8f));
        }
    }
};
class MotionArpStepButton final:public juce::TextButton
{
public:
    int probability=100;bool accented=false,playing=false;
    void paintButton(juce::Graphics& g,bool over,bool down)override
    {
        juce::TextButton::paintButton(g,over,down);
        if(getHeight()<14||getWidth()<12)return;
        auto strip=getLocalBounds().reduced(3,0).removeFromBottom(2);
        g.setColour(juce::Colour(accented?0xffd5b571:0xff32c5d5));
        g.fillRect(strip.withWidth(strip.getWidth()*probability/100));
        if(playing){g.setColour(juce::Colour(0xff69e4e8));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.6f),3,1.2f);}
    }
};
class MotionSeqCell final:public juce::TextButton
{
public:
    int lane=0,value=0,low=0,high=100;bool stepEnabled=true,live=false;unsigned actual=0;
    std::function<void(int,bool)> adjust;
    std::function<void()> menu;
    int valueAt(int y)const noexcept
    {const int h=std::max(1,getHeight()-12);return std::clamp(low+juce::roundToInt((1.0f-juce::jlimit(0.0f,1.0f,y/(float)h))*(high-low)),low,high);}
    void mouseDown(const juce::MouseEvent& event)override
    {
        if(lane==0){juce::TextButton::mouseDown(event);return;}
        if(event.mods.isPopupMenu()){if(menu)menu();return;}
        if(adjust)adjust(valueAt(event.y),true);
    }
    void mouseDrag(const juce::MouseEvent& event)override
    {if(lane==0){juce::TextButton::mouseDrag(event);return;}if(!event.mods.isPopupMenu()&&adjust)adjust(valueAt(event.y),false);}
    void mouseUp(const juce::MouseEvent& event)override
    {if(lane==0)juce::TextButton::mouseUp(event);}
    void paintButton(juce::Graphics& g,bool over,bool down)override
    {
        if(lane==0||getHeight()<19){juce::TextButton::paintButton(g,over,down);return;}
        auto r=getLocalBounds().reduced(1);g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(r.toFloat(),3);
        if(live){g.setColour(juce::Colour(0xff153c46));g.fillRoundedRectangle(r.toFloat(),3);}
        auto label=r.removeFromBottom(11);auto graph=r.reduced(2,1);if(graph.isEmpty())return;
        const unsigned colors[]={0xff32c5d5,0xff48d2a4,0xff32c5d5,0xffd5b571,0xffad86e5,0xffef945f};
        auto c=juce::Colour(colors[lane]).withAlpha(stepEnabled?1.0f:.34f);
        const float fraction=juce::jlimit(0.0f,1.0f,(value-low)/(float)std::max(1,high-low));
        g.setColour(c);
        if(lane==1){g.setColour(juce::Colour(0xff34414d));g.drawHorizontalLine(graph.getCentreY(),(float)graph.getX(),(float)graph.getRight());const float y=graph.getBottom()-2-(graph.getHeight()-4)*fraction;g.setColour(c);g.fillRoundedRectangle((float)graph.getX(),y-1.5f,(float)graph.getWidth(),3,1);if(live&&(actual&(1u<<30))){g.setColour(juce::Colour(0xffeffcfd));g.fillEllipse((float)graph.getRight()-4,y-2,4,4);}}
        else if(lane==5){for(int n=0;n<4;++n){auto bar=graph.removeFromBottom(std::max(1,graph.getHeight()/(4-n))).reduced(1,0);g.setColour(n<value?c:juce::Colour(0xff202c38));g.fillRoundedRectangle(bar.toFloat().reduced(0,.5f),1);}}
        else{auto bar=graph.toFloat();const float h=std::max(1.0f,bar.getHeight()*fraction);bar=bar.removeFromBottom(h);g.setGradientFill(juce::ColourGradient(c,bar.getX(),bar.getY(),c.darker(.8f),bar.getX(),bar.getBottom(),false));g.fillRoundedRectangle(bar,2);}
        g.setColour(c);g.setFont(9.5f);g.drawFittedText(getButtonText(),label,juce::Justification::centred,1);
        if(live){g.setColour(juce::Colour(0xff69e4e8));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.6f),3,1);}
    }
};
class MotionEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MotionEditor(MotionProcessor& processor,juce::File testDirectory=juce::File()) : AudioProcessorEditor(processor), p(processor), keyboard(processor.keys, juce::MidiKeyboardComponent::horizontalKeyboard), browser(std::move(testDirectory))
    {
        setLookAndFeel(&motionLook);
        for (int i=0;i<7;++i)
        {
            auto& b = tabs[(size_t)i];
            b.setButtonText(tabName(i)); b.setClickingTogglesState(true);
            b.setRadioGroupId(100); b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff202c38));
            b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff14545e));
            b.onClick = [this,i]{ active=i;matrixOpen=false; resized();refreshAux();if(active==6)refreshMatrix(); repaint(); }; addAndMakeVisible(b);
        }
        language.addItem(juce::String::fromUTF8(u8"Fran\u00e7ais"), 1);
        language.addItem("English", 2);
        language.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff202c38));
        language.setColour(juce::ComboBox::textColourId, juce::Colour(0xffeffcfd));
        language.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff14545e));
        language.onChange = [this] { p.french.store(language.getSelectedId() != 2); refreshLanguage(); };
        addAndMakeVisible(language);
        keyboard.setAvailableRange(36, 96);
        keyboard.setOctaveForMiddleC(4);
        keyboard.setMidiChannel(p.channel.load());
        keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour(0xff32c5d5));
        keyboard.setWantsKeyboardFocus(false);
        keyboard.setColour(juce::MidiKeyboardComponent::whiteNoteColourId,juce::Colour(0xffe6ebef));
        keyboard.setColour(juce::MidiKeyboardComponent::blackNoteColourId,juce::Colour(0xff101821));
        keyboard.setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId,juce::Colour(0xff64717d));
        addAndMakeVisible(keyboard);
        auto wheel = [this](juce::Slider& slider, double max, double initial)
        {
            slider.setSliderStyle(juce::Slider::LinearVertical);
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange(0, max, 1); slider.setValue(initial, juce::dontSendNotification);
            slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff32c5d5));
            addAndMakeVisible(slider);
        };
        wheel(pitchWheel, 16383, 8192); wheel(modWheel, 127, 0);
        pitchWheel.onValueChange = [this] { p.pitch.store((int)pitchWheel.getValue()); p.pitchDirty.store(true); };
        pitchWheel.onDragEnd = [this] { pitchWheel.setValue(8192); };
        modWheel.onValueChange = [this] { p.modulation.store((int)modWheel.getValue()); p.modDirty.store(true); };
        for (int c=1;c<=16;++c) channelBox.addItem("CH " + juce::String(c),c);
        channelBox.setSelectedId(p.channel.load(),juce::dontSendNotification);
        channelBox.onChange = [this] {
            remember();p.keys.reset(); p.panicRequested.store(true);
            p.channel.store(channelBox.getSelectedId()); keyboard.setMidiChannel(p.channel.load());p.performance.dirty.fetch_or(15u);
        };
        addAndMakeVisible(channelBox);
        panic.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff42252d));
        panic.onClick = [this] { p.keys.reset(); p.panicRequested.store(true); };
        addAndMakeVisible(panic);
        for (int i=0;i<4;++i)
        {
            auto& m=macros[(size_t)i];
            m.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            m.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            m.setRange(0,127,1);
            m.setValue(p.performance.values[i].load(),juce::dontSendNotification);
            m.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xff32c5d5));
            m.onDragStart=[this,i] {
                macroDragging=true;
                learningDrag=learn.getToggleState();
                remember();
                if(learningDrag){seenLearn=p.performance.learnSerial.load();p.armMacroLearn(i);}
            };
            m.onValueChange=[this,i] {
                if(learningDrag||learn.getToggleState())
                {
                    if(!learningDrag&&learn.getToggleState()&&p.performance.learnTarget.load()<0&&seenLearn==p.performance.learnSerial.load())
                    {remember();p.armMacroLearn(i);}
                    return;
                }
                if(!macroDragging) remember();
                p.performance.set(i,(int)macros[(size_t)i].getValue());
                preset.setSelectedId(0,juce::dontSendNotification);
            };
            m.onDragEnd=[this]{macroDragging=false;learningDrag=false;};
            addAndMakeVisible(m);
        }
        for(int i=0;i<4;++i)
        {
            auto& m=centralMacros[(size_t)i];
            m.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            m.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);m.setRange(0,127,1);
            m.setValue(p.performance.values[i].load(),juce::dontSendNotification);
            m.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xff32c5d5));
            m.setDoubleClickReturnValue(true,PerformanceState::defaults[i]);
            m.onDragStart=[this,i]{macros[(size_t)i].onDragStart();};
            m.onValueChange=[this,i]{macros[(size_t)i].setValue(centralMacros[(size_t)i].getValue(),juce::dontSendNotification);macros[(size_t)i].onValueChange();};
            m.onDragEnd=[this,i]{macros[(size_t)i].onDragEnd();};
            m.addMouseListener(this,false);addAndMakeVisible(m);
            auto& b=mapButtons[(size_t)i];
            b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202c38));
            b.onClick=[this,i]{openMatrix(i);};
            addAndMakeVisible(b);
        }
        initMatrix();refreshMaps();
        for(int i=0;i<4;++i)
        {
            auto& m=globalKnobs[(size_t)i];
            m.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            m.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            m.setRange(PerformanceState::globalMin[i],PerformanceState::globalMax[i],1);
            m.setValue(p.performance.globalValues[i].load(),juce::dontSendNotification);
            m.setDoubleClickReturnValue(true,PerformanceState::globalDefaults[i]);
            m.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(0xff32c5d5));
            m.onDragStart=[this,i]{globalDragging=true;globalLearning=learn.getToggleState();remember();if(globalLearning){seenLearn=p.performance.learnSerial.load();p.armMacroLearn(i+4);}};
            m.onValueChange=[this,i]{
                if(globalLearning||learn.getToggleState())
                {
                    if(!globalLearning&&learn.getToggleState()&&p.performance.learnTarget.load()<0&&seenLearn==p.performance.learnSerial.load()){remember();p.armMacroLearn(i+4);}
                    return;
                }
                if(!globalDragging)remember();
                p.performance.setGlobal(i,(int)globalKnobs[(size_t)i].getValue());preset.setSelectedId(0,juce::dontSendNotification);
            };
            m.onDragEnd=[this]{globalDragging=false;globalLearning=false;};
            m.addMouseListener(this,false);addAndMakeVisible(m);
        }
        auto button=[this](juce::TextButton& b) {
            b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202c38));
            b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));
            addAndMakeVisible(b);
        };
        for(auto* b:{&prev,&next,&undo,&redo,&compareA,&compareB,&bypass,&learn,&clearLearn,&headerSave,&headerFavorite}) button(*b);
        prev.onClick=[this]{selectPreset(preset.getSelectedId()<=1?browser.count():preset.getSelectedId()-1);};
        next.onClick=[this]{selectPreset(preset.getSelectedId()>=browser.count()?1:preset.getSelectedId()+1);};
        preset.setTextWhenNothingSelected("Custom");
        preset.onChange=[this]{if(preset.getSelectedId()>0) selectPreset(preset.getSelectedId());};
        addAndMakeVisible(preset);
        undo.onClick=[this]{historyStep(undoHistory,redoHistory);};
        redo.onClick=[this]{historyStep(redoHistory,undoHistory);};
        bankA=bankB=snapshot();
        compareA.onClick=[this]{switchBank(false);};
        compareB.onClick=[this]{switchBank(true);};
        compareA.setToggleState(true,juce::dontSendNotification);
        bypass.setClickingTogglesState(true);
        bypass.setToggleState(p.performance.bypass.load(),juce::dontSendNotification);
        bypass.onClick=[this]{
            remember();p.performance.setBypass(bypass.getToggleState());
            if(bypass.getToggleState()) learn.setToggleState(false,juce::dontSendNotification);
        };
        learn.setClickingTogglesState(true);
        learn.onClick=[this]{
            seenLearn=p.performance.learnSerial.load();p.performance.learnTarget.store(-1);
            if(p.performance.bypass.load()) learn.setToggleState(false,juce::dontSendNotification);
        };
        clearLearn.onClick=[this] {
            remember();p.performance.learnTarget.store(-1);
            for(auto& r:p.performance.routes) r.store(-1);
            for(auto& r:p.performance.globalRoutes)r.store(-1);
            learn.setToggleState(false,juce::dontSendNotification);
        };
        for(int n:{75,100,125,150}) scale.addItem(juce::String(n)+"%",n);
        scale.setSelectedId(p.uiScale.load(),juce::dontSendNotification);
        scale.onChange=[this] {p.uiScale.store(scale.getSelectedId()); applyScale();};
        addAndMakeVisible(scale);
        keyboard.setScrollButtonsVisible(false);
        for(int d:{4,8,16,32})rollDivision.addItem("1/"+juce::String(d),d);
        for(int b:{1,2,4,8})rollBars.addItem(juce::String(b)+" B",b);
        for(int n:{12,24,48,128})rollRange.addItem(juce::String(n)+" N",n);
        rollDivision.setSelectedId(16,juce::dontSendNotification);
        rollBars.setSelectedId(4,juce::dontSendNotification);
        rollRange.setSelectedId(24,juce::dontSendNotification);
        for(auto* c:{&rollDivision,&rollBars,&rollRange}){c->onChange=[this]{repaint();};addAndMakeVisible(*c);}
        syncSource.addItem("Host",1);syncSource.addItem("Internal",2);
        for(int sig:MotionSyncSettings::signatures)syncSignature.addItem(juce::String(sig/10)+"/"+juce::String(sig%10),sig);
        for(int d:{4,8,16,32})syncGrid.addItem("1/"+juce::String(d),d);
        for(auto* c:{&syncSource,&syncSignature,&syncGrid})addAndMakeVisible(*c);
        syncSource.onChange=[this]{remember();p.internalSync.store(syncSource.getSelectedId()==2);refreshSync();};
        syncSignature.onChange=[this]{remember();p.internalSignature.store(syncSignature.getSelectedId());};
        syncGrid.onChange=[this]{remember();p.syncDivision.store(syncGrid.getSelectedId());};
        tempo.setSliderStyle(juce::Slider::IncDecButtons);tempo.setTextBoxStyle(juce::Slider::TextBoxLeft,false,54,18);
        tempo.setRange(20,400,.01);tempo.setNumDecimalPlacesToDisplay(2);tempo.setDoubleClickReturnValue(true,120);
        tempo.onDragStart=[this]{tempoDragging=true;remember();};
        tempo.onDragEnd=[this]{tempoDragging=false;};
        tempo.onValueChange=[this]{if(!p.internalSync.load())return;if(!tempoDragging)remember();p.internalBpm.store((int)std::lround(tempo.getValue()*100));};
        addAndMakeVisible(tempo);
        tap.setButtonText("TAP");tap.onClick=[this]{if(!p.internalSync.load())return;const int bpm=tapHistory.tap(juce::Time::getMillisecondCounterHiRes());if(bpm>0){remember();p.internalBpm.store(bpm);refreshSync();}};
        addAndMakeVisible(tap);refreshSync();initArp();initSeq();initChord();initAux();
        addAndMakeVisible(browserButton);
        browserButton.onClick=[this]{matrixOpen=false;browser.open();browser.setVisible(true);updateRollVisibility();browser.toFront(false);};
        headerSave.onClick=[this]{browserButton.onClick();browser.focusSaveName();};
        headerFavorite.onClick=[this]{
            const int i=preset.getSelectedId()-1;
            if(i<0||i>=browser.count()||browser.presetState(i)!=snapshot())return;
            favoriteError=!browser.toggleFavorite(i);
            headerFavorite.setToggleState(browser.isFavorite(i),juce::dontSendNotification);
            repaint();
        };
        addChildComponent(browser);
        browser.capture=[this]{return snapshot();};
        browser.load=[this](int i){selectPreset(i+1);browser.setVisible(false);updateRollVisibility();};
        browser.catalogChanged=[this]{rebuildPresetMenu();};
        browser.saved=[this](int i){if(i>=0&&i<browser.count()&&browser.presetState(i)==snapshot()){selectedPresetId=browser.presetId(i);preset.setSelectedId(i+1,juce::dontSendNotification);favoriteError=false;}};
        browser.open();
        browser.close=[this]{browser.setVisible(false);updateRollVisibility();};
        for(auto& m:macros) m.addMouseListener(this,false);
        modWheel.setColour(juce::Slider::trackColourId,juce::Colour(0xffb7a16e));
        refreshLanguage();
        tabs[0].setToggleState(true, juce::dontSendNotification);
        setResizable(true,true); setResizeLimits(850,530,1800,1125);
        applyScale(); startTimerHz(20);
    }
    ~MotionEditor() override {stopTimer();for(auto& m:macros)m.removeMouseListener(this);for(auto& m:globalKnobs)m.removeMouseListener(this);for(auto& m:centralMacros)m.removeMouseListener(this);setLookAndFeel(nullptr);}
    bool qualifyMacroRouting(juce::String& report)
    {
        const auto initial=snapshot();
        setMapping(0,1,0,127);centralMacros[0].setValue(127,juce::dontSendNotification);centralMacros[0].onValueChange();timerCallback();
        if(p.performance.effectiveGlobals()[0]!=24||macros[0].getValue()!=127){report+="Central macro routing";return false;}
        handleMapping(0,1002);if(p.performance.effectiveGlobals()[0]!=-24){report+="Reverse range";return false;}
        historyStep(undoHistory,redoHistory);if(p.performance.effectiveGlobals()[0]!=24){report+="Routing undo";return false;}
        historyStep(redoHistory,undoHistory);if(p.performance.effectiveGlobals()[0]!=-24){report+="Routing redo";return false;}
        handleMapping(0,1512);handleMapping(0,1512+273);
        if(p.performance.owner(0)!=0||p.performance.owner(1)!=0||p.performance.effectiveGlobals()[1]!=200){report+="Multi destination";return false;}
        handleMapping(0,1512+144+64);
        if(p.performance.effectiveGlobals()[1]!=101){report+="Precise endpoint";return false;}
        handleMapping(0,1512+1);
        if(p.performance.owner(1)!=-1||p.performance.owner(0)!=0){report+="Independent removal";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyWorkflow(juce::String& report)
    {
        auto check=[&](bool ok,const char* label){if(!ok)report+=juce::String(label)+"\n";return ok;};
        const auto initial=snapshot();
        if(!check(browser.count()>=4,"Factory catalog"))return false;
        selectPreset(2);auto a=snapshot();
        if(!check(a==browser.presetState(1),"Header load"))return false;
        historyStep(undoHistory,redoHistory);
        if(!check(snapshot()==initial,"Undo preset"))return false;
        historyStep(redoHistory,undoHistory);
        if(!check(snapshot()==a,"Redo preset"))return false;
        switchBank(true);
        if(!check(snapshot()==initial,"Initial B bank"))return false;
        selectPreset(3);const auto bb=snapshot();
        switchBank(false);
        if(!check(snapshot()==a,"Restore A bank"))return false;
        switchBank(true);
        if(!check(snapshot()==bb,"Restore B bank"))return false;
        switchBank(false);apply(initial);
        // Actual header callbacks, using the editor's isolated preset directory.
        selectPreset(2);
        const bool wasFavorite=browser.isFavorite(1);
        headerFavorite.onClick();
        if(!check(browser.isFavorite(1)!=wasFavorite&&!favoriteError,"Header favorite toggle"))return false;
        headerFavorite.onClick();
        if(!check(browser.isFavorite(1)==wasFavorite,"Header favorite restore"))return false;
        headerSave.onClick();
        if(!check(browser.isVisible(),"Header save opens library"))return false;
        if(!browser.qualifySaveAction(report))return false;
        if(!check(preset.getNumItems()==browser.count(),"Header catalog after save"))return false;
        if(!check(preset.getSelectedId()>0&&browser.presetState(preset.getSelectedId()-1)==snapshot(),"Saved preset selected in header"))return false;
        browser.close();
        // Exercise real learn callbacks and an assignment completed before the UI timer.
        apply(initial);learn.setToggleState(true,juce::dontSendNotification);learn.onClick();
        macros[0].onDragStart();
        if(!check(p.performance.learnTarget.load()==0,"Arm macro"))return false;
        p.performance.observe(3,74,95,p.channel.load());
        macros[0].onValueChange();macros[0].onDragEnd();
        timerCallback();
        if(!check(!learn.getToggleState()&&p.performance.learnTarget.load()==-1&&p.performance.routes[0].load()==330&&p.performance.values[0].load()==95,"Rapid MIDI Learn feedback"))return false;
        clearLearn.onClick();
        if(!check(p.performance.routes[0].load()==-1,"Clear learned route"))return false;
        apply(initial);
        undoHistory.clear();redoHistory.clear();
        bankA=bankB=initial;preset.setSelectedId(0,juce::dontSendNotification);
        return true;
    }
    bool qualifyMenus(const juce::File& dir,juce::String& report)
    {
        auto check=[&](bool ok,const char* msg){if(!ok)report+=juce::String(msg)+"\n";return ok;};
        auto initial=snapshot();
        const bool originalLanguage=p.french.load();
        for(bool fr:{true,false})
        {
            p.french.store(fr);refreshLanguage();apply(initial);
            p.performance.setBypass(false);p.performance.routes[0].store(-1);
            for(bool mapped:{false,true})
            {
                if(mapped)
                {
                    handleMacroMenu(0,1);
                    if(!check(p.performance.learnTarget.load()==0,"Context learn arm"))return false;
                    p.performance.observe(2,71,82,p.channel.load());timerCallback();
                    if(!check(p.performance.routes[0].load()==199&&!learn.getToggleState(),"Context learn completion"))return false;
                    handleMacroMenu(0,1);
                }
                auto menu=macroMenu(0);
                juce::PopupMenu::MenuItemIterator it(menu);
                int rows=0,width=220;
                while(it.next())
                {
                    const auto& item=it.getItem();++rows;
                    int iw=0,ih=0;motionLook.getIdealPopupMenuItemSize(item.text,false,30,iw,ih);
                    width=juce::jmax(width,iw+16);
                    if(!check(item.itemID==rows&&!item.text.isEmpty()&&!item.text.containsChar(0xfffd),"Menu labels / IDs"))return false;
                    if(!check(item.isEnabled==(rows==1||mapped),"Menu enabled state"))return false;
                }
                if(!check(rows==3,"Menu count"))return false;
                // Force software-backed raster storage; finalize the graphics context before reading.
                juce::Image image(juce::Image::ARGB,width,rows*30+8,true,juce::SoftwareImageType{});
                {
                    juce::Graphics g(image);
                    g.fillAll(motionLook.findColour(juce::PopupMenu::backgroundColourId));
                    juce::PopupMenu::MenuItemIterator render(menu);
                    int y=4;
                    while(render.next())
                    {
                        const auto& item=render.getItem();
                        motionLook.drawPopupMenuItem(g,{4,y,width-8,30},false,item.isEnabled,item.itemID==1,false,false,item.text,{},nullptr,nullptr);
                        y+=30;
                    }
                }
                if(!check(motionMenuHasText(image,rows),"Menu raster has no visible text"))return false;
                auto file=dir.getChildFile(juce::String("menu-")+(fr?"fr":"en")+(mapped?"-mapped.png":"-unmapped.png"));
                {
                    juce::FileOutputStream stream(file);juce::PNGImageFormat png;
                    if(!check(stream.openedOk()&&png.writeImageToStream(image,stream),"Menu item render PNG"))return false;
                    stream.flush();
                    if(!check(stream.getStatus().wasOk(),"Menu file flush"))return false;
                }
                const auto decoded=juce::ImageFileFormat::loadFrom(file);
                if(!check(decoded.getBounds()==image.getBounds()&&motionMenuHasText(decoded,rows),"Decoded menu PNG is blank"))return false;
                if(mapped)
                {
                    handleMacroMenu(0,3);
                    if(!check(p.performance.learnTarget.load()==-1&&!learn.getToggleState()&&p.performance.routes[0].load()==199,"Context cancel preserves assignment"))return false;
                    handleMacroMenu(0,2);
                    if(!check(p.performance.routes[0].load()==-1,"Context clear"))return false;
                }
            }
            p.performance.setBypass(true);auto disabled=macroMenu(0);
            juce::PopupMenu::MenuItemIterator it(disabled);
            if(!check(it.next()&&!it.getItem().isEnabled,"Bypass disables learn"))return false;
            handleMacroMenu(0,1);
            if(!check(p.performance.learnTarget.load()==-1,"Bypass guards learn action"))return false;
        }
        apply(initial);p.french.store(originalLanguage);refreshLanguage();
        undoHistory.clear();redoHistory.clear();
        return true;
    }
    bool qualifyMatrix(int w,int h,bool fr,juce::String& report,int scaleChoice=100)
    {
        if(!qualifyUI(w,h,fr,false,report,scaleChoice))return false;
        openMatrix(0);resized();
        if(!motionCheckChildren(*this,report)||!motionCheckButtonText(*this,report))return false;
        for(int d=0;d<4;++d)for(auto* box:{&matrixOwners[d],&matrixCurves[d]})
            if(!motionCheckComboText(*box,report)||!motionCheckComboOptions(*box,report))return false;
        return motionCheckComboText(matrixSource,report)&&motionCheckComboOptions(matrixSource,report);
    }
    bool qualifyLiveSeqPreset(juce::String& report)
    {
        const auto initial=snapshot();p.prepareToPlay(48000,256);p.setSync({true,12000,44,16});MotionSeqSettings v;v.enabled=true;v.steps[0].gate=100;p.setSeq(v);
        juce::AudioBuffer<float> audio(1,256);juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::controllerEvent(2,64,127),0);midi.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);p.processBlock(audio,midi);
        bool on=false;for(auto event:midi)on|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==60;if(!on){report+="SEQ preset onset";return false;}
        selectPreset(2);midi.clear();p.processBlock(audio,midi);
        bool off=false,reset=false;for(auto event:midi){const auto m=event.getMessage();off|=m.isNoteOff()&&m.getNoteNumber()==60;reset|=m.isAllSoundOff()&&m.getChannel()==2;if(m.isNoteOn()){report+="SEQ preset unexpected onset";return false;}}
        if(p.seqSettings().enabled||(!off&&!reset)||p.seqEngine.retainedKeys.load()!=0){report+="SEQ preset release";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyLiveArpPreset(juce::String& report)
    {
        const auto initial=snapshot();p.prepareToPlay(48000,256);p.setSync({true,12000,44,16});
        MotionArpSettings a{true,4,1,0,100};p.setArpConfiguration(a,motionDefaultArpBank());
        juce::AudioBuffer<float> audio(1,256);juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);p.processBlock(audio,midi);
        bool on=false;for(auto event:midi)on|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==60;
        if(!on){report+="ARP preset onset";return false;}
        selectPreset(2);midi.clear();p.processBlock(audio,midi);
        bool off=false,reset=false;for(auto event:midi){const auto m=event.getMessage();off|=m.isNoteOff()&&m.getNoteNumber()==60;reset|=m.isAllSoundOff()&&m.getChannel()==2;if(m.isNoteOn()){report+="ARP preset unexpected onset";return false;}}
        if(p.arpSettings().enabled||(!off&&!reset)){report+="ARP preset release";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyLivePreset(juce::String& report)
    {
        const auto initial=snapshot();
        p.prepareToPlay(48000,256);
        p.performance.setGlobal(0,12);
        juce::AudioBuffer<float> audio(1,256);juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),17);p.processBlock(audio,midi);
        bool on=false;for(auto event:midi)on|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==72;
        if(!on){report+="Live preset initial note";return false;}
        selectPreset(2);midi.clear();midi.addEvent(juce::MidiMessage::noteOff(2,60),37);p.processBlock(audio,midi);
        bool off=false,reset=false;for(auto event:midi){const auto m=event.getMessage();off|=m.isNoteOff()&&m.getNoteNumber()==72;reset|=m.isAllSoundOff()&&m.getChannel()==2;}
        if(!off&&!reset){report+="Live preset release";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyMatrixWorkflow(juce::String& report)
    {
        const auto initial=snapshot();
        openMatrix(0);matrixOwners[0].setSelectedId(2,juce::dontSendNotification);matrixOwners[0].onChange();
        matrixOwners[1].setSelectedId(2,juce::dontSendNotification);matrixOwners[1].onChange();
        matrixLow[0].setValue(17,juce::dontSendNotification);matrixLow[0].onValueChange();
        matrixHigh[0].setValue(99,juce::dontSendNotification);matrixHigh[0].onValueChange();
        matrixCurves[0].setSelectedId(3,juce::dontSendNotification);matrixCurves[0].onChange();
        if(p.performance.routeAt(0)!=PerformanceState::makeRoute(0,17,99,2)||p.performance.owner(1)!=0){report+="Matrix edit";return false;}
        historyStep(undoHistory,redoHistory);if(PerformanceState::curve(p.performance.routeAt(0))!=0){report+="Matrix undo";return false;}
        historyStep(redoHistory,undoHistory);if(PerformanceState::curve(p.performance.routeAt(0))!=2){report+="Matrix redo";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();matrixClose.onClick();timerCallback();return true;
    }
    bool qualifyArpPatternWorkflow(juce::String& report)
    {
        const auto initial=snapshot();
        arpSlots[2].onClick();arpLengths[3].onClick();applyArpStep(2,31,2);applyArpStep(2,31,5);
        auto pattern=p.arpPattern(2);
        if(p.arpSettings().pattern!=2||pattern.length!=32||pattern.probability(31)!=50||!pattern.accent(31)){report+="Pattern edit";return false;}
        historyStep(undoHistory,redoHistory);if(p.arpPattern(2).accent(31)){report+="Pattern undo";return false;}
        historyStep(redoHistory,undoHistory);if(!p.arpPattern(2).accent(31)){report+="Pattern redo";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyAdvancedPattern(juce::String& report)
    {
        const auto initial=snapshot();
        arpSlots[3].onClick();arpLengths[3].onClick();arpSteps[31].onClick();
        const int values[]={37,142,65};for(int i=0;i<3;++i){arpStepSliders[i].setValue(values[i],juce::dontSendNotification);arpStepSliders[i].onValueChange();}
        arpName.setText(juce::String::fromUTF8(u8"\u00c9lan QA"),false);commitArpName();
        const auto pattern=p.arpPattern(3);
        if(pattern.probability(31)!=37||pattern.velocity(31)!=142||pattern.gate(31)!=65||juce::String::fromUTF8(pattern.name.data())!=juce::String::fromUTF8(u8"\u00c9lan QA")){report+="Advanced step edit";return false;}
        manageArpPattern(3,104);if(p.arpPattern(4)!=pattern){report+="Duplicate pattern";return false;}
        manageArpPattern(4,1);if(p.arpPattern(4)!=MotionArpPattern::factory(4)){report+="Reset pattern";return false;}
        arpEditOpen=false;apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();updateRollVisibility();return true;
    }
    bool qualifyArpDynamics(juce::String& report)
    {
        const auto initial=snapshot();
        const int values[]={55,25,135,3,78,40};
        for(int i=0;i<6;++i){arpDynamics[i].setValue(values[i],juce::dontSendNotification);arpDynamics[i].onValueChange();}
        for(int i=0;i<6;++i)if(p.arpSettings().dynamic(i)!=values[i]){report+="ARP dynamics callback";return false;}
        historyStep(undoHistory,redoHistory);if(p.arpSettings().accent==40){report+="ARP dynamics undo";return false;}
        historyStep(redoHistory,undoHistory);if(p.arpSettings().accent!=40){report+="ARP dynamics redo";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyArpEditor(int w,int h,bool fr,juce::String& report,int scaleChoice=100){arpEditOpen=true;arpEditStep=0;return qualifyArp(w,h,fr,report,scaleChoice);}
    bool qualifySeq(int w,int h,bool fr,juce::String& report,int scaleChoice=100)
    {active=2;tabs[2].setToggleState(true,juce::dontSendNotification);return qualifyUI(w,h,fr,false,report,scaleChoice);}
    bool qualifySeqNamedWorkflow(juce::String& report)
    {
        const auto initial=snapshot();selectSeqPattern(6);seqName.setText(juce::String::fromUTF8(u8"\u00c9lan QA"),false);commitSeqName();
        if(juce::String::fromUTF8(p.seqSettings().name.data())!=juce::String::fromUTF8(u8"\u00c9lan QA")){report+="SEQ name";return false;}
        seqNext.onClick();if(p.seqSettings().slot!=7){report+="SEQ next";return false;}seqPrev.onClick();
        if(p.seqSettings().slot!=6||juce::String::fromUTF8(p.seqSettings().name.data())!=juce::String::fromUTF8(u8"\u00c9lan QA")){report+="SEQ previous";return false;}
        changeSeqValue(1,0,12);seqReset.onClick();auto expected=motionFactorySeq(6);expected.enabled=p.seqSettings().enabled;if(p.seqSettings()!=expected){report+="SEQ factory reset";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifySeqBankWorkflow(juce::String& report)
    {
        const auto initial=snapshot();seqSlots[3].onClick();auto v=p.seqSettings();
        if(v.slot!=3){report+="SEQ select slot";return false;}
        seqTools[0].onClick();seqSlots[4].onClick();seqTools[1].onClick();
        if(p.seqSettings().steps!=v.steps){report+="SEQ paste";return false;}
        seqTools[4].onClick();seqTools[5].onClick();if(p.seqSettings().steps!=v.steps){report+="SEQ shifts";return false;}
        seqTools[6].onClick();seqTools[6].onClick();seqTools[7].onClick();seqTools[7].onClick();if(p.seqSettings().steps!=v.steps){report+="SEQ reverse invert";return false;}
        seqRandomAmount.setValue(0,juce::dontSendNotification);seqRandomAmount.onValueChange();seqTools[3].onClick();if(p.seqSettings().steps!=v.steps){report+="SEQ zero random";return false;}
        seqTools[2].onClick();for(int i=0;i<v.length;++i)if(p.seqSettings().steps[i].on){report+="SEQ clear";return false;}
        historyStep(undoHistory,redoHistory);if(p.seqSettings().steps!=v.steps){report+="SEQ clear undo";return false;}
        seqSlots[3].onClick();if(p.seqSettings().steps!=v.steps){report+="SEQ bank isolation";return false;}
        for(int i=0;i<16;++i){seqCells[0][i].onClick();for(int row=1;row<6;++row)seqCells[row][i].adjust(seqCells[row][i].low+(i%(seqCells[row][i].high-seqCells[row][i].low+1)),true);}
        auto edited=p.seqSettings();for(int i=0;i<16;++i){const auto& step=edited.steps[i];if(step.on==v.steps[i].on||step.pitch!=-12+i||step.velocity!=1+i||step.gate!=5+i||step.probability!=i||step.ratchet!=1+i%4){report+="SEQ all lane edits";return false;}}
        const int feel[]={25,55,142,-7};for(int i=0;i<4;++i){seqFeelKnobs[i].setValue(feel[i],juce::dontSendNotification);seqFeelKnobs[i].onValueChange();if(p.seqSettings().feel(i)!=feel[i]){report+="SEQ feel edit";return false;}}
        apply(initial);seqClipboardValid=false;undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifySeqWorkflow(juce::String& report)
    {
        const auto initial=snapshot();seqOn.onClick();seqLengths[1].onClick();seqRates[1].onClick();seqDirections[2].onClick();
        seqCells[0][3].onClick();changeSeqValue(1,3,-7);changeSeqValue(2,3,111);changeSeqValue(3,3,35);
        const auto v=p.seqSettings();if(!v.enabled||v.length!=8||v.rate!=1||v.direction!=2||v.steps[3].on||v.steps[3].pitch!=-7||v.steps[3].velocity!=111||v.steps[3].gate!=35){report+="SEQ controls";return false;}
        historyStep(undoHistory,redoHistory);if(p.seqSettings().steps[3].gate==35){report+="SEQ undo";return false;}historyStep(redoHistory,undoHistory);if(p.seqSettings().steps[3].gate!=35){report+="SEQ redo";return false;}
        seqCells[4][3].adjust(37,true);seqCells[5][3].adjust(4,true);seqFeelKnobs[0].setValue(25,juce::dontSendNotification);seqFeelKnobs[0].onValueChange();if(p.seqSettings().steps[3].probability!=37||p.seqSettings().steps[3].ratchet!=4||p.seqSettings().swing!=25){report+="SEQ advanced controls";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyArp(int w,int h,bool fr,juce::String& report,int scaleChoice=100)
    {
        active=1;tabs[1].setToggleState(true,juce::dontSendNotification);
        return qualifyUI(w,h,fr,false,report,scaleChoice);
    }
    bool qualifyUI(int w,int h,bool fr,bool library,juce::String& report,int scaleChoice=100)
    {
        p.uiScale.store(scaleChoice);scale.setSelectedId(scaleChoice,juce::dontSendNotification);
        p.french.store(fr);refreshLanguage();setSize(w,h);
        matrixOpen=false;browser.setVisible(library);updateRollVisibility();
        if(library)browser.toFront(false);
        resized();
        if(!motionCheckChildren(*this,report)||!motionCheckButtonText(*this,report))return false;
        for(auto* box:{&language,&scale,&channelBox})if(!motionCheckComboText(*box,report)||!motionCheckComboOptions(*box,report))return false;
        if(!motionCheckComboText(preset,report)||!motionCheckComboOptions(preset,report,4))return false;
        if(library&&!browser.qualify(report))return false;
        if(!library&&active==0)for(auto* box:{&rollDivision,&rollBars,&rollRange,&syncSource,&syncSignature,&syncGrid})if(!motionCheckComboOptions(*box,report)||!motionCheckComboText(*box,report))return false;
        if(scale.getSelectedId()!=scaleChoice||language.getSelectedId()!=(fr?1:2)){report+="Selection mismatch";return false;}
        return true;
    }
    void resized() override
    {
        auto r=getLocalBounds().reduced(12);
        learn.setButtonText("MIDI LEARN");
        r.removeFromTop(headerHeight()+5);
        auto h=headerBounds().reduced(6);
        h.removeFromLeft(h.getWidth()/4);h.removeFromBottom(15);
        auto distribute=[](juce::Rectangle<int> r,auto controls,auto weights)
        {
            int total=0;for(int n:weights)total+=n;
            for(size_t i=0;i<controls.size();++i)
            {
                const int width=i+1==controls.size()?r.getWidth():r.getWidth()*weights[i]/total;
                controls[i]->setBounds(r.removeFromLeft(width).reduced(1,1));
                total-=weights[i];
            }
        };
        if(compactHeader())
        {
            auto upper=h.removeFromTop(h.getHeight()/2);
            distribute(upper,std::array<juce::Component*,8>{&prev,&preset,&next,&headerSave,&headerFavorite,&browserButton,&undo,&redo},std::array<int,8>{3,18,3,7,5,7,3,3});
            distribute(h,std::array<juce::Component*,7>{&compareA,&compareB,&bypass,&learn,&clearLearn,&language,&scale},std::array<int,7>{4,4,10,14,7,16,11});
        }
        else
        {
            h.removeFromTop(14);
            distribute(h,std::array<juce::Component*,15>{&prev,&preset,&next,&headerSave,&headerFavorite,&browserButton,&undo,&redo,&compareA,&compareB,&bypass,&learn,&clearLearn,&language,&scale},std::array<int,15>{3,18,3,7,5,7,3,3,3,3,10,13,6,12,8});
        }
        auto nav=r.removeFromTop(navHeight()); const int w=nav.getWidth()/7;
        for(auto& b:tabs) b.setBounds(nav.removeFromLeft(w).reduced(3));
        auto foot = footerBounds().reduced(9); foot.removeFromBottom(19);
        auto right = foot.removeFromRight(foot.getWidth()*15/100);
        channelBox.setBounds(right.removeFromTop(42).withTrimmedTop(15).reduced(3));
        panic.setBounds(right.reduced(3,5));
        auto macroArea = foot.removeFromRight(foot.getWidth()*23/85);
        macroArea.removeFromTop(16); macroArea.removeFromBottom(27);
        const int mw=macroArea.getWidth()/4;
        for(auto& m:macros) m.setBounds(macroArea.removeFromLeft(mw).reduced(2));
        auto wheels = foot.removeFromLeft(wheelAreaWidth()); wheels.removeFromBottom(17);
        pitchWheel.setBounds(wheels.removeFromLeft(wheels.getWidth()/2).reduced(4,1));
        modWheel.setBounds(wheels.reduced(4,1));
        auto keyArea = foot.reduced(5,2);
        keyboard.setBounds(keyArea);
        keyboard.setKeyWidth((float)keyArea.getWidth()/36.0f);
        auto body=getLocalBounds().reduced(12);body.removeFromTop(headerHeight()+navHeight()+13);body.removeFromBottom(footerHeight()+8);browser.setBounds(body);
        auto rollHeader=homeRollHeader(body);auto controls=rollHeader.removeFromRight(210);
        for(auto* box:{&rollDivision,&rollBars,&rollRange})box->setBounds(controls.removeFromLeft(70).reduced(2,1));
        auto mr=homeMacroPanel(body).reduced(5);mr.removeFromTop(19);
        for(int row=0;row<2;++row)
        {
            auto strip=mr.removeFromTop(row==0?mr.getHeight()/2:mr.getHeight());
            for(int col=0;col<2;++col)
            {
                const int i=row*2+col;auto cell=strip.removeFromLeft(col==0?strip.getWidth()/2:strip.getWidth()).reduced(1,0);
                centralMacros[(size_t)i].setBounds(cell.removeFromLeft(juce::jmin(cell.getHeight(),cell.getWidth()/3)));
                cell.removeFromTop(10);mapButtons[(size_t)i].setBounds(cell.reduced(1,0));
            }
        }
        auto gr=homeGlobalPanel(body).reduced(5);gr.removeFromTop(19);gr.removeFromBottom(24);
        for(int i=0;i<4;++i){auto cell=gr.removeFromLeft(gr.getWidth()/(4-i));globalKnobs[(size_t)i].setBounds(cell.reduced(2,0));}
        auto sr=homeTempoPanel(body).reduced(5);sr.removeFromTop(17);sr.removeFromBottom(13);
        auto top=sr.removeFromTop(sr.getHeight()/2);
        syncSource.setBounds(top.removeFromLeft(top.getWidth()*42/100).reduced(1,1));
        syncSignature.setBounds(top.removeFromLeft(top.getWidth()/2).reduced(1,1));
        syncGrid.setBounds(top.reduced(1,1));
        tap.setBounds(sr.removeFromRight(sr.getWidth()/4).reduced(1,1));
        tempo.setBounds(sr.reduced(1,1));
        layoutMatrix(body);layoutArp(body);layoutSeq(body);layoutChord(body);layoutAux(body);
        updateRollVisibility();
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff0a1017));
        auto r=getLocalBounds().reduced(12);
        auto header=r.removeFromTop(headerHeight());
        panel(g,header);
        auto top=header.reduced(6);
        auto brand=top.removeFromLeft(top.getWidth()/4).reduced(4,0);
        auto logo=brand.removeFromLeft(juce::jmin(44,brand.getWidth()/5)).reduced(2,0);
        const float side=(float)juce::jmin(logo.getWidth(),logo.getHeight())-2;
        juce::Rectangle<float> disk(logo.getCentreX()-side/2,logo.getCentreY()-side/2,side,side);
        g.setColour(juce::Colour(0xff080e14));g.fillEllipse(disk);
        g.setColour(juce::Colour(0xffb7a16e));g.drawEllipse(disk,1.3f);
        g.setColour(juce::Colour(0xff32c5d5));
        for(int i=0;i<3;++i){const float bar=side*(.18f+.13f*i);g.fillRoundedRectangle(disk.getX()+side*(.24f+i*.17f),disk.getBottom()-side*.23f-bar,side*.1f,bar,1);}
        g.drawLine(disk.getX()+side*.19f,disk.getBottom()-side*.20f,disk.getRight()-side*.16f,disk.getBottom()-side*.20f,1.2f);
        brand.removeFromLeft(3);
        g.setColour(juce::Colour(0xffb7a16e)); g.setFont(10.0f);
        g.drawFittedText("LIBERTY MUSIC SOFTWARE",brand.removeFromTop(13),juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xffeffcfd)); g.setFont(juce::jlimit(15.0f,28.0f,headerHeight()*.37f));
        auto title=brand.removeFromTop(juce::jlimit(23,32,headerHeight()/2-5));
        auto font=g.getCurrentFont();
        while(font.getHeight()>10.0f&&font.getStringWidthFloat("LIBERTY MIDI MOTION")>title.getWidth())font.setHeight(font.getHeight()-.5f);
        g.setFont(font);
        const int first=juce::roundToInt(font.getStringWidthFloat("LIBERTY "));
        g.drawText("LIBERTY",title.removeFromLeft(juce::jmin(first,title.getWidth())),juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff32c5d5));g.drawFittedText("MIDI MOTION",title,juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xffaebdc9));
        g.setFont(10.0f);
        g.drawFittedText(tr(u8"MOTEUR MIDI CR\u00c9ATIF","CREATIVE MIDI PERFORMANCE ENGINE"),brand,juce::Justification::centredLeft,1);
        auto info=top.removeFromBottom(15);
        if(!compactHeader())
        {
            auto label=[&](juce::Component& first,juce::Component& last,const juce::String& text){
                auto r=first.getBounds().getUnion(last.getBounds());
                g.setColour(juce::Colour(0xff81919f));g.setFont(10.0f);
                g.drawFittedText(text,r.withY(r.getY()-14).withHeight(12),juce::Justification::centredLeft,1);
            };
            label(prev,browserButton,tr("PRESETS","PRESETS"));
            label(undo,redo,tr("HISTORIQUE","HISTORY"));
            label(compareA,compareB,tr("COMPARER","COMPARE"));
            label(bypass,clearLearn,tr("GLOBAL","GLOBAL"));
            label(language,scale,tr("INTERFACE","INTERFACE"));
        }
        g.setFont(10.0f);
        auto lamp=[&](juce::Rectangle<int> r,int level,const juce::String& label) {
            for(int i=0;i<4;++i)
            {
                g.setColour(juce::Colour(i<level?0xff32c5d5:0xff34414d));
                auto led=juce::Rectangle<float>(r.getX()+2.0f+i*5.0f,r.getCentreY()-4.0f,3.0f,8.0f);
                g.fillRoundedRectangle(led,1);
            }
            g.setColour(juce::Colour(0xffeffcfd));
            g.drawFittedText(label,r.withTrimmedLeft(24),juce::Justification::centredLeft,1);
        };
        lamp(info.removeFromLeft(info.getWidth()/4),inputHold,tr(u8"ENTR\u00c9E MIDI","MIDI IN"));
        lamp(info.removeFromLeft(info.getWidth()/3),outputHold,tr("SORTIE MIDI","MIDI OUT"));
        const int target=p.performance.learnTarget.load();
        g.setColour(juce::Colour(0xff69e4e8));
        g.drawFittedText(favoriteError?tr("ERREUR FAVORI","FAVORITE ERROR"):learn.getToggleState()?(target>=0?tr(u8"ATTENTE CC MIDI","WAITING FOR MIDI CC"):tr("CHOISIR UNE MACRO","SELECT A MACRO")):
            (p.performance.bypass.load()?tr("MACROS BYPASS","MACROS BYPASSED"):tr("MACROS CC 20-23","MACROS CC 20-23")),info,juce::Justification::centredRight,1);
        r.removeFromTop(navHeight()+13);
        auto footer=r.removeFromBottom(footerHeight()); panel(g,footer);
        auto foot=footer.reduced(9);
        auto status=foot.removeFromBottom(19);
        g.setColour(juce::Colour(0xff69e4e8)); g.setFont(11.0f);
        g.drawFittedText("IN " + juce::String((juce::int64)p.monitor.inputEvents.load()) +
                         "   OUT " + juce::String((juce::int64)p.monitor.outputEvents.load()),
                         status.removeFromLeft(status.getWidth()/3),juce::Justification::centredLeft,1);
        g.drawFittedText("LIBERTY MUSIC SOFTWARE  |  v0.5.101",status,juce::Justification::centredRight,1);
        auto right = foot.removeFromRight(foot.getWidth()*15/100);
        g.drawFittedText(tr("CANAL MIDI","MIDI CHANNEL"),right.removeFromTop(15),juce::Justification::centred,1);
        auto macroArea=foot.removeFromRight(foot.getWidth()*23/85);
        g.setColour(juce::Colour(0xff81919f));
        g.drawFittedText(tr("MACROS DE PERFORMANCE","PERFORMANCE MACROS"),macroArea.removeFromTop(16),juce::Justification::centred,1);
        auto macroLabels=macroArea.removeFromBottom(27);
        const char* fr[]={u8"\u00c9NERGIE",u8"DENSIT\u00c9","LARGEUR","MORPH"};
        const char* en[]={"ENERGY","DENSITY","SPREAD","MORPH"};
        const int mw=macroLabels.getWidth()/4;
        for(int i=0;i<4;++i)
        {
            const int v=p.performance.values[i].load();
            auto cell=macroLabels.removeFromLeft(mw).reduced(2,0);
            g.setColour(juce::Colour(0xffaebdc9));g.setFont(10.0f);
            g.drawFittedText(tr(fr[i],en[i]),cell.removeFromTop(12),juce::Justification::centred,1);
            cell=cell.reduced(3,1);
            g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(cell.toFloat(),2);
            g.setColour(juce::Colour(0xff69e4e8));g.setFont(12.0f);
            const int route=p.performance.routes[i].load();
            if(route>=0)g.setColour(juce::Colour(0xff48d2a4));
            if(p.performance.learnTarget.load()==i)g.setColour(juce::Colour(0xffdbac55));
            g.drawFittedText(juce::String((v*100+63)/127)+"%",cell,juce::Justification::centred,1);
        }
        auto wheels=foot.removeFromLeft(wheelAreaWidth()).removeFromBottom(17);
        g.drawFittedText("PITCH",wheels.removeFromLeft(wheels.getWidth()/2),juce::Justification::centred,1);
        g.drawFittedText("MOD",wheels,juce::Justification::centred,1);
        r.removeFromBottom(8);
        if(active==0&&matrixOpen&&!browser.isVisible())drawMatrix(g,r);
        else if(active==0)drawHome(g,r);
        else if(active==1)drawArp(g,r);
        else if(active==2)drawSeq(g,r);
        else if(active==3)drawChord(g,r);
        else if(active==6)drawMatrix(g,r);
        else drawAux(g,r);
    }
private:
    void initAux()
    {
        const char* roots[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        for(int i=0;i<12;++i)scaleTonic.addItem(roots[i],i+1);
        for(int i=0;i<9;++i)scaleType.addItem("Scale "+juce::String(i),i+1);
        for(auto* c:{&scaleTonic,&scaleType}){c->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff202c38));c->setColour(juce::ComboBox::textColourId,juce::Colour(0xffeffcfd));addChildComponent(*c);}
        auto change=[this]{remember();auto w=p.outputFeelWord.load();p.outputFeelWord.store(MotionOutputFeel::sanitize((w&~255)|(scaleTonic.getSelectedId()-1)|((scaleType.getSelectedId()-1)<<4)));preset.setSelectedId(0,juce::dontSendNotification);repaint();};
        scaleTonic.onChange=change;scaleType.onChange=change;
        humanAmount.setSliderStyle(juce::Slider::LinearHorizontal);humanAmount.setTextBoxStyle(juce::Slider::TextBoxRight,false,48,20);humanAmount.setRange(0,32,1);humanAmount.setDoubleClickReturnValue(true,0);
        humanAmount.onDragStart=[this]{humanDragging=true;remember();};humanAmount.onDragEnd=[this]{humanDragging=false;};
        humanAmount.onValueChange=[this]{if(!humanDragging)remember();auto w=p.outputFeelWord.load();p.outputFeelWord.store((w&255)|(int(humanAmount.getValue())<<8));preset.setSelectedId(0,juce::dontSendNotification);repaint();};addChildComponent(humanAmount);refreshAux();
    }
    void refreshAux()
    {
        const char* fr[]={"OFF","Majeure","Mineure naturelle","Pentatonique majeure","Pentatonique mineure","Dorien","Mixolydien","Mineure harmonique","Blues"};
        const char* en[]={"OFF","Major","Natural minor","Major pentatonic","Minor pentatonic","Dorian","Mixolydian","Harmonic minor","Blues"};
        const int w=p.outputFeelWord.load();for(int i=0;i<9;++i)scaleType.changeItemText(i+1,tr(fr[i],en[i]));
        scaleTonic.setSelectedId(MotionOutputFeel::root(w)+1,juce::dontSendNotification);scaleType.setSelectedId(MotionOutputFeel::mode(w)+1,juce::dontSendNotification);
        if(!humanDragging)humanAmount.setValue(MotionOutputFeel::amount(w),juce::dontSendNotification);
    }
    void layoutAux(juce::Rectangle<int> body)
    {
        auto r=body.reduced(12);r.removeFromTop(30);
        auto row=r.removeFromTop(38);const int width=row.getWidth();
        scaleTonic.setBounds(row.removeFromLeft(width/3).reduced(3));scaleType.setBounds(row.reduced(3));
        auto h=body.reduced(12);h.removeFromTop(30);auto amount=h.removeFromTop(42);amount.removeFromLeft(amount.getWidth()/3);humanAmount.setBounds(amount.reduced(4));
        if(active==5){h.removeFromTop(8);for(int i=1;i<4;++i){auto cell=h.removeFromLeft(h.getWidth()/(4-i)).reduced(5);cell.removeFromTop(22);cell.removeFromBottom(24);globalKnobs[i].setBounds(cell);}}
    }
    void drawAux(juce::Graphics& g,juce::Rectangle<int> body)
    {
        panel(g,body);auto r=body.reduced(12);g.setColour(juce::Colour(0xffeffcfd));g.setFont(17.0f);
        g.drawFittedText(tabName(active),r.removeFromTop(30),juce::Justification::centredLeft,1);
        if(active==4)
        {
            r.removeFromTop(42);g.setFont(12);g.drawFittedText(tr("Tonique et gamme | Correction des notes MIDI en sortie","Root and scale | Output MIDI pitch correction"),r.removeFromTop(24),juce::Justification::centredLeft,1);
            const int w=p.outputFeelWord.load();auto keys=r.removeFromTop(juce::jmax(28,r.getHeight()-28));
            const char* labels[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
            for(int n=0;n<12;++n){auto key=keys.removeFromLeft(keys.getWidth()/(12-n)).reduced(2);bool on=MotionOutputFeel::allowed(n,w);g.setColour(juce::Colour(on?0xff32c5d5:0xff202c38));g.fillRoundedRectangle(key.toFloat(),4);g.setColour(juce::Colour(on?0xff101821:0xffaebdc9));g.drawFittedText(labels[n],key,juce::Justification::centred,1);}
            g.setColour(juce::Colour(0xffaebdc9));g.drawFittedText(tr("OFF : aucune correction | Note la plus proche, vers le bas en cas d'égalité","OFF: no correction | Nearest note, downward on ties"),r,juce::Justification::centredLeft,1);
        }
        else
        {
            auto amount=r.removeFromTop(42);g.setFont(12);g.drawFittedText(tr(u8"Variation de v\u00e9locit\u00e9 (\u00b1)","Velocity variation (+/-)"),amount.removeFromLeft(amount.getWidth()/3),juce::Justification::centredLeft,1);r.removeFromTop(8);
            const char* fr[]={u8"V\u00c9LOCIT\u00c9","GATE","SWING"};const char* en[]={"VELOCITY","GATE","SWING"};auto vals=p.performance.effectiveGlobals();
            for(int i=1;i<4;++i){auto cell=r.removeFromLeft(r.getWidth()/(4-i)).reduced(5);g.setColour(juce::Colour(0xffaebdc9));g.drawFittedText(tr(fr[i-1],en[i-1]),cell.removeFromTop(22),juce::Justification::centred,1);g.setColour(juce::Colour(0xff69e4e8));g.drawFittedText(juce::String(vals[i])+"%",cell.removeFromBottom(24),juce::Justification::centred,1);}
        }
    }
public:
    bool qualifyAllTabsWorkflow(juce::String& report)
    {
        const auto initial=snapshot();
        auto check=[&](bool ok,const char* msg){if(!ok)report+=juce::String(msg)+"\n";return ok;};
        auto visit=[&](int page){tabs[page].setToggleState(true,juce::dontSendNotification);tabs[page].onClick();return active==page&&tabs[page].getToggleState()&&motionCheckChildren(*this,report)&&motionCheckButtonText(*this,report);};
        browser.setVisible(false);arpEditOpen=false;matrixOpen=false;
        for(int page=0;page<7;++page)
        {
            if(!check(visit(page),"Tab navigation / geometry"))return false;
            const bool functional=page==0?globalKnobs[0].isVisible():page==1?arpOn.isVisible():page==2?seqOn.isVisible():page==3?chordOn.isVisible():page==4?scaleTonic.isVisible()&&scaleType.isVisible():page==5?humanAmount.isVisible()&&globalKnobs[1].isVisible():matrixOwners[0].isVisible()&&matrixCurves[3].isVisible();
            if(!check(functional,"Missing functional page controls"))return false;
        }
        if(!visit(4))return false;
        scaleTonic.setSelectedId(3,juce::dontSendNotification);scaleTonic.onChange();
        scaleType.setSelectedId(2,juce::dontSendNotification);scaleType.onChange();
        if(!check(MotionOutputFeel::root(p.outputFeelWord.load())==2&&MotionOutputFeel::mode(p.outputFeelWord.load())==1,"Scale GUI binding"))return false;
        if(!visit(5))return false;
        humanAmount.setValue(19,juce::dontSendNotification);humanAmount.onValueChange();
        if(!check(MotionOutputFeel::amount(p.outputFeelWord.load())==19,"Humanizer GUI binding"))return false;
        const auto edited=snapshot();historyStep(undoHistory,redoHistory);
        if(!check(MotionOutputFeel::amount(p.outputFeelWord.load())!=19,"Humanizer undo"))return false;
        historyStep(redoHistory,undoHistory);
        if(!check(snapshot()==edited,"Humanizer redo"))return false;
        if(!visit(6))return false;
        matrixOwners[0].setSelectedId(1,juce::dontSendNotification);matrixOwners[0].onChange();
        matrixOwners[0].setSelectedId(3,juce::dontSendNotification);matrixOwners[0].onChange();
        matrixLow[0].setValue(12,juce::dontSendNotification);matrixLow[0].onValueChange();
        matrixHigh[0].setValue(100,juce::dontSendNotification);matrixHigh[0].onValueChange();
        matrixCurves[0].setSelectedId(2,juce::dontSendNotification);matrixCurves[0].onChange();
        if(!check(p.performance.routeAt(0)==PerformanceState::makeRoute(1,12,100,1),"Dedicated modulation tab binding"))return false;
        const auto saved=snapshot();juce::MemoryBlock state;p.getStateInformation(state);apply(initial);p.setStateInformation(state.getData(),int(state.getSize()));refreshAux();refreshMatrix();
        if(!check(snapshot()==saved,"All module project roundtrip"))return false;
        if(!visit(0))return false;
        if(!check(!matrixOwners[0].isVisible()&&!humanAmount.isVisible()&&!scaleTonic.isVisible()&&globalKnobs[0].isVisible(),"Return to home visibility"))return false;
        apply(initial);undoHistory.clear();redoHistory.clear();timerCallback();return true;
    }
    bool qualifyAux(int page,int w,int h,bool fr,juce::String& report,int scaleChoice=100)
    {
        active=page;tabs[page].setToggleState(true,juce::dontSendNotification);if(!qualifyUI(w,h,fr,false,report,scaleChoice))return false;
        if(page==4)return scaleTonic.isVisible()&&scaleType.isVisible()&&motionCheckComboOptions(scaleTonic,report)&&motionCheckComboOptions(scaleType,report);
        if(page==5)return humanAmount.isVisible()&&globalKnobs[1].isVisible()&&globalKnobs[2].isVisible()&&globalKnobs[3].isVisible();
        if(page==6){if(!matrixSource.isVisible())return false;for(int d=0;d<4;++d)if(!matrixOwners[d].isVisible()||!matrixLow[d].isVisible()||!matrixHigh[d].isVisible()||!matrixCurves[d].isVisible()||!motionCheckComboOptions(matrixOwners[d],report)||!motionCheckComboOptions(matrixCurves[d],report))return false;return true;}return false;
    }
private:
    static juce::String noteName(int n)
    {
        if(n<0)return "-";
        return juce::MidiMessage::getMidiNoteName(n,true,true,4);
    }
    void homeTitle(juce::Graphics& g,juce::Rectangle<int> r,const juce::String& name,const juce::String& info={})
    {
        g.setColour(juce::Colour(0xffb7a16e));g.setFont(12.0f);
        auto left=r.removeFromLeft(r.getWidth()*57/100);
        g.drawFittedText(name,left.reduced(6,0),juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xff81919f));g.setFont(10.0f);
        g.drawFittedText(info,r.reduced(6,0),juce::Justification::centredRight,1);
    }
    void updateRollVisibility()
    {
        const bool chordShow=active==3&&!browser.isVisible();for(auto& b:chordCards)b.setVisible(chordShow);chordOn.setVisible(chordShow);chordHumanize.setVisible(chordShow);chordHumanizeDepth.setVisible(chordShow);chordStrum.setVisible(chordShow);chordStrumSpeed.setVisible(chordShow);chordStrumGate.setVisible(chordShow);chordStrumDirection.setVisible(chordShow);chordLearnParam.setVisible(chordShow);chordLearnButton.setVisible(chordShow);chordCaptureButton.setVisible(chordShow);chordExportButton.setVisible(chordShow);chordVoiceLead.setVisible(chordShow);chordPreset.setVisible(chordShow);chordRoute.setVisible(chordShow);chordPlay.setVisible(chordShow);chordDuration.setVisible(chordShow);chordType.setVisible(chordShow);chordInv.setVisible(chordShow);chordVoice.setVisible(chordShow);chordProgression.setVisible(chordShow);chordTonic.setVisible(chordShow);chordMode.setVisible(chordShow);
        const bool seqShow=active==2&&!browser.isVisible();seqOn.setVisible(seqShow);for(auto& b:seqRates)b.setVisible(seqShow);for(auto& b:seqDirections)b.setVisible(seqShow);for(auto& b:seqLengths)b.setVisible(seqShow);for(auto& knob:seqFeelKnobs)knob.setVisible(seqShow);seqPrev.setVisible(seqShow);seqNext.setVisible(seqShow);seqReset.setVisible(seqShow);seqName.setVisible(seqShow);for(auto& b:seqSlots)b.setVisible(seqShow);for(auto& b:seqTools)b.setVisible(seqShow);seqRandomAmount.setVisible(seqShow);const int seqLength=p.seqSettings().length;for(int row=0;row<6;++row)for(int i=0;i<16;++i)seqCells[row][i].setVisible(seqShow&&i<seqLength);
        const bool arpShow=active==1&&!browser.isVisible();
        arpOn.setVisible(arpShow);for(auto& knob:arpDynamics)knob.setVisible(arpShow);
        arpEditClose.setVisible(arpShow&&arpEditOpen);arpEditAccent.setVisible(arpShow&&arpEditOpen);arpEditMenu.setVisible(arpShow&&arpEditOpen);arpName.setVisible(arpShow&&arpEditOpen);for(auto& sl:arpStepSliders)sl.setVisible(arpShow&&arpEditOpen);
        for(auto& b:arpSlots)b.setVisible(arpShow);for(auto& b:arpLengths)b.setVisible(arpShow);for(int i=0;i<32;++i)arpSteps[i].setVisible(arpShow&&i<p.arpPattern(p.arpSettings().pattern).length);
        for(auto& b:arpRates)b.setVisible(arpShow);for(auto& b:arpOctaves)b.setVisible(arpShow);for(auto& b:arpModes)b.setVisible(arpShow);for(auto& b:arpFlags)b.setVisible(arpShow);
        const bool matrixShow=(active==6||(active==0&&matrixOpen))&&!browser.isVisible();
        matrixClose.setVisible(matrixShow&&active==0);matrixSource.setVisible(matrixShow);
        for(int d=0;d<4;++d){matrixOwners[d].setVisible(matrixShow);matrixLow[d].setVisible(matrixShow);matrixHigh[d].setVisible(matrixShow);matrixCurves[d].setVisible(matrixShow);}
        const bool show=active==0&&!browser.isVisible()&&!matrixOpen;
        for(auto* c:{&rollDivision,&rollBars,&rollRange})c->setVisible(show);
        const bool scaleShow=active==4&&!browser.isVisible(),humanShow=active==5&&!browser.isVisible();
        scaleTonic.setVisible(scaleShow);scaleType.setVisible(scaleShow);humanAmount.setVisible(humanShow);
        for(int i=0;i<4;++i)globalKnobs[i].setVisible(show||(humanShow&&i>0));
        for(auto& m:centralMacros)m.setVisible(show);for(auto& b:mapButtons)b.setVisible(show);
        for(auto* c:{&syncSource,&syncSignature,&syncGrid})c->setVisible(show);
        tempo.setVisible(show);tap.setVisible(show);
    }
    juce::String arpModeName(int m)const
    {
        const char* fr[]={"MONTE","DESCEND","MONT./DES.","DES./MONT.",u8"AL\u00c9ATOIRE",u8"ORDRE JOU\u00c9","ACCORD","EXCLUSIF","INCLUSIF"};
        const char* en[]={"UP","DOWN","UP/DOWN","DOWN/UP","RANDOM","AS PLAYED","CHORD","EXCLUSIVE","INCLUSIVE"};
        return tr(fr[m],en[m]);
    }
    void initChord()
    {
        chordOn.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202c38));chordOn.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));addChildComponent(chordOn);for(auto* b:{&chordHumanize,&chordVoiceLead,&chordStrum,&chordCaptureButton,&chordExportButton,&chordLearnButton}){b->setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));addChildComponent(*b);}chordCaptureButton.onClick=[this]{p.toggleCapture();refreshChord();};chordExportButton.onClick=[this]{if(captureChooserOpen)return;std::vector<std::uint8_t> bytes;if(!p.exportCapturedMidi(bytes)){refreshChord();return;}auto data=std::make_shared<std::vector<std::uint8_t>>(std::move(bytes));captureChooser=std::make_unique<juce::FileChooser>(tr("Exporter le MIDI","Export MIDI"),juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Liberty-Chords.mid"),"*.mid");juce::Component::SafePointer<MotionEditor> safe(this);captureChooserOpen=true;refreshChord();captureChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,data](const juce::FileChooser& f){if(safe==nullptr)return;safe->captureChooserOpen=false;safe->refreshChord();if(f.getResult()==juce::File{})return;auto file=f.getResult().withFileExtension("mid");if(!file.replaceWithData(data->data(),data->size()))juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"MIDI",safe->tr("Échec de l'export","Export failed"));});};for(auto* box:{&chordStrumSpeed,&chordStrumDirection,&chordStrumGate}){box->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff202c38));box->setColour(juce::ComboBox::textColourId,juce::Colour(0xffeffcfd));addChildComponent(*box);}for(int i=0;i<4;++i){MotionChordSettings c;c.strumSpeed=i;chordStrumSpeed.addItem(juce::String(motionStrumSpacingMs(c))+" ms",i+1);}for(int i=0;i<4;++i)chordStrumGate.addItem(juce::String(motionStrumGateMs(i))+" ms",i+1);chordStrumGate.onChange=[this]{remember();auto c=p.chordSettings();c.strumGateChoice=chordStrumGate.getSelectedId()-1;p.setChord(c);refreshChord();};chordStrumDirection.addItem(tr("HAUT","UP"),1);chordStrumDirection.addItem(tr("BAS","DOWN"),2);chordStrumSpeed.onChange=[this]{remember();auto c=p.chordSettings();c.strumSpeed=chordStrumSpeed.getSelectedId()-1;p.setChord(c);refreshChord();};chordStrumDirection.onChange=[this]{remember();auto c=p.chordSettings();c.strumDown=chordStrumDirection.getSelectedId()==2;p.setChord(c);refreshChord();};chordLearnParam.setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff202c38));chordLearnParam.setColour(juce::ComboBox::textColourId,juce::Colour(0xffeffcfd));addChildComponent(chordLearnParam);chordLearnParam.addItem(tr("TYPE","TYPE"),1);chordLearnParam.addItem(tr("RENVERSEMENT","INVERSION"),2);chordLearnParam.addItem("VOICING",3);chordLearnParam.addItem(tr("PROGRESSION","PROGRESSION"),4);chordLearnParam.addItem(tr("TONIQUE","TONIC"),5);chordLearnParam.addItem(tr("MODE","MODE"),6);chordLearnParam.setSelectedId(1,juce::dontSendNotification);chordLearnParam.onChange=[this]{p.chordLearn.cancel();refreshChord();};chordLearnButton.onClick=[this]{if(p.chordLearn.armed()>=0)p.chordLearn.cancel();else p.armChordLearn(chordLearnParam.getSelectedId());refreshChord();};chordStrum.onClick=[this]{remember();auto c=p.chordSettings();c.strum=!c.strum;if(c.strum){c.humanize=false;c.voiceLeading=false;}p.setChord(c);refreshChord();};chordHumanizeDepth.setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff202c38));chordHumanizeDepth.setColour(juce::ComboBox::textColourId,juce::Colour(0xffeffcfd));addChildComponent(chordHumanizeDepth);for(int i=0;i<5;++i)chordHumanizeDepth.addItem(juce::String(i*8),i+1);chordHumanizeDepth.onChange=[this]{remember();auto c=p.chordSettings();c.humanizeAmount=(chordHumanizeDepth.getSelectedId()-1)*8;p.setChord(c);refreshChord();};chordHumanize.onClick=[this]{remember();auto c=p.chordSettings();c.humanize=!c.humanize;p.setChord(c);refreshChord();};chordVoiceLead.onClick=[this]{remember();auto c=p.chordSettings();c.voiceLeading=!c.voiceLeading;p.setChord(c);refreshChord();};chordPreset.addItem(tr("PRÉRÉGLAGES","PRESETS"),1);for(int i=0;i<int(motionChordPresets.size());++i)chordPreset.addItem(motionChordPresets[i].name,i+2);addChildComponent(chordPreset);chordRoute.addItem(tr("DIRECT","DIRECT"),1);chordRoute.addItem("CHORD > ARP",2);chordRoute.addItem("SEQ > CHORD",3);addChildComponent(chordRoute);chordRoute.onChange=[this]{remember();auto c=p.chordSettings();c.route=chordRoute.getSelectedId()-1;p.setChord(c);if(c.enabled){auto a=p.arpSettings();a.enabled=c.route==1;p.setArp(a);auto v=p.seqSettings();v.enabled=c.route==2;p.setSeq(v);}refreshChord();refreshArp();refreshSeq();};chordPlay.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));addChildComponent(chordPlay);for(int i=0;i<4;++i)chordDuration.addItem(juce::String(1<<i)+" Q",i+1);addChildComponent(chordDuration);
        chordPlay.onClick=[this]{remember();auto c=p.chordSettings();c.autoPlay=!c.autoPlay;p.setChord(c);refreshChord();repaint();};chordDuration.onChange=[this]{remember();auto c=p.chordSettings();c.duration=chordDuration.getSelectedId()-1;p.setChord(c);refreshChord();};
        const char* names[]={"Maj","Min","Dim","Aug","Sus2","Sus4","7","Maj7","Min7","m7b5","Dim7","6","Min6","9","Maj9","Min9"};
        for(int i=0;i<16;++i){chordType.addItem(names[i],i+1);auto& b=chordCards[i];b.setButtonText(names[i]);b.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202c38));b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));b.onClick=[this,i]{remember();auto c=p.chordSettings();c.type=i;c.progression=0;p.setChord(c);refreshChord();repaint();};addChildComponent(b);}for(int i=0;i<5;++i)chordInv.addItem(juce::String(i),i+1);
        chordVoice.addItem("Close",1);chordVoice.addItem("Drop 2",2);chordVoice.addItem("Spread",3);chordVoice.addItem("Drop 3",4);chordVoice.addItem("Wide",5);chordVoice.addItem("Low Bass",6);
        chordProgression.addItem("OFF",1);const char* progressions[]={"I V vi IV","I vi IV V","ii V I I","I IV V I","vi IV I V","I IV vi V","I ii IV V","vi ii V I"};for(int i=0;i<8;++i)chordProgression.addItem(progressions[i],i+2);const char* tonics[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};for(int i=0;i<12;++i)chordTonic.addItem(tonics[i],i+1);chordMode.addItem("MAJ",1);chordMode.addItem("MIN",2);
        for(auto* c:{&chordType,&chordInv,&chordVoice,&chordProgression,&chordTonic,&chordMode}){c->setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xff202c38));c->setColour(juce::ComboBox::textColourId,juce::Colour(0xffeffcfd));addChildComponent(*c);}
        chordPreset.onChange=[this]{int i=chordPreset.getSelectedId()-2;if(i<0||i>=int(motionChordPresets.size()))return;remember();p.setChord(motionChordPresets[i].settings);auto a=p.arpSettings();a.enabled=false;p.setArp(a);auto s=p.seqSettings();s.enabled=false;p.setSeq(s);refreshChord();refreshArp();refreshSeq();repaint();};
        chordOn.onClick=[this]{remember();auto c=p.chordSettings();c.enabled=!c.enabled;p.setChord(c);if(c.enabled){auto a=p.arpSettings();a.enabled=c.route==1;p.setArp(a);auto s=p.seqSettings();s.enabled=c.route==2;p.setSeq(s);}refreshChord();refreshArp();refreshSeq();repaint();};
        auto change=[this]{remember();auto c=p.chordSettings();c.type=chordType.getSelectedId()-1;c.inversion=chordInv.getSelectedId()-1;c.voicing=chordVoice.getSelectedId()-1;c.progression=chordProgression.getSelectedId()-1;c.tonic=chordTonic.getSelectedId()-1;c.minor=chordMode.getSelectedId()==2;p.setChord(c);refreshChord();repaint();};
        chordType.onChange=change;chordInv.onChange=change;chordVoice.onChange=change;chordProgression.onChange=change;chordTonic.onChange=change;chordMode.onChange=change;refreshChord();
    }
    void refreshChord()
    {
        const auto c=p.chordSettings();bool learning=p.chordLearn.armed()>=0;chordLearnButton.setButtonText(learning?tr("ANNULER","CANCEL"):"MIDI LEARN");chordLearnButton.setToggleState(learning,juce::dontSendNotification);chordLearnButton.setEnabled(!p.performance.bypass.load());int captureStatus=p.captureState.load();chordCaptureButton.setButtonText(captureStatus==2?tr("ARRÊTER","STOP"):captureStatus==6?tr("REPRENDRE","RETRY"):(captureStatus==1||captureStatus==3)?tr("EN ATTENTE","PENDING"):tr("CAPTURE","RECORD"));chordCaptureButton.setToggleState(captureStatus==2,juce::dontSendNotification);chordCaptureButton.setEnabled(captureStatus==0||captureStatus==2||captureStatus==4||captureStatus==6);chordExportButton.setButtonText(tr("EXPORT MIDI","EXPORT MIDI"));chordExportButton.setEnabled(captureStatus==4&&!captureChooserOpen);chordHumanizeDepth.setSelectedId(c.humanizeAmount/8+1,juce::dontSendNotification);chordHumanizeDepth.setEnabled(c.humanize&&!c.strum&&(!c.autoPlay||c.route!=0));chordHumanizeDepth.setTooltip(tr("Amplitude de vélocité (0 à 32)","Velocity variation (0 to 32)"));chordHumanize.setButtonText(tr("HUMANISER","HUMANIZE"));chordVoiceLead.setButtonText(tr("CONDUITE DES VOIX","VOICE LEADING"));chordHumanize.setToggleState(c.humanize,juce::dontSendNotification);chordVoiceLead.setToggleState(c.voiceLeading,juce::dontSendNotification);chordStrum.setButtonText("STRUM");chordStrumSpeed.setSelectedId(c.strumSpeed+1,juce::dontSendNotification);chordStrumDirection.changeItemText(1,tr("HAUT","UP"));chordStrumDirection.changeItemText(2,tr("BAS","DOWN"));chordStrumDirection.setSelectedId(c.strumDown?2:1,juce::dontSendNotification);chordStrumSpeed.setEnabled(c.strum&&c.route==0&&!(c.autoPlay&&c.progression>0));chordStrumDirection.setEnabled(chordStrumSpeed.isEnabled());chordStrumGate.setSelectedId(c.strumGateChoice+1,juce::dontSendNotification);chordStrumGate.setEnabled(chordStrumSpeed.isEnabled());chordStrumGate.setTooltip(tr("Durée de chaque note","Note gate duration"));chordStrum.setToggleState(c.strum,juce::dontSendNotification);chordStrum.setEnabled(c.route==0&&!(c.autoPlay&&c.progression>0));chordHumanize.setEnabled((!c.autoPlay||c.route!=0)&&!c.strum);chordVoiceLead.setEnabled((!c.autoPlay||c.route!=0)&&!c.strum);int presetId=1;for(int i=0;i<int(motionChordPresets.size());++i)if(c.pack()==motionChordPresets[i].settings.pack()){presetId=i+2;break;}chordPreset.setSelectedId(presetId,juce::dontSendNotification);chordRoute.setSelectedId(c.route+1,juce::dontSendNotification);chordPlay.setButtonText(c.autoPlay?"AUTO":"MANUEL");chordPlay.setToggleState(c.autoPlay,juce::dontSendNotification);chordPlay.setEnabled(c.progression!=0&&c.route==0);chordDuration.setSelectedId(c.duration+1,juce::dontSendNotification);chordDuration.setEnabled(c.progression!=0&&c.autoPlay&&c.route==0);chordOn.setButtonText(c.enabled?tr("ACTIF","ON"):tr("INACTIF","OFF"));chordOn.setToggleState(c.enabled,juce::dontSendNotification);
        chordType.setSelectedId(c.type+1,juce::dontSendNotification);chordInv.setSelectedId(c.inversion+1,juce::dontSendNotification);chordVoice.setSelectedId(c.voicing+1,juce::dontSendNotification);chordProgression.setSelectedId(c.progression+1,juce::dontSendNotification);chordTonic.setSelectedId(c.tonic+1,juce::dontSendNotification);chordMode.setSelectedId(c.minor?2:1,juce::dontSendNotification);for(int i=0;i<16;++i)chordCards[i].setToggleState(c.progression==0&&c.type==i,juce::dontSendNotification);chordType.setEnabled(c.progression==0);chordTonic.setEnabled(c.progression!=0);chordMode.setEnabled(c.progression!=0);
    }
    juce::Rectangle<int> chordLeft(juce::Rectangle<int> body)const{return body.reduced(8).removeFromLeft(body.reduced(8).getWidth()*43/100);}
    void layoutChord(juce::Rectangle<int> body)
    {
        auto left=chordLeft(body).reduced(6);auto routeHead=left.removeFromTop(20);routeHead.removeFromLeft(routeHead.getWidth()*43/100);chordPreset.setBounds(routeHead.reduced(1));auto row=left.removeFromTop(36);chordOn.setBounds(row.removeFromLeft(row.getWidth()/3).reduced(2));chordType.setBounds(row.removeFromLeft(row.getWidth()/2).reduced(2));chordRoute.setBounds(row.reduced(2));
        left.removeFromTop(15);auto voice=left.removeFromTop(30);chordInv.setBounds(voice.removeFromLeft(voice.getWidth()/2).reduced(2));chordVoice.setBounds(voice.reduced(2));
        left.removeFromTop(20);
        for(int y=0;y<4;++y){auto line=left.removeFromTop(left.getHeight()/(4-y));for(int x=0;x<4;++x)chordCards[y*4+x].setBounds(line.removeFromLeft(line.getWidth()/(4-x)).reduced(2));}
        auto right=body.reduced(8);right.removeFromLeft(right.getWidth()*43/100+6);right=right.reduced(6);auto head=right.removeFromTop(20);head.removeFromLeft(head.getWidth()/2);chordPlay.setBounds(head.removeFromLeft(head.getWidth()/2).reduced(1));chordDuration.setBounds(head.reduced(1));auto second=right.removeFromTop(36);chordProgression.setBounds(second.removeFromLeft(second.getWidth()/2).reduced(2));chordTonic.setBounds(second.removeFromLeft(second.getWidth()/2).reduced(2));chordMode.setBounds(second.reduced(2));auto liveRow=right.removeFromTop(24);chordHumanize.setBounds(liveRow.removeFromLeft(liveRow.getWidth()*3/10).reduced(2));chordHumanizeDepth.setBounds(liveRow.removeFromLeft(liveRow.getWidth()/5).reduced(2));chordVoiceLead.setBounds(liveRow.removeFromLeft(liveRow.getWidth()/2).reduced(2));chordStrum.setBounds(liveRow.reduced(2));auto timingRow=right.removeFromTop(24);chordStrumSpeed.setBounds(timingRow.removeFromLeft(timingRow.getWidth()/3).reduced(2));chordStrumDirection.setBounds(timingRow.removeFromLeft(timingRow.getWidth()/2).reduced(2));chordStrumGate.setBounds(timingRow.reduced(2));auto learnRow=right.removeFromTop(24);chordLearnParam.setBounds(learnRow.removeFromLeft(learnRow.getWidth()/2).reduced(2));chordLearnButton.setBounds(learnRow.reduced(2));auto captureRow=right.removeFromTop(24);chordCaptureButton.setBounds(captureRow.removeFromLeft(captureRow.getWidth()/2).reduced(2));chordExportButton.setBounds(captureRow.reduced(2));
    }
    void drawChord(juce::Graphics& g,juce::Rectangle<int> body)
    {
        auto right=body.reduced(8);auto left=right.removeFromLeft(right.getWidth()*43/100);right.removeFromLeft(6);panel(g,left);panel(g,right);
        left=left.reduced(6);right=right.reduced(6);
        const auto c=p.chordSettings();auto leftHead=left.removeFromTop(20);homeTitle(g,leftHead.removeFromLeft(leftHead.getWidth()*43/100),tr("ACCORDS","CHORDS"));
        left.removeFromTop(36);g.setColour(juce::Colour(0xffaebdc9));g.setFont(10);
        auto label=left.removeFromTop(15);g.drawFittedText(tr("RENVERSEMENT","INVERSION"),label.removeFromLeft(label.getWidth()/2),juce::Justification::centred,1);g.drawFittedText("VOICING",label,juce::Justification::centred,1);
        left.removeFromTop(30);homeTitle(g,left.removeFromTop(20),tr(u8"BIBLIOTH\u00c8QUE D'ACCORDS","CHORD LIBRARY"));
        auto head=right.removeFromTop(20);homeTitle(g,head.removeFromLeft(head.getWidth()/2),tr("PROGRESSIONS","PROGRESSIONS"));right.removeFromTop(36);for(int i=0;i<4;++i)right.removeFromTop(24);
        auto status=right.removeFromTop(20);g.setColour(juce::Colour(0xffaebdc9));g.setFont(11);
        g.drawFittedText(c.progression?tr("4 TOUCHES CHROMATIQUES","4 CHROMATIC KEYS"):tr(u8"APER\u00c7U SUR DO4","PREVIEW ON C4"),status,juce::Justification::centred,1);
        const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const char* frNames[]={"Do","Do#","Re","Re#","Mi","Fa","Fa#","Sol","Sol#","La","La#","Si"};
        auto displayNote=[&](int n){return juce::String(displayedFrench?frNames[n%12]:names[n%12])+juce::String(n/12-1);};
        auto cards=right.removeFromTop(std::max(28,right.getHeight()*40/100));
        const int count=c.progression?4:1;
        for(int i=0;i<count;++i){auto cell=cards.removeFromLeft(cards.getWidth()/(count-i)).reduced(3);g.setColour(juce::Colour(0xff16232e));g.fillRoundedRectangle(cell.toFloat(),5);g.setColour(juce::Colour(0xff32c5d5));g.setFont(12);g.drawFittedText(c.progression?juce::String(i+1):tr("ACCORD","CHORD"),cell.removeFromTop(18),juce::Justification::centred,1);auto notes=motionBuildChord(60+i,c);juce::String text;for(int j=0;j<notes.count;++j){if(j)text+="  ";text+=displayNote(notes.notes[j]);}g.setColour(juce::Colour(0xffeffcfd));g.drawFittedText(text,cell.reduced(2),juce::Justification::centred,2);}
        auto notes=motionBuildChord(60,c);right.removeFromTop(4);
        const int low=notes.count?std::max(0,notes.notes[0]-2):48,high=notes.count?std::min(127,notes.notes[notes.count-1]+2):72;
        for(int n=low;n<=high;++n){auto key=right.removeFromLeft(right.getWidth()/(high-n+1)).reduced(1,2);bool hit=false;for(int j=0;j<notes.count;++j)hit|=notes.notes[j]==n;const int pc=n%12;const bool black=pc==1||pc==3||pc==6||pc==8||pc==10;g.setColour(juce::Colour(hit?0xff32c5d5:black?0xff080e14:0xffe6ebef));g.fillRoundedRectangle(key.toFloat(),2);if(hit){g.setColour(juce::Colour(0xff101821));g.setFont(10);g.drawFittedText(displayNote(n),key,juce::Justification::centred,1);}}
    }
public:
    bool qualifyChordPresetWorkflow(juce::String& report)
    {
        auto initial=snapshot();
        for(int i=0;i<int(motionChordPresets.size());++i){chordPreset.setSelectedId(i+2,juce::dontSendNotification);chordPreset.onChange();if(p.chordSettings().pack()!=motionChordPresets[i].settings.pack()){report+="Chord factory preset mismatch";return false;}}
        chordHumanize.onClick();chordVoiceLead.onClick();if(!p.chordSettings().humanize||!p.chordSettings().voiceLeading){report+="Chord live switches";return false;}
        auto expected=p.chordSettings().pack();juce::MemoryBlock state;p.getStateInformation(state);p.setChord({});p.setStateInformation(state.getData(),(int)state.getSize());if(p.chordSettings().pack()!=expected){report+="Chord preset project roundtrip";return false;}
        apply(initial);undoHistory.clear();redoHistory.clear();refreshChord();return true;
    }
    bool qualifyChord(int w,int h,bool fr,juce::String& report,int scaleChoice=100)
    {
        active=3;tabs[3].setToggleState(true,juce::dontSendNotification);
        if(!qualifyUI(w,h,fr,false,report,scaleChoice))return false;
        for(auto* c:{&chordType,&chordInv,&chordVoice,&chordProgression,&chordTonic,&chordMode,&chordPreset,&chordRoute,&chordDuration,&chordStrumSpeed,&chordStrumDirection,&chordStrumGate,&chordHumanizeDepth,&chordLearnParam})if(!motionCheckComboText(*c,report)||!motionCheckComboOptions(*c,report))return false;
        if(chordStrumDirection.getItemText(0)!=tr("HAUT","UP")||chordStrumDirection.getItemText(1)!=tr("BAS","DOWN")){report+="Chord direction language mismatch";return false;}
        std::array<juce::Component*,20> controls{{&chordType,&chordInv,&chordVoice,&chordProgression,&chordTonic,&chordMode,&chordPreset,&chordRoute,&chordDuration,&chordStrumSpeed,&chordStrumDirection,&chordStrumGate,&chordHumanizeDepth,&chordLearnParam,&chordOn,&chordPlay,&chordHumanize,&chordVoiceLead,&chordStrum,&chordLearnButton}};
        for(std::size_t i=0;i<controls.size();++i){auto* a=controls[i];if(!a->isVisible()||a->getWidth()<16||a->getHeight()<12||!getLocalBounds().contains(a->getBounds())){report+="Chord control geometry: "+a->getName();return false;}for(std::size_t j=0;j<i;++j)if(a->getBounds().intersects(controls[j]->getBounds())){report+="Chord control overlap";return false;}for(auto* b:{&chordCaptureButton,&chordExportButton})if(a->getBounds().intersects(b->getBounds())){report+="Chord capture overlap";return false;}}
        if(!chordCaptureButton.isVisible()||!chordExportButton.isVisible()||chordCaptureButton.getWidth()<16||chordCaptureButton.getHeight()<12||chordExportButton.getWidth()<16||chordExportButton.getHeight()<12||!getLocalBounds().contains(chordCaptureButton.getBounds())||!getLocalBounds().contains(chordExportButton.getBounds())||chordCaptureButton.getBounds().intersects(chordExportButton.getBounds())){report+="Chord capture geometry";return false;}
        return true;
    }
private:
    void initSeq()
    {
        auto setup=[this](juce::TextButton& b){b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));addChildComponent(b);};
        setup(seqOn);seqOn.onClick=[this]{auto v=p.seqSettings();remember();v.enabled=!v.enabled;p.setSeq(v);if(v.enabled){auto a=p.arpSettings();a.enabled=false;p.setArp(a);auto c=p.chordSettings();if(c.route!=2)c.enabled=false;p.setChord(c);}refreshSeq();refreshArp();};
        const char* rates[]={"1/4","1/8","1/16","1/32"};
        for(int i=0;i<4;++i)
        {
            setup(seqRates[i]);seqRates[i].setButtonText(rates[i]);seqRates[i].onClick=[this,i]{auto v=p.seqSettings();remember();v.rate=i;p.setSeq(v);refreshSeq();};
            setup(seqDirections[i]);seqDirections[i].onClick=[this,i]{auto v=p.seqSettings();remember();v.direction=i;p.setSeq(v);refreshSeq();};
            setup(seqLengths[i]);seqLengths[i].setButtonText(juce::String(4*(i+1)));seqLengths[i].onClick=[this,i]{auto v=p.seqSettings();remember();v.length=4*(i+1);p.setSeq(v);refreshSeq();updateRollVisibility();};
        }
        for(int row=0;row<6;++row)for(int i=0;i<16;++i)
        {
            auto& b=seqCells[row][i];setup(b);b.lane=row;const int lows[]={0,-12,1,5,0,1},highs[]={1,12,127,100,100,4};b.low=lows[row];b.high=highs[row];
            b.adjust=[this,row,i](int value,bool first){changeSeqValue(row,i,value,first);};b.menu=[this,row,i]{showSeqValue(row,i);};
            b.onClick=[this,row,i]{if(row==0){auto v=p.seqSettings();remember();v.steps[i].on=!v.steps[i].on;p.setSeq(v);refreshSeq();}else showSeqValue(row,i);};
        }
        const int lows[]={0,5,1,-12},highs[]={50,100,200,12},defaults[]={0,100,100,0};
        for(int i=0;i<4;++i){auto& k=seqFeelKnobs[i];k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,38,14);k.setRange(lows[i],highs[i],1);k.setDoubleClickReturnValue(true,defaults[i]);k.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(i==1?0xffd5b571:i==3?0xff48d2a4:0xff32c5d5));k.onDragStart=[this]{seqFeelDragging=true;remember();};k.onDragEnd=[this]{seqFeelDragging=false;};k.onValueChange=[this,i]{auto v=p.seqSettings();if(!seqFeelDragging)remember();v.setFeel(i,(int)seqFeelKnobs[i].getValue());p.setSeq(v);refreshSeq();};addChildComponent(k);}
        for(int i=0;i<16;++i){auto& b=seqSlots[i];setup(b);b.setButtonText(juce::String(i+1).paddedLeft('0',2));b.onClick=[this,i]{selectSeqPattern(i);};}
        setup(seqPrev);setup(seqNext);setup(seqReset);seqPrev.setButtonText("<");seqNext.setButtonText(">");seqReset.setButtonText("FACTORY");
        seqPrev.onClick=[this]{selectSeqPattern((p.seqSettings().slot+15)%16);};seqNext.onClick=[this]{selectSeqPattern((p.seqSettings().slot+1)%16);};seqReset.onClick=[this]{auto v=p.seqSettings();remember();auto f=motionFactorySeq(v.slot);f.enabled=v.enabled;p.setSeq(f);seqNameSlot=-1;refreshSeq();updateRollVisibility();repaint();};
        seqName.setInputRestrictions(12);seqName.setFont(juce::Font(11.0f));seqName.onReturnKey=[this]{commitSeqName();seqName.giveAwayKeyboardFocus();};seqName.onFocusLost=[this]{commitSeqName();};addChildComponent(seqName);
        for(int i=0;i<8;++i){auto& b=seqTools[i];setup(b);b.onClick=[this,i]{performSeqTool(i);};}
        seqRandomAmount.setSliderStyle(juce::Slider::LinearHorizontal);seqRandomAmount.setTextBoxStyle(juce::Slider::TextBoxRight,false,32,14);seqRandomAmount.setRange(0,100,1);
        seqRandomAmount.setColour(juce::Slider::trackColourId,juce::Colour(0xffd5b571));seqRandomAmount.onDragStart=[this]{seqRandomDragging=true;remember();};seqRandomAmount.onDragEnd=[this]{seqRandomDragging=false;};
        seqRandomAmount.onValueChange=[this]{auto v=p.seqSettings();if(!seqRandomDragging)remember();v.randomAmount=(int)seqRandomAmount.getValue();p.setSeq(v);};addChildComponent(seqRandomAmount);
        refreshSeq();
    }
    void commitSeqName()
    {
        auto v=p.seqSettings();if(seqNameSlot!=v.slot)return;
        auto name=seqName.getText().trim().substring(0,12);if(name==juce::String::fromUTF8(v.name.data()))return;
        remember();v.name.fill(0);name.copyToUTF8(v.name.data(),v.name.size());p.setSeq(v);repaint();
    }
    void selectSeqPattern(int slot)
    {
        commitSeqName();if(slot==p.seqSettings().slot)return;
        remember();p.selectSeqSlot(slot);seqNameSlot=-1;refreshSeq();updateRollVisibility();repaint();
    }
    void performSeqTool(int action)
    {
        auto v=p.seqSettings();if(action==0){seqClipboard=v;seqClipboardValid=true;}
        else if(action==1){if(!seqClipboardValid)return;remember();v.steps=seqClipboard.steps;v.length=seqClipboard.length;p.setSeq(v);}
        else if(action>=2&&action<=7){if(action==3&&!v.randomAmount)return;remember();motionTransformSeq(v,action,seqRandomSeed);p.setSeq(v);}
        refreshSeq();updateRollVisibility();repaint();
    }
    void changeSeqValue(int row,int i,int value,bool record=true)
    {
        if(i<0||i>=16||row<1||row>5)return;auto v=p.seqSettings();if(record)remember();
        if(row==1)v.steps[i].pitch=value;else if(row==2)v.steps[i].velocity=value;else if(row==3)v.steps[i].gate=value;else if(row==4)v.steps[i].probability=value;else v.steps[i].ratchet=value;
        p.setSeq(v);refreshSeq();repaint();
    }
    void showSeqValue(int row,int i)
    {
        const auto v=p.seqSettings();const auto& cell=seqCells[row][i];const int low=cell.low,high=cell.high,current=cell.value;
        juce::PopupMenu menu;menu.setLookAndFeel(&motionLook);
        for(int start=low;start<=high;start+=16)
        {
            juce::PopupMenu group;const int stop=std::min(start+15,high);
            for(int value=start;value<=stop;++value)group.addItem(value+1000,juce::String(value)+(row==3?"%":""),true,value==current);
            menu.addSubMenu(juce::String(start)+" / "+juce::String(stop),group);
        }
        juce::Component::SafePointer<MotionEditor> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&seqCells[row][i]),[safe,row,i](int result){if(safe!=nullptr&&result>=988)safe->changeSeqValue(row,i,result-1000);});
    }
    void refreshSeq()
    {
        const auto v=p.seqSettings();const bool show=active==2&&!browser.isVisible();
        const char* frTools[]={"COPIER","COLLER","EFFACER",u8"AL\u00c9AT.","< DEC.","DEC. >","RENVERS.","INVERS."};const char* enTools[]={"COPY","PASTE","CLEAR","RANDOM","< SHIFT","SHIFT >","REVERSE","INVERT"};
        const char* frTips[]={"Copier les pas et la longueur","Coller les pas et la longueur","Effacer les pas actifs",u8"Randomiser les pas selon l'intensit\u00e9",u8"D\u00e9caler \u00e0 gauche",u8"D\u00e9caler \u00e0 droite","Renverser l'ordre des pas","Inverser les intervalles autour de la fondamentale"};const char* enTips[]={"Copy steps and length","Paste steps and length","Clear active steps","Randomize by amount","Shift left","Shift right","Reverse step order","Invert pitch intervals about root"};
        for(int i=0;i<8;++i){seqTools[i].setButtonText(tr(frTools[i],enTools[i]));seqTools[i].setTooltip(tr(frTips[i],enTips[i]));}seqTools[1].setEnabled(seqClipboardValid);
        const int sounding=p.seqEngine.playingSlot.load();
        for(int i=0;i<16;++i){const bool playing=v.enabled&&!p.performance.bypass.load()&&i==sounding;
            seqSlots[i].setToggleState(i==v.slot,juce::dontSendNotification);seqSlots[i].setColour(juce::TextButton::buttonColourId,juce::Colour(playing?0xff655333:0xff202c38));
            seqSlots[i].setColour(juce::TextButton::buttonOnColourId,juce::Colour(playing?0xff655333:0xff14545e));
            seqSlots[i].setTooltip("P"+juce::String(i+1).paddedLeft('0',2)+(playing?tr(" - En lecture"," - Playing"):i==v.slot?tr(u8" - Sélectionné"," - Selected"):""));}
        if(seqNameSlot!=v.slot||!seqName.hasKeyboardFocus(false)){seqNameSlot=v.slot;seqName.setText(juce::String::fromUTF8(v.name.data()),false);}seqName.setTextToShowWhenEmpty("P"+juce::String(v.slot+1).paddedLeft('0',2)+" - "+tr("Sans nom","Untitled"),juce::Colour(0xff81919f));
        seqReset.setTooltip(tr(u8"R\u00e9initialiser le pattern Factory","Restore factory pattern"));
        if(!seqRandomDragging)seqRandomAmount.setValue(v.randomAmount,juce::dontSendNotification);seqRandomAmount.setTooltip(tr(u8"Intensit\u00e9 de randomisation (0-100 %)","Random amount (0-100 %)"));
        seqOn.setButtonText(v.enabled?tr("ACTIF","ON"):tr("INACTIF","OFF"));seqOn.setToggleState(v.enabled,juce::dontSendNotification);
        if(!seqFeelDragging)for(int i=0;i<4;++i)seqFeelKnobs[i].setValue(v.feel(i),juce::dontSendNotification);
        const char* fr[]={"AVANT",u8"ARRI\u00c8RE","PING-PONG",u8"AL\u00c9ATOIRE"};const char* en[]={"FORWARD","REVERSE","PING-PONG","RANDOM"};
        for(int i=0;i<4;++i){seqRates[i].setToggleState(v.rate==i,juce::dontSendNotification);seqDirections[i].setButtonText(tr(fr[i],en[i]));seqDirections[i].setToggleState(v.direction==i,juce::dontSendNotification);seqLengths[i].setToggleState(v.length==4*(i+1),juce::dontSendNotification);}
        for(int i=0;i<16;++i)
        {
            const auto st=v.steps[i];const bool live=v.enabled&&!p.performance.bypass.load()&&p.seqEngine.playingSlot.load()==v.slot&&p.seqEngine.playedStep.load()==i;
            const juce::String labels[]={st.on?"ON":"--",(st.pitch>0?"+":"")+juce::String(st.pitch),juce::String(st.velocity),juce::String(st.gate),juce::String(st.probability),"x"+juce::String(st.ratchet)};const int values[]={st.on?1:0,st.pitch,st.velocity,st.gate,st.probability,st.ratchet};
            const unsigned colours[]={0xff14545e,0xff235346,0xff164550,0xff655333,0xff423563,0xff6a3821};
            const auto heard=p.seqEngine.playingSlot.load()==v.slot?p.seqEngine.visualSteps[i].load(std::memory_order_acquire):0u;
            seqCells[1][i].setTooltip((heard&(1u<<30))?tr("Note ARP/SEQ avant moteur global : ","Generated note before global engine: ")+noteName((int)(heard&127u)):tr("Intervalle en demi-tons","Interval in semitones"));
            for(int row=0;row<6;++row){auto& b=seqCells[row][i];b.value=values[row];b.stepEnabled=st.on;b.live=live;b.actual=p.seqEngine.playingSlot.load()==v.slot?p.seqEngine.visualSteps[i].load(std::memory_order_acquire):0u;b.repaint();b.setButtonText(labels[row]);b.setColour(juce::TextButton::buttonColourId,juce::Colour(st.on?colours[row]:0xff202c38));b.setToggleState(live||(row==0&&st.on),juce::dontSendNotification);b.setVisible(show&&i<v.length);}
        }
    }
    void layoutSeq(juce::Rectangle<int> body)
    {
        auto right=body.removeFromRight(body.getWidth()*23/100).reduced(5);body.removeFromRight(4);auto left=body.reduced(5);
        auto tools=left.removeFromBottom(21);auto bank=left.removeFromBottom(20);bank.removeFromLeft(64);for(int i=0;i<16;++i)seqSlots[i].setBounds(bank.removeFromLeft(bank.getWidth()/(16-i)).reduced(1));
        auto amount=tools.removeFromRight(std::max(80,tools.getWidth()/6));amount.removeFromLeft(2);seqRandomAmount.setBounds(amount.reduced(1));for(int i=0;i<8;++i)seqTools[i].setBounds(tools.removeFromLeft(tools.getWidth()/(8-i)).reduced(1));
        auto top=left.removeFromTop(19);top.removeFromLeft(top.getWidth()/3);seqPrev.setBounds(top.removeFromLeft(22).reduced(1));seqReset.setBounds(top.removeFromRight(58).reduced(1));seqNext.setBounds(top.removeFromRight(22).reduced(1));seqName.setBounds(top.reduced(1));left.removeFromLeft(64);left.removeFromTop(13);
        for(int row=0;row<6;++row){auto lane=left.removeFromTop(row==0?std::max(18,left.getHeight()/9):row==1&&left.getHeight()>=230?left.getHeight()/3:left.getHeight()/(6-row));for(int i=0;i<16;++i)seqCells[row][i].setBounds(lane.removeFromLeft(lane.getWidth()/(16-i)).reduced(1,2));}
        right.removeFromTop(17);seqOn.setBounds(right.removeFromTop(20).reduced(1));right.removeFromTop(11);
        auto rates=right.removeFromTop(20);for(int i=0;i<4;++i)seqRates[i].setBounds(rates.removeFromLeft(rates.getWidth()/(4-i)).reduced(1));
        right.removeFromTop(11);auto dirs=right.removeFromTop(36);for(int row=0;row<2;++row){auto strip=dirs.removeFromTop(dirs.getHeight()/(2-row));for(int col=0;col<2;++col)seqDirections[row*2+col].setBounds(strip.removeFromLeft(strip.getWidth()/(2-col)).reduced(1));}
        right.removeFromTop(11);auto lens=right.removeFromTop(20);for(int i=0;i<4;++i)seqLengths[i].setBounds(lens.removeFromLeft(lens.getWidth()/(4-i)).reduced(1));
        right.removeFromTop(16);for(int i=0;i<4;++i){auto cell=right.removeFromLeft(right.getWidth()/(4-i)).reduced(1,0);cell.removeFromTop(10);seqFeelKnobs[i].setBounds(cell);}
    }
    void drawSeq(juce::Graphics& g,juce::Rectangle<int> body)
    {
        auto right=body.removeFromRight(body.getWidth()*23/100);body.removeFromRight(4);panel(g,right);panel(g,body);
        const auto v=p.seqSettings();const int play=(v.enabled&&!p.performance.bypass.load()&&p.seqEngine.playingSlot.load()==v.slot)?p.seqEngine.playedStep.load():-1;auto left=body.reduced(5);left.removeFromBottom(21);auto bank=left.removeFromBottom(20);g.setFont(10);g.setColour(juce::Colour(0xffbba16d));g.drawFittedText("P"+juce::String(v.slot+1).paddedLeft('0',2)+" / 16",bank.removeFromLeft(64),juce::Justification::centredLeft,1);auto top=left.removeFromTop(19);homeTitle(g,top.removeFromLeft(top.getWidth()/3),tr(u8"\u00c9DITEUR DE PAS","STEP EDITOR"),v.enabled&&p.seqEngine.playingSlot.load()>=0&&p.seqEngine.playingSlot.load()!=v.slot?"P"+juce::String(p.seqEngine.playingSlot.load()+1).paddedLeft('0',2)+" >":juce::String(v.length));
        auto labels=left.removeFromLeft(64);labels.removeFromTop(13);auto numbers=left.removeFromTop(13);g.setFont(10);
        for(int i=0;i<16;++i){auto n=numbers.removeFromLeft(numbers.getWidth()/(16-i));g.setColour(juce::Colour(i==play?0xff69e4e8:i%4==0?0xffd5b571:0xff81919f));g.drawFittedText(juce::String(i+1),n,juce::Justification::centred,1);}
        if(play>=0&&play<v.length){const int x=left.getX()+left.getWidth()*play/16;const int w=left.getWidth()*(play+1)/16-left.getWidth()*play/16;g.setColour(juce::Colour(0xff32c5d5).withAlpha(.12f));g.fillRect(x,left.getY(),w,left.getHeight());}
        const char* fr[]={"PAS ON","HAUTEUR",u8"V\u00c9LOCIT\u00c9","GATE %","PROBA. %","RATCHET"};const char* en[]={"STEP ON","PITCH","VELOCITY","GATE %","PROB. %","RATCHET"};
        for(int row=0;row<6;++row){auto l=labels.removeFromTop(row==0?std::max(18,labels.getHeight()/9):row==1&&labels.getHeight()>=230?labels.getHeight()/3:labels.getHeight()/(6-row));const unsigned laneColours[]={0xff32c5d5,0xff48d2a4,0xff32c5d5,0xffd5b571,0xffad86e5,0xffef945f};g.setColour(juce::Colour(laneColours[row]));g.fillRoundedRectangle((float)l.getX()+1,(float)l.getCentreY()-6,2,12,1);g.setColour(juce::Colour(0xffaebdc9));g.drawFittedText(tr(fr[row],en[row]),l.reduced(5,1),juce::Justification::centredLeft,1);}
        right=right.reduced(5);homeTitle(g,right.removeFromTop(17),tr(u8"S\u00c9QUENCEUR","SEQUENCER"));
        right.removeFromTop(20);g.setColour(juce::Colour(0xffaebdc9));g.drawFittedText(tr("DIVISION","RATE"),right.removeFromTop(11),juce::Justification::centredLeft,1);right.removeFromTop(20);
        g.drawFittedText(tr("DIRECTION","DIRECTION"),right.removeFromTop(11),juce::Justification::centredLeft,1);right.removeFromTop(36);
        g.drawFittedText(tr("LONGUEUR","LENGTH"),right.removeFromTop(11),juce::Justification::centredLeft,1);right.removeFromTop(20);
        homeTitle(g,right.removeFromTop(16),"GROOVE & FEEL",noteName(p.seqEngine.heldRoot.load()));const char* frFeel[]={"SW %","GATE %","VEL. %","PITCH"};g.setColour(juce::Colour(0xffaebdc9));g.setFont(9);for(int i=0;i<4;++i){auto cell=right.removeFromLeft(right.getWidth()/(4-i)).reduced(1,0);g.drawFittedText(frFeel[i],cell.removeFromTop(10),juce::Justification::centred,1);}
    }
    void initArp()
    {
        const char* rates[]={"1/1","1/2","1/4","1/8","1/16","1/32","1/4T","1/8T","1/16T","1/32T","1/8D","1/16D"};
        auto setup=[this](juce::TextButton& b){b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff14545e));addChildComponent(b);};
        setup(arpOn);arpOn.onClick=[this]{auto a=p.arpSettings();remember();a.enabled=!a.enabled;p.setArp(a);if(a.enabled){auto v=p.seqSettings();v.enabled=false;p.setSeq(v);auto c=p.chordSettings();if(c.route!=1)c.enabled=false;p.setChord(c);}refreshSeq();refreshArp();};
        for(int i=0;i<12;++i){auto& b=arpRates[i];setup(b);b.setButtonText(rates[i]);b.onClick=[this,i]{auto a=p.arpSettings();remember();a.rate=i;p.setArp(a);refreshArp();};}
        for(int i=0;i<8;++i){auto& b=arpOctaves[i];setup(b);b.setButtonText(juce::String(i+1));b.onClick=[this,i]{auto a=p.arpSettings();remember();a.octaves=i+1;p.setArp(a);refreshArp();};}
        for(int i=0;i<9;++i){auto& b=arpModes[i];b.mode=i;setup(b);b.setButtonText(arpModeName(i));b.onClick=[this,i]{auto a=p.arpSettings();remember();a.mode=i;p.setArp(a);refreshArp();};}
        const int low[]={5,0,1,1,0,0},high[]={100,50,200,4,100,100},def[]={70,0,100,1,100,0};
        for(int i=0;i<6;++i)
        {
            auto& knob=arpDynamics[i];knob.setName("ARP-DYNAMICS-"+juce::String(i));knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,45,16);knob.setRange(low[i],high[i],1);
            if(i!=3)knob.setTextValueSuffix("%");knob.setDoubleClickReturnValue(true,def[i]);
            const unsigned colours[]={0xffd5b571,0xff48d2a4,0xff32c5d5,0xffdf975b,0xffad86e5,0xffdf789f};knob.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(colours[i]));
            knob.onDragStart=[this]{arpDragging=true;remember();};knob.onDragEnd=[this]{arpDragging=false;};
            knob.onValueChange=[this,i]{auto a=p.arpSettings();if(!arpDragging)remember();a.setDynamic(i,(int)arpDynamics[i].getValue());p.setArp(a);};
            addChildComponent(knob);
        }
        for(int i=0;i<3;++i){auto& b=arpFlags[i];setup(b);b.onClick=[this,i]{auto a=p.arpSettings();remember();if(i==0)a.hold=!a.hold;if(i==1)a.latch=!a.latch;if(i==2)a.retrigger=!a.retrigger;p.setArp(a);refreshArp();};}
        for(int i=0;i<16;++i){auto& b=arpSlots[i];setup(b);b.setButtonText(juce::String(i+1).paddedLeft('0',2));b.onClick=[this,i]{commitArpName();auto a=p.arpSettings();remember();a.pattern=i;p.setArp(a);refreshArp();updateRollVisibility();repaint();};}
        for(int i=0;i<4;++i){auto& b=arpLengths[i];setup(b);b.setButtonText(juce::String(8*(i+1)));b.onClick=[this,i]{const int slot=p.arpSettings().pattern;auto pattern=p.arpPattern(slot);remember();pattern.length=8*(i+1);p.setArpPattern(slot,pattern);refreshArp();updateRollVisibility();repaint();};}
        for(int i=0;i<32;++i){auto& b=arpSteps[i];setup(b);b.setButtonText(juce::String(i+1));b.onClick=[this,i]{arpEditStep=i;arpEditOpen=true;refreshArp();updateRollVisibility();repaint();};}
        setup(arpEditClose);arpEditClose.setButtonText("X");arpEditClose.onClick=[this]{commitArpName();arpEditOpen=false;updateRollVisibility();repaint();};
        setup(arpEditAccent);arpEditAccent.onClick=[this]{applyArpStep(p.arpSettings().pattern,arpEditStep,5);};
        setup(arpEditMenu);arpEditMenu.setButtonText("...");arpEditMenu.onClick=[this]{showArpManagement();};
        arpName.setInputRestrictions(12);arpName.setFont(juce::Font(12.0f));arpName.onReturnKey=[this]{commitArpName();arpName.giveAwayKeyboardFocus();};arpName.onFocusLost=[this]{commitArpName();};addChildComponent(arpName);
        for(int i=0;i<3;++i)
        {
            auto& sl=arpStepSliders[i];sl.setSliderStyle(juce::Slider::LinearHorizontal);sl.setTextBoxStyle(juce::Slider::TextBoxRight,false,40,16);
            sl.setRange(i==0?0:i==1?1:5,i==1?200:100,1);sl.setTextValueSuffix("%");sl.setColour(juce::Slider::trackColourId,juce::Colour(0xff32c5d5));
            sl.onDragStart=[this]{arpStepDragging=true;remember();};sl.onDragEnd=[this]{arpStepDragging=false;};
            sl.onValueChange=[this,i]{auto slot=p.arpSettings().pattern;auto pattern=p.arpPattern(slot);const int step=std::min(arpEditStep,pattern.length-1);int v[3]={pattern.probability(step),pattern.velocity(step),pattern.gate(step)};v[i]=(int)arpStepSliders[i].getValue();if(!arpStepDragging)remember();pattern.setDetail(step,v[0],v[1],v[2]);p.setArpPattern(slot,pattern);refreshArp();repaint();};
            addChildComponent(sl);
        }
        refreshArp();
    }
    void commitArpName()
    {
        if(!arpEditOpen||arpNameSlot<0)return;const int slot=arpNameSlot;auto pattern=p.arpPattern(slot);
        auto name=arpName.getText().trim().substring(0,12);if(name==juce::String::fromUTF8(pattern.name.data()))return;
        remember();pattern.name.fill(0);name.copyToUTF8(pattern.name.data(),pattern.name.size());p.setArpPattern(slot,pattern);repaint();
    }
    void manageArpPattern(int slot,int action)
    {
        if(action==1){remember();p.setArpPattern(slot,MotionArpPattern::factory(slot));}
        else if(action>=100&&action<116&&action-100!=slot){remember();p.setArpPattern(action-100,p.arpPattern(slot));}
        else return;
        refreshArp();repaint();
    }
    void showArpManagement()
    {
        const int slot=p.arpSettings().pattern;juce::PopupMenu menu,copy;menu.setLookAndFeel(&motionLook);
        menu.addItem(1,tr(u8"R\u00e9initialiser le pattern","Reset pattern"));
        for(int i=0;i<16;++i)copy.addItem(100+i,juce::String(i+1),i!=slot);
        menu.addSubMenu(tr("Dupliquer vers","Duplicate to"),copy);
        juce::Component::SafePointer<MotionEditor> safe(this);menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&arpEditMenu),[safe,slot](int r){if(safe!=nullptr)safe->manageArpPattern(slot,r);});
    }
    void applyArpStep(int slot,int step,int action)
    {
        auto pattern=p.arpPattern(slot);if(step<0||step>=pattern.length)return;
        if(action<1||action>5)return;
        remember();if(action==5)pattern.toggleAccent(step);else pattern.setDetail(step,MotionArpPattern::probabilities[action-1],pattern.velocity(step),pattern.gate(step));p.setArpPattern(slot,pattern);refreshArp();repaint();
    }
    void showArpStepMenu(int step)
    {
        const int slot=p.arpSettings().pattern;const auto pattern=p.arpPattern(slot);
        juce::PopupMenu menu;menu.setLookAndFeel(&motionLook);
        for(int i=0;i<4;++i)menu.addItem(i+1,tr(u8"Probabilit\u00e9 ","Probability ")+juce::String(MotionArpPattern::probabilities[i])+"%",true,(pattern.step(step)&3)==i);
        menu.addItem(5,"Accent",true,pattern.accent(step));
        juce::Component::SafePointer<MotionEditor> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&arpSteps[step]),[safe,slot,step](int result){if(safe!=nullptr)safe->applyArpStep(slot,step,result);});
    }
    void refreshArp()
    {
        const auto a=p.arpSettings();
        arpOn.setButtonText(a.enabled?tr("ACTIF","ON"):tr("INACTIF","OFF"));arpOn.setToggleState(a.enabled,juce::dontSendNotification);
        for(int i=0;i<12;++i)arpRates[i].setToggleState(i==a.rate,juce::dontSendNotification);
        for(int i=0;i<8;++i)arpOctaves[i].setToggleState(i+1==a.octaves,juce::dontSendNotification);
        for(int i=0;i<9;++i){arpModes[i].setButtonText(arpModeName(i));arpModes[i].setToggleState(i==a.mode,juce::dontSendNotification);}
        if(!arpDragging)for(int i=0;i<6;++i)arpDynamics[i].setValue(a.dynamic(i),juce::dontSendNotification);
        arpFlags[0].setButtonText(tr("MAINTIEN","HOLD"));arpFlags[1].setButtonText(tr(u8"M\u00c9MOIRE","LATCH"));arpFlags[2].setButtonText(tr("RELANCE","RETRIGGER"));
        arpFlags[0].setToggleState(a.hold,juce::dontSendNotification);arpFlags[1].setToggleState(a.latch,juce::dontSendNotification);arpFlags[2].setToggleState(a.retrigger,juce::dontSendNotification);
        const auto pattern=p.arpPattern(a.pattern);arpEditStep=std::clamp(arpEditStep,0,pattern.length-1);
        if(arpEditOpen)
        {
            if(arpNameSlot!=a.pattern||!arpName.hasKeyboardFocus(false)){arpNameSlot=a.pattern;arpName.setText(juce::String::fromUTF8(pattern.name.data()),false);}
            arpName.setTextToShowWhenEmpty(tr("Nom du pattern","Pattern name"),juce::Colour(0xff81919f));
            arpEditAccent.setButtonText("ACC");arpEditAccent.setToggleState(pattern.accent(arpEditStep),juce::dontSendNotification);
            if(!arpStepDragging){arpStepSliders[0].setValue(pattern.probability(arpEditStep),juce::dontSendNotification);arpStepSliders[1].setValue(pattern.velocity(arpEditStep),juce::dontSendNotification);arpStepSliders[2].setValue(pattern.gate(arpEditStep),juce::dontSendNotification);}
        }
        for(int i=0;i<16;++i){arpSlots[i].setToggleState(i==a.pattern,juce::dontSendNotification);const auto item=p.arpPattern(i);const auto name=juce::String::fromUTF8(item.name.data());arpSlots[i].setTooltip("P"+juce::String(i+1).paddedLeft('0',2)+(name.isNotEmpty()?" - "+name:juce::String())+" | "+juce::String(item.length)+tr(" pas"," steps"));}
        for(int i=0;i<4;++i)arpLengths[i].setToggleState(pattern.length==8*(i+1),juce::dontSendNotification);
        for(int i=0;i<32;++i){auto& b=arpSteps[i];const bool live=a.enabled&&!p.performance.bypass.load()&&p.arpEngine.playingPattern.load()==a.pattern&&p.arpEngine.playedStep.load()==i;
            b.setColour(juce::TextButton::buttonColourId,juce::Colour(pattern.probability(i)==0?0xff13191e:pattern.accent(i)?0xff625030:0xff1d4651));
            b.probability=pattern.probability(i);b.accented=pattern.accent(i);b.playing=live;b.repaint();b.setToggleState(live||(arpEditOpen&&i==arpEditStep),juce::dontSendNotification);b.setTooltip(tr(u8"Probabilit\u00e9 ","Probability ")+juce::String(pattern.probability(i))+"% | Accent "+(pattern.accent(i)?tr("Oui","Yes"):tr("Non","No")));b.setVisible(active==1&&!browser.isVisible()&&i<pattern.length);}
    }
    juce::Rectangle<int> arpLeft(juce::Rectangle<int> r)const{return r.removeFromLeft(r.getWidth()*34/100);}
    void layoutArp(juce::Rectangle<int> body)
    {
        auto left=arpLeft(body).reduced(5);auto engine=left.removeFromTop(left.getHeight()*52/100);
        engine.removeFromTop(17);arpOn.setBounds(engine.removeFromTop(24).removeFromLeft(engine.getWidth()/3).reduced(1));
        engine.removeFromTop(12);auto rates=engine.removeFromTop(engine.getHeight()*56/100);
        for(int row=0;row<2;++row){auto strip=rates.removeFromTop(rates.getHeight()/(2-row));for(int col=0;col<6;++col)arpRates[row*6+col].setBounds(strip.removeFromLeft(strip.getWidth()/(6-col)).reduced(1));}
        engine.removeFromTop(12);for(int i=0;i<8;++i)arpOctaves[i].setBounds(engine.removeFromLeft(engine.getWidth()/(8-i)).reduced(1));
        left.removeFromTop(4);left.removeFromTop(19);
        for(int row=0;row<3;++row){auto strip=left.removeFromTop(left.getHeight()/(3-row));for(int col=0;col<3;++col)arpModes[row*3+col].setBounds(strip.removeFromLeft(strip.getWidth()/(3-col)).reduced(2,1));}
        body.removeFromLeft(body.getWidth()*34/100+4);auto lower=body.removeFromBottom(body.getHeight()*45/100);auto pattern=lower.removeFromRight(lower.getWidth()*36/100).reduced(4);lower.removeFromRight(4);lower=lower.reduced(5);
        pattern.removeFromTop(19);auto lengths=pattern.removeFromBottom(20);for(int i=0;i<4;++i)arpLengths[i].setBounds(lengths.removeFromLeft(lengths.getWidth()/(4-i)).reduced(1));
        for(int row=0;row<2;++row){auto strip=pattern.removeFromTop(pattern.getHeight()/(2-row));for(int col=0;col<8;++col)arpSlots[row*8+col].setBounds(strip.removeFromLeft(strip.getWidth()/(8-col)).reduced(1));}
        auto edit=body.reduced(5);edit.removeFromBottom(36);edit.removeFromTop(19);auto actions=edit.removeFromTop(20);arpEditClose.setBounds(actions.removeFromRight(26).reduced(1));arpEditMenu.setBounds(actions.removeFromRight(30).reduced(1));arpEditAccent.setBounds(actions.removeFromRight(45).reduced(1));arpName.setBounds(actions.reduced(1));for(int i=0;i<3;++i){auto cell=edit.removeFromLeft(edit.getWidth()/(3-i)).reduced(2,0);cell.removeFromTop(11);arpStepSliders[i].setBounds(cell);}
        auto steps=body.reduced(5).removeFromBottom(36);for(int row=0;row<2;++row){auto strip=steps.removeFromTop(18);for(int col=0;col<16;++col)arpSteps[row*16+col].setBounds(strip.removeFromLeft(strip.getWidth()/(16-col)).reduced(1));}
        lower.removeFromTop(19);auto flagRow=lower.removeFromBottom(22);for(int i=0;i<3;++i)arpFlags[i].setBounds(flagRow.removeFromLeft(flagRow.getWidth()/(3-i)).reduced(1));for(int i=0;i<6;++i){auto cell=lower.removeFromLeft(lower.getWidth()/(6-i)).reduced(2,0);cell.removeFromTop(11);arpDynamics[i].setBounds(cell);}
    }
    void drawArpContour(juce::Graphics& g,juce::Rectangle<int> area)
    {
        if(area.getWidth()<20||area.getHeight()<18)return;
        juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(area);
        g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(area.toFloat(),3);
        const auto slot=p.arpEngine.playingPattern.load();if(slot<0||slot>=16)return;
        const int n=juce::jlimit(8,32,p.arpEngine.visualLength.load(std::memory_order_relaxed));
        std::array<unsigned,32> data{};int low=127,high=0;
        for(int i=0;i<n;++i){data[i]=p.arpEngine.visualSteps[i].load(std::memory_order_acquire);if(data[i]&(1u<<30)){const int note=(int)(data[i]&127u);low=std::min(low,note);high=std::max(high,note);}}
        if(low>high){low=48;high=72;}else if(high-low<12){low=std::max(0,low-6);high=std::min(127,high+6);}
        auto velocity=area.removeFromBottom(juce::jlimit(7,30,area.getHeight()/4));auto grid=area.reduced(2,2);
        if(grid.getHeight()<2)return;
        const float cell=grid.getWidth()/(float)n;juce::Path contour;bool started=false;
        for(int pitch=low;pitch<=high;++pitch)if(pitch%12==0){const int y=grid.getBottom()-2-(grid.getHeight()-4)*(pitch-low)/std::max(1,high-low);g.setColour(juce::Colour(0xff655333).withAlpha(.52f));g.drawHorizontalLine(y,(float)grid.getX(),(float)grid.getRight());}
        g.setColour(juce::Colour(0xff34414d));g.drawHorizontalLine(velocity.getY(),(float)velocity.getX(),(float)velocity.getRight());
        for(int i=0;i<n;++i)
        {
            const float x=grid.getX()+cell*i;const auto d=data[i];const bool visited=(d&(1u<<29))!=0,played=(d&(1u<<30))!=0,accented=(d&(1u<<28))!=0;
            g.setColour(juce::Colour(i%4==0?0xff655333:0xff34414d));g.drawVerticalLine((int)x,(float)grid.getY(),(float)velocity.getBottom());
            if(i==p.arpEngine.playedStep.load()){g.setColour(juce::Colour(0xff32c5d5).withAlpha(.13f));g.fillRect(juce::Rectangle<float>(x,(float)grid.getY(),cell,(float)(velocity.getBottom()-grid.getY())));}
            if(!visited||!played){started=false;if(visited){g.setColour(juce::Colour(0xff62727d));g.drawHorizontalLine(grid.getCentreY(),x+2,x+cell-2);}continue;}
            const int note=d&127u,vel=(d>>7)&127u,chance=(d>>14)&127u,gate=(d>>21)&127u;
            const float y=grid.getBottom()-2-(grid.getHeight()-4)*(note-low)/(float)std::max(1,high-low);
            const auto c=juce::Colour(accented?0xffd5b571:0xff32c5d5);
            const float width=std::max(2.0f,(cell-3)*gate/100.0f);
            g.setColour(c.withAlpha(.35f+.65f*chance/100.0f));g.fillRoundedRectangle(x+1,y-2,width,4,1);
            if(started)contour.lineTo(x+1,y);else{contour.startNewSubPath(x+1,y);started=true;}
            const float vh=std::max(1.0f,velocity.getHeight()*vel/127.0f);g.setColour(c);g.fillRect(juce::Rectangle<float>(x+1,velocity.getBottom()-vh,std::max(1.0f,cell-3),vh));
        }
        g.setColour(juce::Colour(0xff32c5d5).withAlpha(.65f));g.strokePath(contour,juce::PathStrokeType(1));
        const int current=p.arpEngine.playedStep.load();if(current>=0&&current<n){const int x=(int)(grid.getX()+cell*current);g.setColour(juce::Colour(0xff69e4e8));g.drawVerticalLine(x,(float)grid.getY(),(float)velocity.getBottom());}
    }
    void drawArp(juce::Graphics& g,juce::Rectangle<int> body)
    {
        auto left=body.removeFromLeft(body.getWidth()*34/100);body.removeFromLeft(4);
        panel(g,left);auto inside=left.reduced(5);auto engine=inside.removeFromTop(inside.getHeight()*52/100);
        const auto a=p.arpSettings();
        homeTitle(g,engine.removeFromTop(17),tr("MOTEUR ARP","ARP ENGINE"),a.enabled?tr("ACTIF","ACTIVE"):tr("INACTIF","OFF"));
        auto status=engine.removeFromTop(24);status.removeFromLeft(status.getWidth()/3);g.setColour(juce::Colour(0xff69e4e8));g.setFont(10);
        g.drawFittedText(arpModeName(a.mode)+" | "+arpRates[a.rate].getButtonText()+" | "+juce::String(a.octaves)+" OCT",status.reduced(2),juce::Justification::centred,1);
        g.setColour(juce::Colour(0xffaebdc9));g.drawFittedText(tr("DIVISION","RATE"),engine.removeFromTop(12),juce::Justification::centredLeft,1);
        engine.removeFromTop(engine.getHeight()*56/100);g.drawFittedText(tr("OCTAVES","OCTAVE RANGE"),engine.removeFromTop(12),juce::Justification::centredLeft,1);
        inside.removeFromTop(4);homeTitle(g,inside.removeFromTop(19),tr("MODE ARP","ARP MODE"));
        auto lower=body.removeFromBottom(body.getHeight()*45/100);body.removeFromBottom(4);
        panel(g,body);auto visual=body.reduced(5);homeTitle(g,visual.removeFromTop(19),tr("VISUALISEUR ARP","PATTERN VISUALIZER"),arpEditOpen?tr("PAS ","STEP ")+juce::String(arpEditStep+1):a.enabled&&!p.performance.bypass.load()?tr("CONTOUR ARP","ARP CONTOUR"):tr(u8"SORTIE R\u00c9ELLE","LIVE OUTPUT"));
        visual.removeFromBottom(36);
        if(!arpEditOpen){if(a.enabled&&!p.performance.bypass.load())drawArpContour(g,visual);else drawTrace(g,visual,p.outputTrace,true,true);}
        else
        {
            visual.removeFromTop(20);const char* fr[]={"PROBA.",u8"V\u00c9LOCIT\u00c9","GATE"};const char* en[]={"PROB.","VELOCITY","GATE"};
            g.setColour(juce::Colour(0xffaebdc9));g.setFont(10);
            for(int i=0;i<3;++i){auto cell=visual.removeFromLeft(visual.getWidth()/(3-i)).reduced(2,0);g.drawFittedText(tr(fr[i],en[i])+" "+juce::String(arpEditStep+1),cell.removeFromTop(11),juce::Justification::centred,1);}
        }
        auto pattern=lower.removeFromRight(lower.getWidth()*36/100);lower.removeFromRight(4);panel(g,pattern);auto patternHeader=pattern.reduced(4).removeFromTop(19);homeTitle(g,patternHeader,"PATTERN",juce::String(a.pattern+1)+"/16"+(a.enabled&&p.arpEngine.playingPattern.load()>=0&&p.arpEngine.playingPattern.load()!=a.pattern?" *":""));
        panel(g,lower);auto controls=lower.reduced(5);homeTitle(g,controls.removeFromTop(19),tr("DYNAMIQUE & TEMPS","DYNAMICS & TIMING"));controls.removeFromBottom(22);
        const char* fr[]={"GATE","SWING",u8"V\u00c9LOCIT\u00c9",u8"R\u00c9P\u00c9T.","PROBA.","ACCENT"};
        const char* en[]={"GATE","SWING","VELOCITY","REPEAT","PROB.","ACCENT"};
        g.setColour(juce::Colour(0xffaebdc9));g.setFont(10);
        for(int i=0;i<6;++i){auto cell=controls.removeFromLeft(controls.getWidth()/(6-i)).reduced(2,0);g.drawFittedText(tr(fr[i],en[i]),cell.removeFromTop(11),juce::Justification::centred,1);}

    }
    void initMatrix()
    {
        matrixClose.setButtonText("X");matrixClose.onClick=[this]{matrixOpen=false;updateRollVisibility();repaint();};addChildComponent(matrixClose);
        for(int i=0;i<4;++i)matrixSource.addItem("M"+juce::String(i+1),i+1);
        matrixSource.onChange=[this]{matrixFocus=matrixSource.getSelectedId()-1;refreshMatrix();repaint();};addChildComponent(matrixSource);
        for(int d=0;d<4;++d)
        {
            auto& owner=matrixOwners[d];owner.addItem("-",1);for(int i=0;i<4;++i)owner.addItem("M"+juce::String(i+1),i+2);
            owner.onChange=[this,d]{
                const int i=matrixOwners[d].getSelectedId()-2,old=p.performance.owner(d);
                if(i==old)return;remember();
                if(i<0){if(old>=0)p.performance.removeDestination(old,d);}
                else p.performance.setDestination(i,d,0,127,0);
                refreshMatrix();refreshMaps();preset.setSelectedId(0,juce::dontSendNotification);repaint();
            };addChildComponent(owner);
            auto& curve=matrixCurves[d];for(int c=0;c<3;++c)curve.addItem(curveName(c),c+1);
            curve.onChange=[this,d]{editMatrixRow(d);};addChildComponent(curve);
            for(auto* sl:{&matrixLow[d],&matrixHigh[d]})
            {
                sl->setSliderStyle(juce::Slider::LinearHorizontal);sl->setTextBoxStyle(juce::Slider::TextBoxRight,false,32,18);
                sl->setRange(0,127,1);sl->setColour(juce::Slider::trackColourId,juce::Colour(0xff32c5d5));
                sl->onDragStart=[this]{matrixDragging=true;remember();};
                sl->onDragEnd=[this]{matrixDragging=false;};
                sl->onValueChange=[this,d]{editMatrixRow(d);};addChildComponent(*sl);
            }
        }
        refreshMatrix();
    }
    void openMatrix(int i)
    {
        matrixFocus=juce::jlimit(0,3,i);matrixOpen=true;refreshMatrix();updateRollVisibility();repaint();
    }
    void editMatrixRow(int d)
    {
        const int i=p.performance.owner(d);if(i<0)return;
        const int lo=(int)matrixLow[d].getValue(),hi=(int)matrixHigh[d].getValue(),c=matrixCurves[d].getSelectedId()-1;
        if(p.performance.routeAt(d)==PerformanceState::makeRoute(i,lo,hi,c))return;
        if(!matrixDragging)remember();
        p.performance.setDestination(i,d,lo,hi,c);refreshMaps();preset.setSelectedId(0,juce::dontSendNotification);repaint();
    }
    void refreshMatrix()
    {
        matrixSource.setSelectedId(matrixFocus+1,juce::dontSendNotification);
        for(int d=0;d<4;++d)
        {
            const int r=p.performance.routeAt(d),i=PerformanceState::source(r);
            matrixOwners[d].setSelectedId(i+2,juce::dontSendNotification);
            if(!matrixDragging){matrixLow[d].setValue(i>=0?PerformanceState::minimum(r):0,juce::dontSendNotification);matrixHigh[d].setValue(i>=0?PerformanceState::maximum(r):127,juce::dontSendNotification);}
            matrixCurves[d].setSelectedId(PerformanceState::curve(r)+1,juce::dontSendNotification);
            matrixLow[d].setEnabled(i>=0);matrixHigh[d].setEnabled(i>=0);matrixCurves[d].setEnabled(i>=0);
        }
    }
    juce::Rectangle<int> matrixTable(juce::Rectangle<int> body) const
    {
        body=body.reduced(8);body.removeFromTop(30);body.removeFromBottom(16);return body;
    }
    void layoutMatrix(juce::Rectangle<int> body)
    {
        auto head=body.reduced(8).removeFromTop(25);matrixClose.setBounds(head.removeFromRight(35).reduced(1));matrixSource.setBounds(head.removeFromRight(74).reduced(1));
        auto table=matrixTable(body);
        for(int d=0;d<4;++d)
        {
            auto row=table.removeFromTop(table.getHeight()/(4-d)).reduced(2,2);
            const int w=row.getWidth();row.removeFromLeft(w*16/100);
            matrixOwners[d].setBounds(row.removeFromLeft(w*12/100).reduced(2));
            matrixLow[d].setBounds(row.removeFromLeft(w*20/100).reduced(2));
            matrixHigh[d].setBounds(row.removeFromLeft(w*20/100).reduced(2));
            matrixCurves[d].setBounds(row.removeFromLeft(w*19/100).reduced(2));
        }
    }
    void drawMatrix(juce::Graphics& g,juce::Rectangle<int> body)
    {
        panel(g,body);auto header=body.reduced(8).removeFromTop(25);header.removeFromRight(109);
        g.setColour(juce::Colour(0xffb7a16e));g.setFont(14.0f);
        g.drawFittedText(tr("MATRICE DE MODULATION","MODULATION MATRIX")+" | M"+juce::String(matrixFocus+1),header,juce::Justification::centredLeft,1);
        auto table=matrixTable(body);const auto effective=p.performance.effectiveGlobals();
        for(int d=0;d<4;++d)
        {
            auto row=table.removeFromTop(table.getHeight()/(4-d)).reduced(2,2);const int w=row.getWidth();
            const int r=p.performance.routeAt(d),owner=PerformanceState::source(r);
            g.setColour(juce::Colour(owner==matrixFocus?0xff16414b:0xff0a131b));g.fillRoundedRectangle(row.toFloat(),4);
            auto title=row.removeFromLeft(w*16/100).reduced(4);
            g.setColour(juce::Colour(0xffeffcfd));g.setFont(11.0f);
            g.drawFittedText(destinationName(0,d+1),title.removeFromTop(title.getHeight()/2),juce::Justification::centredLeft,1);
            g.setColour(juce::Colour(0xff69e4e8));g.drawFittedText(juce::String(effective[d])+(d==0?" st":"%"),title,juce::Justification::centredLeft,1);
            row.removeFromLeft(w*12/100+w*20/100+w*20/100+w*19/100);auto graph=row.reduced(5,3);
            g.setColour(juce::Colour(0xff34414d));g.drawRect(graph);
            if(owner>=0&&graph.getWidth()>2&&graph.getHeight()>2)
            {
                const int lo=PerformanceState::minimum(r),hi=PerformanceState::maximum(r),c=PerformanceState::curve(r);
                auto point=[&](int v){const float f=PerformanceState::shaped(v,c)/127.0f;return juce::Point<float>(graph.getX()+graph.getWidth()*v/127.0f,graph.getBottom()-graph.getHeight()*(lo+(hi-lo)*f)/127.0f);};
                juce::Path path;path.startNewSubPath(point(0));for(int v=1;v<=127;++v)path.lineTo(point(v));
                g.setColour(juce::Colour(0xff32c5d5));g.strokePath(path,juce::PathStrokeType(1.2f));
                auto pnt=point(p.performance.values[owner].load());g.fillEllipse(pnt.x-2,pnt.y-2,4,4);
            }
        }
        g.setColour(juce::Colour(0xff81919f));g.setFont(10.0f);
        g.drawFittedText(tr(u8"SOURCE | MIN / MAX : 0-127 | COURBE | VALEUR MODUL\u00c9E","SOURCE | MIN / MAX: 0-127 | CURVE | MODULATED VALUE"),body.reduced(8).removeFromBottom(14),juce::Justification::centredLeft,1);
    }
    juce::Rectangle<int> homeMacroPanel(juce::Rectangle<int> body) const
    {
        auto right=body.removeFromRight(body.getWidth()*30/100);
        return right.removeFromTop(right.getHeight()*30/100);
    }
    juce::String destinationName(int i,int d,bool compact=false) const
    {
        if(d==0)return "CC "+juce::String(20+i);
        const char* fr[]={"", "TRANSPO.",u8"V\u00c9LOCIT\u00c9","GATE","SWING"};
        const char* en[]={"","TRANSPOSE","VELOCITY","GATE","SWING"};
        return d>=1&&d<=4?tr(fr[d],en[d]):juce::String("-");
    }
    juce::String curveName(int c) const
    {
        return c==1?tr("Exponentielle","Exponential"):c==2?tr("Logarithmique","Logarithmic"):tr(u8"Lin\u00e9aire","Linear");
    }
    void refreshMaps()
    {
        const auto effective=p.performance.effectiveGlobals();
        for(int i=0;i<4;++i)
        {
            juce::String info="CC "+juce::String(20+i);int count=0,last=0;
            for(int d=0;d<4;++d)
            {
                const int r=p.performance.routeAt(d);if(PerformanceState::source(r)!=i)continue;
                ++count;last=d+1;
                info+=" | "+destinationName(i,d+1)+": "+juce::String(effective[d])+(d==0?" st":"%")+" ["+juce::String(PerformanceState::minimum(r))+"/127 - "+juce::String(PerformanceState::maximum(r))+"/127, "+curveName(PerformanceState::curve(r))+"]";
            }
            auto& btn=mapButtons[(size_t)i];
            btn.setButtonText(count>1?juce::String(count)+tr(" DEST."," DEST."):destinationName(i,last,true));btn.setTooltip(info);
        }
    }
    void setMapping(int i,int d,int lo,int hi)
    {
        remember();p.performance.setMap(i,PerformanceState::makeMap(d,lo,hi));refreshMaps();preset.setSelectedId(0,juce::dontSendNotification);repaint();
    }
    void showMappingMenu(int i,juce::Component* anchor)
    {
        auto menu=macroMenu(i);menu.addSeparator();
        for(int d=0;d<4;++d)
        {
            const int r=p.performance.routeAt(d);const bool assigned=PerformanceState::source(r)==i;
            const int base=1000+d*512;
            juce::PopupMenu sub,low,high,curves;
            sub.addItem(base,tr("Assigner","Assign"),!assigned);
            sub.addItem(base+1,tr("Retirer","Remove"),assigned);
            sub.addItem(base+2,tr("Inverser la plage","Invert range"),assigned);
            for(int group=0;group<8;++group)
            {
                juce::PopupMenu l,h;
                for(int v=group*16;v<group*16+16;++v)
                {
                    const auto label=juce::String(v)+"/127 ("+juce::String(v*100.0/127,1)+"%)";
                    l.addItem(base+16+v,label,true,PerformanceState::minimum(r)==v);
                    h.addItem(base+144+v,label,true,PerformanceState::maximum(r)==v);
                }
                const auto groupLabel=juce::String(group*16)+" - "+juce::String(group*16+15);
                low.addSubMenu(groupLabel,l);high.addSubMenu(groupLabel,h);
            }
            for(int c=0;c<3;++c)curves.addItem(base+272+c,curveName(c),true,PerformanceState::curve(r)==c);
            sub.addSubMenu("Minimum",low,assigned);sub.addSubMenu("Maximum",high,assigned);
            sub.addSubMenu(tr("Courbe","Curve"),curves,assigned);
            menu.addSubMenu(destinationName(i,d+1),sub,true);
        }
        juce::Component::SafePointer<MotionEditor> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),[safe,i](int result){if(safe!=nullptr)safe->handleMapping(i,result);});
    }
    void handleMapping(int i,int result)
    {
        if(result<1000||result>=3048){handleMacroMenu(i,result);return;}
        const int d=(result-1000)/512,action=(result-1000)%512;
        const int r=p.performance.routeAt(d);
        if(action!=0&&PerformanceState::source(r)!=i)return;
        int lo=PerformanceState::minimum(r),hi=PerformanceState::maximum(r),c=PerformanceState::curve(r);
        if(action==0){lo=0;hi=127;c=0;}
        else if(action==2)std::swap(lo,hi);
        else if(action>=16&&action<144)lo=action-16;
        else if(action>=144&&action<272)hi=action-144;
        else if(action>=272&&action<=274)c=action-272;
        else if(action!=1)return;
        remember();
        if(action==1)p.performance.removeDestination(i,d);else p.performance.setDestination(i,d,lo,hi,c);
        refreshMaps();preset.setSelectedId(0,juce::dontSendNotification);repaint();
    }
    juce::Rectangle<int> homeGlobalPanel(juce::Rectangle<int> body) const
    {
        auto right=body.removeFromRight(body.getWidth()*30/100);
        right.removeFromTop(right.getHeight()*30/100);right.removeFromTop(4);
        return right.removeFromTop(right.getHeight()*49/100);
    }
    juce::Rectangle<int> homeTempoPanel(juce::Rectangle<int> body) const
    {
        auto right=body.removeFromRight(body.getWidth()*30/100);
        right.removeFromTop(right.getHeight()*30/100);right.removeFromTop(4);
        right.removeFromTop(right.getHeight()*49/100);right.removeFromTop(4);
        return right;
    }
    void refreshSync()
    {
        const auto settings=p.syncSettings();
        syncSource.setSelectedId(settings.internal?2:1,juce::dontSendNotification);
        const int hostSignature=p.transport.numerator.load()*10+p.transport.denominator.load();
        syncSignature.setSelectedId(!settings.internal&&!p.effectiveInternal.load()&&std::find(MotionSyncSettings::signatures.begin(),MotionSyncSettings::signatures.end(),hostSignature)!=MotionSyncSettings::signatures.end()?hostSignature:settings.signature,juce::dontSendNotification);
        syncGrid.setSelectedId(settings.division,juce::dontSendNotification);
        const int effective=p.transport.bpm100.load();
        if(!tempoDragging)tempo.setValue(settings.internal||effective<=0?settings.bpm100/100.0:effective/100.0,juce::dontSendNotification);
        tempo.setEnabled(settings.internal);tap.setEnabled(settings.internal);syncSignature.setEnabled(settings.internal);
    }
    juce::Rectangle<int> homeRollHeader(juce::Rectangle<int> body) const
    {
        body.removeFromRight(body.getWidth()*30/100);body.removeFromRight(4);
        body.removeFromBottom(body.getHeight()*30/100);body.removeFromBottom(4);
        return body.reduced(5).removeFromTop(23);
    }
    void drawTrace(juce::Graphics& g,juce::Rectangle<int> area,const MotionNoteTrace& trace,bool velocity,bool keyboardLabels)
    {
        if(area.getWidth()<20||area.getHeight()<20)return;
        juce::Graphics::ScopedSaveState save(g);g.reduceClipRegion(area);
        g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(area.toFloat(),3);
        auto vel=velocity?area.removeFromBottom(juce::jlimit(12,48,area.getHeight()/5)):juce::Rectangle<int>();
        const int bars=keyboardLabels?juce::jlimit(1,8,rollBars.getSelectedId()):4;
        const auto timing=MotionGrid::make(p.transport.bpm100.load(),p.transport.numerator.load(),p.transport.denominator.load(),bars,p.transport.barPhaseMs.load());
        const auto now=p.transport.elapsedMs.load(),window=(unsigned)juce::jlimit(1.0,600000000.0,timing.windowMs);
        auto spans=motionCollectSpans(trace,now,window);
        auto grid=area;int low=48,high=72;
        for(const auto& n:spans){low=juce::jmin(low,n.start.note);high=juce::jmax(high,n.start.note);}
        if(keyboardLabels)
        {
            const int range=juce::jlimit(12,128,rollRange.getSelectedId());
            const int last=trace.lastNote.load(),centre=last>=0?last:60;
            low=juce::jlimit(0,128-range,centre-range/2);high=low+range-1;
            auto keysArea=grid.removeFromLeft(30);keysArea.removeFromTop(13);
            const int rows=high-low+1;
            for(int i=0;i<rows;++i)
            {
                const int y=keysArea.getY()+i*keysArea.getHeight()/rows,yy=keysArea.getY()+(i+1)*keysArea.getHeight()/rows;
                const int pc=(high-i)%12;const bool black=pc==1||pc==3||pc==6||pc==8||pc==10;
                g.setColour(juce::Colour(black?0xff34414d:0xffaebdc9));g.fillRect(keysArea.getX(),y,keysArea.getWidth(),juce::jmax(1,yy-y-1));
                if(pc==0&&yy-y>=7){g.setColour(juce::Colour(0xff101821));g.setFont(8.0f);g.drawFittedText(noteName(high-i),keysArea.getX(),y,keysArea.getWidth(),yy-y,juce::Justification::centred,1);}
            }
            if(velocity)vel.removeFromLeft(30);
        }
        const int rows=high-low+1;
        auto ruler=keyboardLabels?grid.removeFromTop(13):juce::Rectangle<int>();
        for(int i=0;i<rows;++i)
        {
            const int y=grid.getY()+i*grid.getHeight()/rows,yy=grid.getY()+(i+1)*grid.getHeight()/rows;
            const int pc=(high-i)%12;
            g.setColour(juce::Colour((pc==1||pc==3||pc==6||pc==8||pc==10)?0xff101821:0xff0c131a));
            g.fillRect(grid.getX(),y,grid.getWidth(),juce::jmax(1,yy-y));
            if(keyboardLabels||i%6==0){g.setColour(juce::Colour(pc==0?0xff34414d:0xff202c38));g.drawHorizontalLine(y,(float)grid.getX(),(float)grid.getRight());}
        }
        auto xFor=[&](double age){return grid.getRight()-(int)std::round(age*grid.getWidth()/window);};
        const int division=keyboardLabels?juce::jmax(4,rollDivision.getSelectedId()):4;
        const double step=timing.quarterMs*4/division;
        if(step>0)
        {
            double phase=std::fmod(timing.phaseMs,step);
            for(int i=0;i<4096&&phase+i*step<=window;++i)
            {
                const int x=xFor(phase+i*step);
                g.setColour(juce::Colour(0xff202c38));g.drawVerticalLine(x,(float)grid.getY(),(float)grid.getBottom());
            }
        }
        for(int i=0;i<=bars+1;++i)
        {
            const double age=timing.phaseMs+i*timing.barMs;if(age>window)break;
            const int x=xFor(age);
            g.setColour(juce::Colour(0xff52616d));g.drawVerticalLine(x,(float)grid.getY(),(float)grid.getBottom());
            if(keyboardLabels)
            {
                g.setColour(juce::Colour(0xffb7a16e));g.setFont(9.0f);
                const int bar=p.transport.bar.load();
                const auto label=timing.hostPhase&&bar>=1&&bar-i>=1?juce::String(bar-i):juce::String("|");
                g.drawFittedText(label,ruler.withX(x+2).withWidth(32).getIntersection(ruler),juce::Justification::centredLeft,1);
            }
        }
        const unsigned colours[]={0xff32c5d5,0xff48d2a4,0xff7897df,0xffad86e5,0xffdca953,0xffdf789f};
        for(const auto& n:spans)
        {
            const auto& e=n.start;if(e.note<low||e.note>high)continue;
            const auto age=now-e.tick,endAge=now-n.end;
            const int x=juce::jlimit(grid.getX(),grid.getRight()-1,xFor(juce::jmin(age,window)));
            const int end=juce::jlimit(x+1,grid.getRight(),xFor(juce::jmin(endAge,window)));
            const int y=grid.getY()+(high-e.note)*grid.getHeight()/rows;
            const auto c=juce::Colour(colours[(e.channel-1)%6]);g.setColour(c);
            const int h=juce::jmax(1,grid.getHeight()/rows-1);
            auto block=juce::Rectangle<float>((float)x,(float)y,(float)(end-x),(float)h);
            g.fillRoundedRectangle(block,1.5f);
            if(block.getWidth()>4&&block.getHeight()>3){g.setColour(c.brighter(.22f));g.drawHorizontalLine(y,(float)x+1,(float)end-1);}
            if(n.held){g.setColour(juce::Colours::white.withAlpha(.65f));g.drawRoundedRectangle(block,1.5f,.7f);}
            if(velocity&&!vel.isEmpty()&&age<=window)
            {
                const int vh=juce::jmax(1,vel.getHeight()*e.velocity/127);
                g.setColour(c);g.fillRect(juce::jlimit(vel.getX(),vel.getRight()-2,x),vel.getBottom()-vh,2,vh);
            }
        }
        g.setColour(juce::Colour(0xff32c5d5));g.drawVerticalLine(grid.getRight()-1,(float)grid.getY(),(float)grid.getBottom());
    }
    void drawMonitorPanel(juce::Graphics& g,juce::Rectangle<int> r,const MotionNoteTrace& trace,bool input)
    {
        panel(g,r);r=r.reduced(5);
        homeTitle(g,r.removeFromTop(19),input?tr(u8"ENTR\u00c9E MIDI","MIDI INPUT"):tr("SORTIE MIDI","MIDI OUTPUT"),juce::String((juce::int64)(input?p.monitor.inputEvents.load():p.monitor.outputEvents.load()))+" EVT");
        auto stats=r.removeFromLeft(r.getWidth()*35/100).reduced(3,0);
        g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(stats.toFloat(),3);stats=stats.reduced(3,1);
        const int line=juce::jmax(1,stats.getHeight()/4);
        g.setColour(juce::Colour(0xff69e4e8));g.setFont(14.0f);
        auto notes=stats.removeFromTop(line);auto note=notes.removeFromLeft(notes.getWidth()*52/100);
        g.drawFittedText(noteName(trace.lastNote.load()),note,juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xffb7a16e));g.setFont(10.0f);g.drawFittedText("VEL "+juce::String(trace.lastVelocity.load()),notes,juce::Justification::centredRight,1);
        g.setColour(juce::Colour(0xffaebdc9));g.setFont(10.0f);
        g.drawFittedText(tr("DERN. NOTE","LAST NOTE"),stats.removeFromTop(line),juce::Justification::centredLeft,1);
        g.drawFittedText("CH "+juce::String(trace.lastChannel.load()),stats.removeFromTop(line),juce::Justification::centredLeft,1);
        auto meter=stats.reduced(1,2);g.setColour(juce::Colour(0xff34414d));g.fillRoundedRectangle(meter.toFloat(),2);
        g.setColour(juce::Colour(input?0xff32c5d5:0xff48d2a4));g.fillRoundedRectangle(meter.withWidth(meter.getWidth()*juce::jlimit(0,127,trace.lastVelocity.load())/127).toFloat(),2);
        auto mini=r.reduced(2);drawTrace(g,mini,trace,false,false);
        g.setColour(juce::Colour(input?0xff32c5d5:0xff48d2a4));g.drawRoundedRectangle(mini.toFloat(),2,0.6f);
    }
    void drawHome(juce::Graphics& g,juce::Rectangle<int> r)
    {
        auto right=r.removeFromRight(r.getWidth()*30/100);r.removeFromRight(4);
        auto monitors=r.removeFromBottom(r.getHeight()*30/100);r.removeFromBottom(4);
        panel(g,r);auto roll=r.reduced(5);
        auto heading=roll.removeFromTop(23);heading.removeFromRight(210);
        const auto timing=MotionGrid::make(p.transport.bpm100.load(),p.transport.numerator.load(),p.transport.denominator.load(),rollBars.getSelectedId(),p.transport.barPhaseMs.load());
        homeTitle(g,heading,"PIANO ROLL MIDI",p.effectiveInternal.load()?tr("GRILLE INT.","INTERNAL GRID"):timing.hostPhase?tr(u8"GRILLE H\u00d4TE","HOST GRID"):tr("TEMPO HOTE","HOST TEMPO"));
        drawTrace(g,roll,p.outputTrace,true,true);
        auto input=monitors.removeFromLeft((monitors.getWidth()-4)/2);monitors.removeFromLeft(4);
        drawMonitorPanel(g,input,p.inputTrace,true);drawMonitorPanel(g,monitors,p.outputTrace,false);
        auto macro=right.removeFromTop(right.getHeight()*30/100);right.removeFromTop(4);
        panel(g,macro);macro=macro.reduced(5);
        homeTitle(g,macro.removeFromTop(19),tr("MACROS DE PERFORMANCE","PERFORMANCE MACROS"),tr("DESTINATIONS","DESTINATIONS"));
        const char* fr[]={u8"\u00c9NERGIE",u8"DENSIT\u00c9","LARGEUR","MORPH"};const char* en[]={"ENERGY","DENSITY","SPREAD","MORPH"};
        for(int row=0;row<2;++row)
        {
            auto strip=macro.removeFromTop(row==0?macro.getHeight()/2:macro.getHeight());
            for(int col=0;col<2;++col)
            {
                const int i=row*2+col;auto cell=strip.removeFromLeft(col==0?strip.getWidth()/2:strip.getWidth()).reduced(1,0);
                cell.removeFromLeft(juce::jmin(cell.getHeight(),cell.getWidth()/3));
                auto header=cell.removeFromTop(10);g.setColour(juce::Colour(0xffaebdc9));g.setFont(9.0f);
                g.drawFittedText(tr(fr[i],en[i])+" "+juce::String((p.performance.values[i].load()*100+63)/127)+"%",header,juce::Justification::centredLeft,1);
            }
        }
        auto global=right.removeFromTop(right.getHeight()*49/100);right.removeFromTop(4);
        panel(g,global);global=global.reduced(5);
        homeTitle(g,global.removeFromTop(19),tr("PERFORMANCE GLOBALE","GLOBAL PERFORMANCE"),p.performance.bypass.load()?"BYPASS":"");
        auto labels=global.removeFromBottom(24);
        const char* gf[]={"TRANSPO.",u8"V\u00c9LOCIT\u00c9","GATE","SWING"};const char* ge[]={"TRANSPOSE","VELOCITY","GATE","SWING"};
        for(int i=0;i<4;++i)
        {
            auto cell=labels.removeFromLeft(labels.getWidth()/(4-i)).reduced(1,0);
            g.setColour(juce::Colour(0xffaebdc9));g.setFont(9.0f);g.drawFittedText(tr(gf[i],ge[i]),cell.removeFromTop(11),juce::Justification::centred,1);
            g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(cell.toFloat(),2);
            g.setColour(juce::Colour(0xff69e4e8));g.setFont(10.0f);
            g.drawFittedText(juce::String(p.performance.effectiveGlobals()[i])+(i==0?" st":"%"),cell,juce::Justification::centred,1);
        }
        panel(g,right);right=right.reduced(5);
        const bool internal=p.internalSync.load(),fallback=!internal&&p.effectiveInternal.load();
        homeTitle(g,right.removeFromTop(17),"TEMPO & SYNC",fallback?tr("REPLI INT.","INT. FALLBACK"):internal?tr("INTERNE","INTERNAL"):tr(u8"H\u00d4TE","HOST"));
        auto status=right.removeFromBottom(13);
        const int n=p.transport.numerator.load(),d=p.transport.denominator.load();
        auto number=[](int v){return v>=0?juce::String(v):juce::String("-");};
        g.setColour(juce::Colour(0xffaebdc9));g.setFont(9.0f);
        g.drawFittedText((n>0&&d>0?juce::String(n)+"/"+juce::String(d):"-/-")+" | "+(p.transport.playing.load()?tr("LECTURE","PLAY"):tr(u8"ARR\u00caT","STOP"))+" | "+number(p.transport.bar.load())+":"+number(p.transport.beat.load())+":"+number(p.transport.tick.load()),status,juce::Justification::centred,1);

    }
    juce::String tr(const char* fr, const char* en) const
    { return juce::String::fromUTF8(p.french.load() ? fr : en); }
    juce::String tabName(int i) const
    {
        static constexpr const char* fr[] = {"ACCUEIL", u8"ARP\u00c9GIATEUR", u8"S\u00c9QUENCEUR", "ACCORDS", "GAMMES", "HUMANISATION", "MODULATION MIDI"};
        static constexpr const char* en[] = {"MAIN","ARPEGGIATOR","STEP SEQUENCER","CHORD ENGINE","SCALE ENGINE","HUMANIZER","MIDI MODULATION"};
        return tr(fr[i], en[i]);
    }
    void refreshLanguage()
    {
        displayedFrench = p.french.load();refreshMaps();refreshArp();refreshSeq();refreshChord();refreshAux();
        for(auto& c:matrixCurves)for(int i=0;i<3;++i)c.changeItemText(i+1,curveName(i));
        syncSource.changeItemText(1,tr(u8"H\u00f4te","Host"));syncSource.changeItemText(2,tr("Interne","Internal"));
        syncSource.setTooltip(tr("Source du tempo","Tempo source"));syncSignature.setTooltip(tr("Signature interne","Internal time signature"));syncGrid.setTooltip(tr("Division du Gate et du Swing","Gate and swing division"));
        tempo.setTooltip(tr("Tempo interne (BPM)","Internal tempo (BPM)"));tap.setTooltip(tr("Taper le tempo interne","Tap internal tempo"));refreshSync();
        rollDivision.setTooltip(tr("Division rythmique de la grille","Grid division"));
        const int selectedBars=rollBars.getSelectedId();
        for(int b:{1,2,4,8})rollBars.changeItemText(b,juce::String(b)+(displayedFrench?" M":" B"));
        rollBars.setSelectedId(0,juce::dontSendNotification);rollBars.setSelectedId(selectedBars>0?selectedBars:4,juce::dontSendNotification);
        rollBars.setTooltip(tr("Zoom horizontal : mesures","Horizontal zoom: bars"));
        rollRange.setTooltip(tr("Zoom vertical : notes visibles","Vertical zoom: visible notes"));
        browser.setLanguage(displayedFrench);
        headerSave.setButtonText(tr("SAUV.","SAVE"));
        headerSave.setTooltip(tr(u8"Enregistrer un pr\u00e9r\u00e9glage utilisateur","Save a user preset"));
        headerFavorite.setButtonText(juce::String::fromUTF8(u8"\u2605"));
        headerFavorite.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xff675333));
        headerFavorite.setTooltip(tr("Ajouter / retirer le favori","Toggle favorite"));
        browserButton.setButtonText("LIB");browserButton.setTooltip(tr(u8"Biblioth\u00e8que de presets","Preset library"));
        panic.setButtonText(tr("PANIQUE","PANIC"));
        learn.setButtonText("MIDI LEARN");
        clearLearn.setButtonText(tr("EFF.","CLR"));
        clearLearn.setTooltip(tr("Effacer les assignations MIDI","Clear MIDI assignments"));
        bypass.setButtonText("BYPASS");
        prev.setButtonText("<"); next.setButtonText(">");
        prev.setTooltip(tr(u8"Pr\u00e9r\u00e9glage pr\u00e9c\u00e9dent","Previous preset"));
        next.setTooltip(tr(u8"Pr\u00e9r\u00e9glage suivant","Next preset"));
        undo.setButtonText(juce::String::fromUTF8(u8"\u21b6"));
        redo.setButtonText(juce::String::fromUTF8(u8"\u21b7"));
        undo.setTooltip(tr("Annuler la modification","Undo change"));
        redo.setTooltip(tr(u8"R\u00e9tablir","Redo"));
        compareA.setButtonText("A"); compareB.setButtonText("B");
        preset.setTextWhenNothingSelected(tr(u8"Personnalis\u00e9","Custom"));
        language.setSelectedId(displayedFrench ? 1 : 2, juce::dontSendNotification);
        for (int i=0;i<7;++i) tabs[(size_t)i].setButtonText(tabName(i));
        repaint();
    }
    using Values=PerformanceState::Values;
    using Snapshot=MotionSnapshot;
    Snapshot snapshot() const {Snapshot v;v.outputFeel=p.outputFeelWord.load();v.values=p.performance.snapshot();v.globals=p.performance.globals();for(int i=0;i<4;++i){v.routes[i]=p.performance.routes[i].load();v.globalRoutes[i]=p.performance.globalRoutes[i].load();}v.channel=p.channel.load();v.bypass=p.performance.bypass.load();v.sync=p.syncSettings();v.maps=p.performance.mappingSnapshot();v.matrix=p.performance.matrixSnapshot();p.readArpConfiguration(v.arp,v.arpBank);p.readSeqConfiguration(v.seq,v.seqBank);v.chord=p.chordSettings();return v;}
    void apply(Snapshot v){v.sanitize();p.outputFeelWord.store(v.outputFeel);refreshAux();p.setChord(v.chord);p.setArpConfiguration(v.arp,v.arpBank);p.setSeqConfiguration(v.seq,v.seqBank);seqNameSlot=-1;refreshSeq();refreshArp();p.setSync(v.sync);refreshSync();p.performance.learnTarget.store(-1);learn.setToggleState(false,juce::dontSendNotification);if(p.channel.exchange(v.channel)!=v.channel){p.keys.reset();p.panicRequested.store(true);p.performance.dirty.fetch_or(15u);}p.performance.setBypass(v.bypass);for(int i=0;i<4;++i)p.performance.routes[i].store(v.routes[i]);p.performance.apply(v.values);for(int i=0;i<4;++i){p.performance.setGlobal(i,v.globals[i]);p.performance.globalRoutes[i].store(v.globalRoutes[i]);}p.performance.applyMaps(v.maps);p.performance.applyMatrix(v.matrix);refreshMaps();}
    juce::PopupMenu macroMenu(int i)
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel(&motionLook);
        if(i<0||i>=8)return menu;
        menu.addItem(1,tr(u8"Apprendre / r\u00e9assigner CC","Learn / reassign CC"),!p.performance.bypass.load());
        menu.addItem(2,tr("Effacer cette assignation","Clear this assignment"),p.performance.routeFor(i).load()>=0);
        menu.addItem(3,tr("Annuler l'apprentissage","Cancel learning"),p.performance.learnTarget.load()>=0||learn.getToggleState());
        return menu;
    }
    void handleMacroMenu(int i,int result)
    {
        if(i<0||i>=8)return;
        if(result==1&&!p.performance.bypass.load())
        {
            remember();learn.setToggleState(true,juce::dontSendNotification);
            seenLearn=p.performance.learnSerial.load();p.armMacroLearn(i);
        }
        else if(result==2&&p.performance.routeFor(i).load()>=0)
        {
            remember();p.performance.routeFor(i).store(-1);p.performance.learnTarget.store(-1);
            learn.setToggleState(false,juce::dontSendNotification);
        }
        else if(result==3)
        {
            p.performance.learnTarget.store(-1);
            learn.setToggleState(false,juce::dontSendNotification);
        }
        repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if(!e.mods.isPopupMenu())return;
        for(int i=0;i<4;++i)if(e.originalComponent==&macros[(size_t)i]){showMappingMenu(i,&macros[(size_t)i]);return;}
        for(int i=0;i<4;++i)if(e.originalComponent==&centralMacros[(size_t)i]){showMappingMenu(i,&centralMacros[(size_t)i]);return;}
        for(int i=0;i<8;++i)if(e.originalComponent==(i<4?&macros[(size_t)i]:&globalKnobs[(size_t)i-4]))
        {
            auto menu=macroMenu(i);
            juce::Component::SafePointer<MotionEditor> safe(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(i<4?&macros[(size_t)i]:&globalKnobs[(size_t)i-4]),[safe,i](int result){if(safe!=nullptr)safe->handleMacroMenu(i,result);});
            break;
        }
    }
    void remember()
    {
        const auto v=snapshot();
        if(undoHistory.empty()||undoHistory.back()!=v) undoHistory.push_back(v);
        if(undoHistory.size()>64) undoHistory.erase(undoHistory.begin());
        redoHistory.clear();
    }
    void historyStep(std::vector<Snapshot>& from,std::vector<Snapshot>& to)
    {
        if(from.empty()) return;
        to.push_back(snapshot());
        if(to.size()>64) to.erase(to.begin());
        apply(from.back());from.pop_back();
        preset.setSelectedId(0,juce::dontSendNotification);
    }
    void rebuildPresetMenu()
    {
        preset.clear(juce::dontSendNotification);
        int selected=0;
        for(int i=0;i<browser.count();++i)
        {
            preset.addItem(browser.presetName(i),i+1);
            if(browser.presetId(i)==selectedPresetId&&browser.presetState(i)==snapshot())selected=i+1;
        }
        preset.setSelectedId(selected,juce::dontSendNotification);
    }
    void selectPreset(int id)
    {
        if(id<1||id>browser.count())return;
        remember();apply(browser.presetState(id-1));
        selectedPresetId=browser.presetId(id-1);favoriteError=false;
        preset.setSelectedId(id,juce::dontSendNotification);
        preset.setTooltip(browser.presetName(id-1));
    }
    void switchBank(bool useB)
    {
        if(useB==bankBActive) return;
        remember();
        (bankBActive?bankB:bankA)=snapshot();
        apply(useB?bankB:bankA);
        bankBActive=useB;
        compareA.setToggleState(!useB,juce::dontSendNotification);
        compareB.setToggleState(useB,juce::dontSendNotification);
        preset.setSelectedId(0,juce::dontSendNotification);
    }
    void applyScale()
    {
        const auto factor=p.uiScale.load()/100.0;
        int w=(int)(1200*factor),h=(int)(750*factor);
        if(auto* d=juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const double fit=std::min(1.0,std::min(d->userArea.getWidth()/(double)w,(d->userArea.getHeight()-50)/(double)h));
            w=juce::jmax(850,(int)(w*fit));h=juce::jmax(530,(int)(h*fit));
        }
        setSize(w,h);
    }
    int wheelAreaWidth() const {return juce::jlimit(66,104,getWidth()*7/100);}
    bool compactHeader() const {return getWidth()<1400;}
    int headerHeight() const {return compactHeader()?juce::jlimit(80,90,getHeight()*80/750):juce::jlimit(70,90,getHeight()*60/750);}
    int navHeight() const {return juce::jlimit(42,63,getHeight()*42/750);}
    int footerHeight() const {return juce::jlimit(128,192,getHeight()*128/750);}
    juce::Rectangle<int> headerBounds() const { return getLocalBounds().reduced(12).removeFromTop(headerHeight()); }
    juce::Rectangle<int> footerBounds() const { return getLocalBounds().reduced(12).removeFromBottom(footerHeight()); }
    void timerCallback() override
    {
        if (displayedFrench != p.french.load()) refreshLanguage();
        refreshSync();refreshArp();refreshSeq();refreshChord();refreshAux();if(matrixOpen||active==6)refreshMatrix();
        if(scale.getSelectedId()!=p.uiScale.load())
        {scale.setSelectedId(p.uiScale.load(),juce::dontSendNotification);applyScale();}
        bypass.setToggleState(p.performance.bypass.load(),juce::dontSendNotification);
        if(p.performance.bypass.load()) learn.setToggleState(false,juce::dontSendNotification);
        const unsigned serial=p.performance.learnSerial.load();
        if(learn.getToggleState()&&serial!=seenLearn)learn.setToggleState(false,juce::dontSendNotification);
        seenLearn=serial;
        const auto in=p.monitor.inputEvents.load(),out=p.monitor.outputEvents.load();
        inputHold=in!=lastIn?juce::jlimit(1,4,(int)juce::jmin<std::uint64_t>(4,in-lastIn)):juce::jmax(0,inputHold-1);
        outputHold=out!=lastOut?juce::jlimit(1,4,(int)juce::jmin<std::uint64_t>(4,out-lastOut)):juce::jmax(0,outputHold-1);
        lastIn=in;lastOut=out;
        undo.setEnabled(!undoHistory.empty());redo.setEnabled(!redoHistory.empty());
        const int chosen=preset.getSelectedId();
        if(chosen>0&&browser.presetState(chosen-1)!=snapshot())preset.setSelectedId(0,juce::dontSendNotification);
        const int index=preset.getSelectedId()-1;
        preset.setTooltip(index>=0?browser.presetName(index):tr(u8"Pr\u00e9r\u00e9glage personnalis\u00e9","Custom preset"));
        headerFavorite.setEnabled(index>=0&&index<browser.count());
        headerFavorite.setToggleState(browser.isFavorite(index),juce::dontSendNotification);
        for(int i=0;i<4;++i)
        {
            auto& m=macros[(size_t)i];
            if(!macroDragging){m.setValue(p.performance.values[i].load(),juce::dontSendNotification);centralMacros[(size_t)i].setValue(m.getValue(),juce::dontSendNotification);}
            const int route=p.performance.routes[i].load();
            const auto cc="CC "+juce::String(PerformanceState::outputCC[i]);
            m.setTooltip(route<0?cc:cc+" | IN CH "+juce::String(route/128+1)+" CC "+juce::String(route%128));centralMacros[(size_t)i].setTooltip(m.getTooltip());
            m.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(p.performance.learnTarget.load()==i?0xffdbac55:route>=0?0xff48d2a4:0xff32c5d5));
            centralMacros[(size_t)i].setColour(juce::Slider::rotarySliderFillColourId,m.findColour(juce::Slider::rotarySliderFillColourId));
        }
        refreshMaps();
        for(int i=0;i<4;++i)
        {
            auto& m=globalKnobs[(size_t)i];
            const int owner=p.performance.owner(i);m.setEnabled(owner<0);
            if(!globalDragging)m.setValue(p.performance.effectiveGlobals()[i],juce::dontSendNotification);
            const int route=p.performance.globalRoutes[i].load();
            const char* fr[]={"Transposition",u8"V\u00e9locit\u00e9",u8"Gate (dur\u00e9e maximale)","Swing"};
            const char* en[]={"Transpose","Velocity","Gate (maximum duration)","Swing"};
            m.setTooltip(tr(fr[i],en[i])+(owner>=0?tr(" | Macro "," | Macro ")+juce::String(owner+1):juce::String())+(route<0?juce::String():" | IN CH "+juce::String(route/128+1)+" CC "+juce::String(route%128)));
            m.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(p.performance.learnTarget.load()==i+4?0xffdbac55:route>=0?0xff48d2a4:0xff32c5d5));
        }
        if (channelBox.getSelectedId() != p.channel.load())
        {
            channelBox.setSelectedId(p.channel.load(),juce::dontSendNotification);
            keyboard.setMidiChannel(p.channel.load());
        }
        repaint();
    }
    static void panel(juce::Graphics& g,juce::Rectangle<int> r){
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff202c38),0,(float)r.getY(),juce::Colour(0xff101821),0,(float)r.getBottom(),false));g.fillRoundedRectangle(r.toFloat(),6);
        g.setColour(juce::Colour(0xff34414d));g.drawRoundedRectangle(r.toFloat().reduced(0.5f),6,1);
    }
    MotionLook motionLook;
    juce::TooltipWindow tooltips{this,600};
    MotionProcessor& p; int active=0;
    std::array<juce::TextButton,7> tabs;
    MotionKeyboard keyboard;
    juce::Slider pitchWheel, modWheel;
    juce::ComboBox channelBox, language, preset, scale,rollDivision,rollBars,rollRange;
    juce::ComboBox syncSource,syncSignature,syncGrid;
    juce::Slider tempo;
    juce::TextButton tap;
    MotionTap tapHistory;
    bool tempoDragging=false;
    juce::TextButton panic, learn, prev, next, undo, redo, compareA, compareB, bypass, clearLearn;
    Snapshot bankA{},bankB{};
    std::vector<Snapshot> undoHistory,redoHistory;
    MotionPresetBrowser browser;
    juce::TextButton browserButton,headerSave,headerFavorite;
    bool favoriteError=false;
    unsigned seenLearn=0;
    juce::String selectedPresetId;
    bool bankBActive=false,macroDragging=false,learningDrag=false,armedLast=false;
    std::uint32_t lastIn=0,lastOut=0;
    int inputHold=0,outputHold=0;
    std::array<juce::Slider,4> macros,globalKnobs,centralMacros;
    std::array<juce::TextButton,4> mapButtons;
    std::array<juce::TextButton,16> chordCards;juce::TextButton chordOn,chordPlay,chordHumanize,chordVoiceLead,chordStrum,chordCaptureButton,chordExportButton,chordLearnButton;std::unique_ptr<juce::FileChooser> captureChooser;bool captureChooserOpen=false;juce::ComboBox chordDuration,chordRoute,chordPreset,chordStrumSpeed,chordStrumDirection,chordLearnParam,chordHumanizeDepth,chordStrumGate;juce::ComboBox chordType,chordInv,chordVoice,chordProgression,chordTonic,chordMode;
    juce::TextButton seqOn;std::array<juce::TextButton,16> seqSlots;juce::TextButton seqPrev,seqNext,seqReset;juce::TextEditor seqName;int seqNameSlot=-1;std::array<juce::TextButton,8> seqTools;juce::Slider seqRandomAmount;bool seqRandomDragging=false,seqClipboardValid=false;MotionSeqSettings seqClipboard;std::uint32_t seqRandomSeed=0xa7c419d3u;std::array<juce::TextButton,4> seqRates,seqDirections,seqLengths;std::array<std::array<MotionSeqCell,16>,6> seqCells;std::array<juce::Slider,4> seqFeelKnobs;bool seqFeelDragging=false;
    juce::TextButton arpOn;std::array<juce::TextButton,12> arpRates;std::array<juce::TextButton,8> arpOctaves;std::array<MotionArpModeButton,9> arpModes;std::array<juce::TextButton,3> arpFlags;std::array<juce::Slider,6> arpDynamics;std::array<juce::TextButton,16> arpSlots;std::array<juce::TextButton,4> arpLengths;std::array<MotionArpStepButton,32> arpSteps;juce::TextButton arpEditClose,arpEditAccent,arpEditMenu;juce::TextEditor arpName;std::array<juce::Slider,3> arpStepSliders;bool arpEditOpen=false,arpStepDragging=false;int arpEditStep=0,arpNameSlot=-1;bool arpDragging=false;
    juce::ComboBox scaleTonic,scaleType;juce::Slider humanAmount;bool humanDragging=false;
    juce::TextButton matrixClose;juce::ComboBox matrixSource;
    std::array<juce::ComboBox,4> matrixOwners,matrixCurves;
    std::array<juce::Slider,4> matrixLow,matrixHigh;
    bool matrixOpen=false,matrixDragging=false;int matrixFocus=0;
    bool globalDragging=false,globalLearning=false;
    bool displayedFrench = true;
};
juce::AudioProcessorEditor* MotionProcessor::createEditor(){ return new MotionEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MotionProcessor();}
