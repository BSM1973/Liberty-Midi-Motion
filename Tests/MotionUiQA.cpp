#include "../Source/Plugin.cpp"
#include <iostream>
#include <memory>
#include <thread>
#include <bitset>
int main(int argc,char** argv)
{
    std::cerr<<"[NativeGeometry] start / GUI initialization"<<std::endl;
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc!=2)return 1;
    auto dir=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[1]));
    if(!dir.createDirectory().wasOk())return 2;
    // Regression guards: reject transparent/solid images and blank menu rows.
    juce::Image blank(juce::Image::ARGB,240,98,true,juce::SoftwareImageType{});
    if(motionHasVisibleContent(blank)||motionMenuHasText(blank,3))return 19;
    {juce::Graphics g(blank);g.fillAll(juce::Colour(0xff101821));}
    if(motionHasVisibleContent(blank)||motionMenuHasText(blank,3))return 20;
    {juce::Graphics g(blank);g.setColour(juce::Colours::white);g.fillRect(30,10,40,8);}
    if(!motionHasVisibleContent(blank)||motionMenuHasText(blank,3))return 21;
    std::cerr<<"[NativeGeometry] processor regression"<<std::endl;
    auto processorStorage=std::make_unique<MotionProcessor>();auto& processor=*processorStorage;
    // Exercise the real plugin processor (not only the helper state).
    juce::AudioBuffer<float> audio(1,128);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),17);
    processor.performance.set(0,99);
    processor.processBlock(audio,midi);
    bool note=false,cc=false;
    for(const auto event:midi)
    {
        auto m=event.getMessage();
        note|=m.isNoteOn()&&m.getNoteNumber()==60&&event.samplePosition==17;
        cc|=m.isController()&&m.getControllerNumber()==20&&m.getControllerValue()==99&&m.getChannel()==1;
    }
    if(!note||!cc)return 7;
    MotionNoteTrace::Event e;
    if(processor.inputTrace.count.load()!=1||processor.outputTrace.count.load()!=1||!processor.inputTrace.read(0,e)||e.note!=60||!e.on||e.channel!=2||e.velocity!=100)return 25;
    midi.clear();processor.performance.learnTarget.store(1);
    midi.addEvent(juce::MidiMessage::controllerEvent(4,74,77),32);
    processor.processBlock(audio,midi);
    if(processor.performance.routes[1].load()!=458||processor.performance.values[1].load()!=77)return 8;
    midi.clear();processor.keys.noteOn(1,65,0.8f);processor.processBlock(audio,midi);
    bool key=false;for(const auto event:midi)key|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==65;
    if(!key)return 9;
    midi.clear();processor.panicRequested.store(true);processor.processBlock(audio,midi);
    int panic=0;for(const auto event:midi)if(event.getMessage().isAllNotesOff()||event.getMessage().isAllSoundOff())++panic;
    if(panic!=32)return 10;
    juce::MemoryBlock state;processor.getStateInformation(state);auto restoredStorage=std::make_unique<MotionProcessor>();auto& restored=*restoredStorage;restored.setStateInformation(state.getData(),(int)state.getSize());
    if(restored.performance.values[1].load()!=77||restored.performance.routes[1].load()!=458)return 11;
    // Check release and generated performance CCs, including bypass.
    midi.clear();midi.addEvent(juce::MidiMessage::noteOff(2,60),37);
    processor.pitch.store(10000);processor.pitchDirty.store(true);
    processor.modulation.store(85);processor.modDirty.store(true);
    processor.performance.setBypass(true);processor.performance.set(2,111);
    processor.processBlock(audio,midi);
    bool release=false,bend=false,mod=false,macro=false;
    for(const auto event:midi)
    {
        auto m=event.getMessage();
        release|=m.isNoteOff()&&m.getNoteNumber()==60&&event.samplePosition==37;
        bend|=m.isPitchWheel()&&m.getPitchWheelValue()==10000;
        mod|=m.isController()&&m.getControllerNumber()==1&&m.getControllerValue()==85;
        macro|=m.isController()&&m.getControllerNumber()>=20&&m.getControllerNumber()<=23;
    }
    if(!release||!bend||!mod||macro)return 12;
    if(!processor.inputTrace.read(1,e)||e.on||e.note!=60||e.channel!=2)return 26;
    midi.clear();processor.performance.setBypass(false);processor.processBlock(audio,midi);
    int macros=0;for(const auto event:midi){auto m=event.getMessage();if(m.isController()&&m.getControllerNumber()>=20&&m.getControllerNumber()<=23)++macros;}
    if(macros!=4)return 13;
    // Real processor note timing and emergency channel termination.
    std::cerr<<"[NativeGeometry] note timing"<<std::endl;
    auto durationStorage=std::make_unique<MotionProcessor>();auto& duration=*durationStorage;duration.prepareToPlay(48000,4800);
    juce::AudioBuffer<float> block(1,4800);juce::MidiBuffer notes;
    notes.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),480);
    duration.processBlock(block,notes);notes.clear();
    notes.addEvent(juce::MidiMessage::noteOff(2,60),960);
    duration.processBlock(block,notes);
    auto spans=motionCollectSpans(duration.outputTrace,200,8000);
    if(spans.size()!=1||spans[0].held||spans[0].start.tick!=10||spans[0].end!=120)return 28;
    notes.clear();notes.addEvent(juce::MidiMessage::noteOn(3,62,(juce::uint8)88),0);duration.processBlock(block,notes);
    notes.clear();duration.panicRequested.store(true);duration.processBlock(block,notes);
    spans=motionCollectSpans(duration.outputTrace,400,8000);
    if(spans.size()!=2||spans[1].held||spans[1].end!=399)return 29;
    auto pairStorage=std::make_unique<MotionNoteTrace>();auto& pair=*pairStorage;
    pair.push(0,60,90,1,true);pair.push(10,60,80,2,true);pair.push(20,60,70,1,true);
    pair.push(30,60,0,1,false);pair.push(40,0,0,2,false,true);
    spans=motionCollectSpans(pair,50,100);
    if(spans.size()!=3||spans[0].end!=30||spans[0].held||spans[1].end!=40||spans[1].held||!spans[2].held)return 30;
    auto grid=MotionGrid::make(12000,4,4,4,250);
    if(grid.windowMs!=8000||grid.phaseMs!=250||!grid.hostPhase)return 31;
    grid=MotionGrid::make(12000,6,8,2,0);
    if(grid.windowMs!=3000||!grid.hostTempo)return 32;
    auto wrapStorage=std::make_unique<MotionNoteTrace>();auto& wrap=*wrapStorage;
    for(unsigned i=0;i<600;++i)wrap.push(i,60,90,1,true);
    if(wrap.read(0,e)||!wrap.read(599,e)||e.tick!=599||e.note!=60)return 27;
    // Real global processor: transpose/velocity, parameter changes during held notes,
    // gate deadline across blocks, swing delay and panic cancellation.
    std::cerr<<"[NativeGeometry] global transformations"<<std::endl;
    auto gpStorage=std::make_unique<MotionProcessor>();auto& gp=*gpStorage;gp.prepareToPlay(48000,4800);
    juce::AudioBuffer<float> gb(1,4800);juce::MidiBuffer gm;
    gp.performance.setGlobal(0,12);gp.performance.setGlobal(1,50);
    gm.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),100);gp.processBlock(gb,gm);
    bool transformed=false;for(auto event:gm){auto m=event.getMessage();transformed|=m.isNoteOn()&&m.getNoteNumber()==72&&m.getVelocity()==50&&event.samplePosition==100;}
    if(!transformed)return 33;
    gp.performance.setGlobal(0,-12);gp.performance.setBypass(true);gm.clear();gm.addEvent(juce::MidiMessage::noteOff(2,60),20);gp.processBlock(gb,gm);
    bool retained=false;for(auto event:gm){auto m=event.getMessage();retained|=m.isNoteOff()&&m.getNoteNumber()==72&&event.samplePosition==20;}
    if(!retained)return 34;
    auto gateStorage=std::make_unique<MotionProcessor>();auto& gate=*gateStorage;gate.prepareToPlay(48000,4800);gate.performance.setGlobal(2,50);
    gm.clear();gm.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),3000);gate.processBlock(gb,gm);
    gm.clear();gate.processBlock(gb,gm);
    bool ended=false;for(auto event:gm){auto m=event.getMessage();ended|=m.isNoteOff()&&m.getNoteNumber()==60&&event.samplePosition==1200;}
    if(!ended)return 35;
    gm.clear();gm.addEvent(juce::MidiMessage::noteOff(1,60),20);gate.processBlock(gb,gm);if(!gm.isEmpty())return 36;
    auto swStorage=std::make_unique<MotionProcessor>();auto& sw=*swStorage;sw.prepareToPlay(48000,4800);sw.performance.setGlobal(3,50);
    gm.clear();sw.processBlock(gb,gm);gm.clear();gm.addEvent(juce::MidiMessage::noteOn(1,64,(juce::uint8)100),1200);sw.processBlock(gb,gm);
    bool delayed=false;for(auto event:gm){auto m=event.getMessage();delayed|=m.isNoteOn()&&m.getNoteNumber()==64&&event.samplePosition==4200;}
    if(!delayed)return 37;
    gm.clear();gm.addEvent(juce::MidiMessage::noteOff(1,64),100);sw.processBlock(gb,gm);
    bool delayedOff=false;for(auto event:gm){auto m=event.getMessage();delayedOff|=m.isNoteOff()&&m.getNoteNumber()==64&&event.samplePosition==3100;}
    if(!delayedOff)return 38;
    juce::MemoryBlock globalState;sw.performance.setGlobal(0,7);sw.performance.globalRoutes[0].store(199);sw.getStateInformation(globalState);
    auto restoredGlobalStorage=std::make_unique<MotionProcessor>();auto& restoredGlobal=*restoredGlobalStorage;restoredGlobal.setStateInformation(globalState.getData(),(int)globalState.getSize());
    if(restoredGlobal.performance.globalValues[0].load()!=7||restoredGlobal.performance.globalRoutes[0].load()!=199)return 39;
    // Internal tempo and selected rhythmic division, sustain pass-through and panic cleanup.
    std::cerr<<"[NativeGeometry] sync and sustain"<<std::endl;
    auto syncProcessorStorage=std::make_unique<MotionProcessor>();auto& syncProcessor=*syncProcessorStorage;syncProcessor.prepareToPlay(48000,4800);
    syncProcessor.setSync({true,6000,68,8});syncProcessor.performance.setGlobal(2,50);
    gm.clear();gm.addEvent(juce::MidiMessage::controllerEvent(1,64,127),0);gm.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
    syncProcessor.processBlock(gb,gm);
    if(syncProcessor.transport.bpm100.load()!=6000||syncProcessor.transport.numerator.load()!=6||syncProcessor.transport.denominator.load()!=8)return 40;
    bool pedal=false;for(auto event:gm)pedal|=event.getMessage().isController()&&event.getMessage().getControllerNumber()==64&&event.getMessage().getControllerValue()==127;
    if(!pedal)return 41;
    gm.clear();syncProcessor.panicRequested.store(true);syncProcessor.processBlock(gb,gm);
    bool pedalOff=false;for(auto event:gm)pedalOff|=event.getMessage().isController()&&event.getMessage().getControllerNumber()==64&&event.getMessage().getControllerValue()==0;
    if(!pedalOff)return 42;
    juce::MemoryBlock syncState;syncProcessor.getStateInformation(syncState);auto syncRestoredStorage=std::make_unique<MotionProcessor>();auto& syncRestored=*syncRestoredStorage;syncRestored.setStateInformation(syncState.getData(),(int)syncState.getSize());
    if(!(syncRestored.syncSettings()==syncProcessor.syncSettings()))return 43;
    // Seven buffer sizes: causal note/gate scheduling across block boundaries, no hung notes.
    std::cerr<<"[NativeGeometry] seven buffer sizes"<<std::endl;
    juce::String timingReport="buffer_samples,blocks,mean_process_us,max_process_us\n";
    for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto stressStorage=std::make_unique<MotionProcessor>();auto& stress=*stressStorage;stress.prepareToPlay(48000,buffer);stress.setSync({true,12000,44,16});
        stress.performance.setGlobal(0,7);stress.performance.setGlobal(2,50);stress.performance.setGlobal(3,30);
        juce::AudioBuffer<float> data(1,buffer);juce::MidiBuffer events;
        int on=0,off=0,blocks=0;double sum=0,peak=0;
        for(int t=0;t<48000;t+=buffer)
        {
            events.clear();
            for(int i=0;i<buffer&&t+i<48000;++i)
            {
                const int absolute=t+i;
                if(absolute%6000==0)events.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),i);
                if(absolute%6000==1000)events.addEvent(juce::MidiMessage::noteOff(1,60),i);
            }
            const auto begin=juce::Time::getMillisecondCounterHiRes();stress.processBlock(data,events);
            const auto us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);++blocks;
            for(auto e:events){auto m=e.getMessage();if(e.samplePosition<0||e.samplePosition>=buffer)return 44;if(m.isNoteOn()){if(m.getNoteNumber()!=67)return 45;++on;}if(m.isNoteOff()){if(m.getNoteNumber()!=67)return 46;++off;}}
        }
        if(on!=8||off!=8)return 47;
        timingReport+=juce::String(buffer)+","+juce::String(blocks)+","+juce::String(sum/blocks,3)+","+juce::String(peak,3)+"\n";
    }
    if(!dir.getChildFile("buffer-timing.csv").replaceWithText(timingReport))return 48;
    // Remaining gate deadline scales with BPM changes.
    std::cerr<<"[NativeGeometry] scheduler and discontinuity"<<std::endl;
    auto tempoChangeStorage=std::make_unique<MotionGlobalEngine>();auto& tempoChange=*tempoChangeStorage;tempoChange.prepare(4800);
    juce::MidiBuffer temp;temp.ensureSize(65536);
    temp.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
    tempoChange.process(temp,1000,48000,120,0,{0,100,50,0},false);
    temp.clear();tempoChange.process(temp,4800,48000,60,0,{0,100,50,0},false);
    bool retimed=false;for(auto event:temp)retimed|=event.getMessage().isNoteOff()&&event.samplePosition==4000;
    if(!retimed)return 49;
    // Collision/retrigger of two input pitches clamped to the same output.
    auto collisionStorage=std::make_unique<MotionGlobalEngine>();auto& collision=*collisionStorage;collision.prepare(256);temp.clear();
    temp.addEvent(juce::MidiMessage::noteOn(1,120,(juce::uint8)90),0);
    temp.addEvent(juce::MidiMessage::noteOn(1,121,(juce::uint8)91),10);
    temp.addEvent(juce::MidiMessage::noteOff(1,120),20);
    temp.addEvent(juce::MidiMessage::noteOff(1,121),30);
    collision.process(temp,256,48000,120,0,{24,100,100,0},false);
    int con=0,coff=0;for(auto event:temp){auto m=event.getMessage();if(m.isNoteOn())++con;if(m.isNoteOff()){++coff;if(event.samplePosition!=10&&event.samplePosition!=30)return 50;}}
    if(con!=2||coff!=2)return 51;
    // Pending swing voice cancelled at a transport discontinuity.
    auto seekStorage=std::make_unique<MotionGlobalEngine>();auto& seek=*seekStorage;seek.prepare(256);temp.clear();
    temp.addEvent(juce::MidiMessage::noteOn(3,60,(juce::uint8)100),0);
    seek.process(temp,256,48000,120,.25,{0,100,100,50},false);
    if(!temp.isEmpty())return 52;
    temp.clear();seek.process(temp,4096,48000,120,0,{0,100,100,50},false,16,true);
    int resets=0;for(auto event:temp){auto m=event.getMessage();if(m.isNoteOn())return 53;if(m.isAllNotesOff()||m.isAllSoundOff())++resets;}
    if(resets!=32)return 54;
    // 35 combinations, all 16 channels, identical note positions checked across buffers.
    std::cerr<<"[NativeGeometry] 35 sample-rate / buffer combinations"<<std::endl;
    juce::String matrix="sample_rate,buffer_samples,blocks,note_on,note_off,mean_us,max_us\n";
    for(int rate:{44100,48000,88200,96000,192000})for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto stressStorage=std::make_unique<MotionGlobalEngine>();auto& stress=*stressStorage;stress.prepare(buffer);juce::MidiBuffer events;events.ensureSize(65536);
        const int interval=rate/40,release=interval/2,cycles=8,total=interval*(cycles+2);
        std::array<int,16> ons{},offs{};int blocks=0;double sum=0,peak=0;
        for(int t=0;t<total;t+=buffer)
        {
            events.clear();
            for(int cycle=0;cycle<cycles;++cycle)for(int ch=1;ch<=16;++ch)
            {
                const int start=cycle*interval+ch-1,stop=start+release;
                if(start>=t&&start<t+buffer)events.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),start-t);
                if(stop>=t&&stop<t+buffer)events.addEvent(juce::MidiMessage::noteOff(ch,60),stop-t);
            }
            const double begin=juce::Time::getMillisecondCounterHiRes();
            stress.process(events,buffer,rate,120,t*120.0/(60.0*rate),{7,80,100,0},false);
            const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);++blocks;
            for(auto e:events)
            {
                const auto m=e.getMessage();const int ch=m.getChannel();
                if(ch<1||ch>16||e.samplePosition<0||e.samplePosition>=buffer||m.getNoteNumber()!=67)return 55;
                const int abs=t+e.samplePosition;
                if(m.isNoteOn()){if(abs!=ons[ch-1]*interval+ch-1||m.getVelocity()!=80)return 56;++ons[ch-1];}
                if(m.isNoteOff()){if(abs!=offs[ch-1]*interval+ch-1+release)return 57;++offs[ch-1];}
            }
        }
        for(int ch=0;ch<16;++ch)if(ons[ch]!=cycles||offs[ch]!=cycles)return 58;
        matrix+=juce::String(rate)+","+juce::String(buffer)+","+juce::String(blocks)+",128,128,"+juce::String(sum/blocks,3)+","+juce::String(peak,3)+"\n";
    }
    if(!dir.getChildFile("realtime-matrix.csv").replaceWithText(matrix))return 59;
    // Full 512 allocated voices over 16 channels, with sustain and actual release.
    std::cerr<<"[NativeGeometry] 512 voices"<<std::endl;
    auto fullStorage=std::make_unique<MotionGlobalEngine>();auto& full=*fullStorage;full.prepare(2048);juce::MidiBuffer dense;dense.ensureSize(65536);
    for(int ch=1;ch<=16;++ch){dense.addEvent(juce::MidiMessage::controllerEvent(ch,64,127),0);for(int n=36;n<68;++n)dense.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),1);}
    full.process(dense,2048,48000,120,0,{0,100,100,0},false);
    int fullOn=0,fullOff=0;for(auto event:dense){auto m=event.getMessage();if(m.isNoteOn())++fullOn;if(m.isNoteOff())++fullOff;}
    if(fullOn!=512||fullOff!=0)return 60;
    dense.clear();for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)dense.addEvent(juce::MidiMessage::noteOff(ch,n),1);
    full.process(dense,2048,48000,120,.1,{0,100,100,0},false);
    for(auto event:dense)if(event.getMessage().isNoteOff())++fullOff;if(fullOff!=512)return 61;
    dense.clear();full.process(dense,2048,48000,120,.2,{0,100,100,0},false,16,true);
    int releasedPedals=0;for(auto event:dense){auto m=event.getMessage();if(m.isController()&&m.getControllerNumber()==64&&m.getControllerValue()==0)++releasedPedals;}
    if(releasedPedals!=16)return 62;
    auto routedStorage=std::make_unique<MotionProcessor>();auto& routed=*routedStorage;routed.prepareToPlay(48000,256);routed.performance.setMap(0,PerformanceState::makeMap(1,0,127));routed.performance.set(0,127);
    juce::AudioBuffer<float> routedAudio(1,256);dense.clear();dense.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),1);routed.processBlock(routedAudio,dense);
    bool routeNote=false;for(auto event:dense){auto m=event.getMessage();routeNote|=m.isNoteOn()&&m.getNoteNumber()==84;}
    if(!routeNote)return 63;
    juce::MemoryBlock mappedState;routed.getStateInformation(mappedState);auto mappedRestoreStorage=std::make_unique<MotionProcessor>();auto& mappedRestore=*mappedRestoreStorage;mappedRestore.setStateInformation(mappedState.getData(),(int)mappedState.getSize());
    if(mappedRestore.performance.mappingSnapshot()!=routed.performance.mappingSnapshot())return 64;
    // Dense-load timing: 512 simultaneous voices, three blocks per trial, all channels.
    std::cerr<<"[NativeGeometry] dense load timing"<<std::endl;
    juce::String denseReport="buffer_samples,trials,mean_on_us,max_on_us,mean_off_us,max_off_us\n";
    for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto loadStorage=std::make_unique<MotionGlobalEngine>();auto& load=*loadStorage;load.prepare(buffer);juce::MidiBuffer batch;batch.ensureSize(65536);
        double onSum=0,offSum=0,onPeak=0,offPeak=0;
        constexpr int trials=16;
        for(int trial=0;trial<trials;++trial)
        {
            batch.clear();for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)batch.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)100),0);
            auto t=juce::Time::getMillisecondCounterHiRes();load.process(batch,buffer,48000,120,0,{0,100,100,0},false);
            auto us=(juce::Time::getMillisecondCounterHiRes()-t)*1000.0;onSum+=us;onPeak=std::max(onPeak,us);
            int count=0;for(auto event:batch)if(event.getMessage().isNoteOn())++count;if(count!=512)return 66;
            batch.clear();load.process(batch,buffer,48000,120,0,{0,100,100,0},false);
            if(!batch.isEmpty())return 67;
            batch.clear();for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)batch.addEvent(juce::MidiMessage::noteOff(ch,note),0);
            t=juce::Time::getMillisecondCounterHiRes();load.process(batch,buffer,48000,120,0,{0,100,100,0},false);
            us=(juce::Time::getMillisecondCounterHiRes()-t)*1000.0;offSum+=us;offPeak=std::max(offPeak,us);
            count=0;for(auto event:batch)if(event.getMessage().isNoteOff())++count;if(count!=512)return 68;
        }
        denseReport+=juce::String(buffer)+","+juce::String(trials)+","+juce::String(onSum/trials,3)+","+juce::String(onPeak,3)+","+juce::String(offSum/trials,3)+","+juce::String(offPeak,3)+"\n";
    }
    if(!dir.getChildFile("dense-load.csv").replaceWithText(denseReport))return 69;
    std::cerr<<"[NativeGeometry] indexed FIFO and endurance"<<std::endl;
    auto enduranceStorage=std::make_unique<MotionGlobalEngine>();auto& endurance=*enduranceStorage;endurance.prepare(32);
    juce::MidiBuffer burst;burst.ensureSize(65536);
    // Repeated same input pitch across changed transpose: releases match onset FIFO.
    burst.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
    endurance.process(burst,32,48000,120,0,{0,100,100,0},false);
    burst.clear();burst.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)90),0);
    endurance.process(burst,32,48000,120,0,{12,100,100,0},false);
    for(int expected:{60,72})
    {
        burst.clear();burst.addEvent(juce::MidiMessage::noteOff(1,60),3);
        endurance.process(burst,32,48000,120,0,{-12,100,100,0},false);
        bool matched=false;for(auto e:burst)matched|=e.getMessage().isNoteOff()&&e.getMessage().getNoteNumber()==expected&&e.samplePosition==3;
        if(!matched)return 75;
    }
    if(endurance.allocatedVoices()!=0)return 76;
    // 10,000 blocks, 16 channels, same pitches repeated; test actual free-slot reuse.
    int endOn=0,endOff=0;
    for(int i=0;i<10000;++i)
    {
        burst.clear();
        for(int ch=1;ch<=16;++ch)
        {
            if(i%2==0)burst.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);
            else burst.addEvent(juce::MidiMessage::noteOff(ch,60),1);
        }
        endurance.process(burst,32,48000,120,0,{0,100,100,0},false);
        for(auto e:burst){auto m=e.getMessage();if(m.isNoteOn())++endOn;if(m.isNoteOff())++endOff;}
        if(endurance.allocatedVoices()!=(i%2==0?16:0))return 77;
    }
    if(endOn!=80000||endOff!=80000)return 78;
    // All eight learn targets bound one at a time; all eight CCs arrive in one real block.
    auto learnStorage=std::make_unique<MotionProcessor>();auto& multiLearn=*learnStorage;multiLearn.prepareToPlay(48000,256);
    juce::AudioBuffer<float> learnAudio(1,256);
    for(int i=0;i<8;++i){multiLearn.performance.learnTarget.store(i);burst.clear();burst.addEvent(juce::MidiMessage::controllerEvent(2,70+i,20),0);multiLearn.processBlock(learnAudio,burst);}
    burst.clear();for(int i=0;i<8;++i)burst.addEvent(juce::MidiMessage::controllerEvent(2,70+i,127),i);
    multiLearn.processBlock(learnAudio,burst);
    for(int i=0;i<8;++i){if(multiLearn.performance.routeFor(i).load()!=198+i)return 79;}
    if(multiLearn.performance.snapshot()!=PerformanceState::Values{127,127,127,127}||multiLearn.performance.globals()!=PerformanceState::globalMax)return 80;
    std::cerr<<"[NativeGeometry] arpeggiator MIDI"<<std::endl;
    auto arpStorage=std::make_unique<MotionArpEngine>();auto& arp=*arpStorage;arp.prepare();
    juce::MidiBuffer arpMidi;arpMidi.ensureSize(65536);
    arpMidi.addEvent(juce::MidiMessage::noteOn(2,67,(juce::uint8)100),0);
    arpMidi.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)90),0);
    arpMidi.addEvent(juce::MidiMessage::noteOn(2,64,(juce::uint8)80),0);
    MotionArpSettings arps{true,4,1,0,50};
    arp.process(arpMidi,6000,48000,120,0,arps,false,false);
    int first=0,firstOff=0;for(auto event:arpMidi){const auto m=event.getMessage();if(m.isNoteOn()){if(m.getNoteNumber()!=60||m.getChannel()!=2||event.samplePosition!=0)return 82;++first;}if(m.isNoteOff()&&m.getNoteNumber()==60&&event.samplePosition==3000)++firstOff;}
    if(first!=1||firstOff!=1)return 83;
    arpMidi.clear();arp.process(arpMidi,6000,48000,120,.25,arps,false,false);
    int second=0;for(auto event:arpMidi)if(event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==64&&event.samplePosition==0)++second;
    if(second!=1)return 84;
    arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::allNotesOff(2),0);arp.process(arpMidi,6000,48000,120,.5,arps,false,false);
    for(auto event:arpMidi)if(event.getMessage().isNoteOn())return 85;
    if(arp.heldKeys.load()!=0)return 86;
    auto arpProc=std::make_unique<MotionProcessor>();arpProc->setArp(arps);juce::MemoryBlock arpState;arpProc->getStateInformation(arpState);
    auto arpRestore=std::make_unique<MotionProcessor>();arpRestore->setStateInformation(arpState.getData(),(int)arpState.getSize());
    if(!(arpRestore->arpSettings()==arps))return 87;
    std::cerr<<"[NativeGeometry] advanced arp modes and divisions"<<std::endl;
    const int expected[9][6]={{60,64,67,60,64,67},{67,64,60,67,64,60},{60,64,67,64,60,64},{67,64,60,64,67,64},{0,0,0,0,0,0},{67,60,64,67,60,64},{0,0,0,0,0,0},{60,64,67,64,60,64},{60,64,67,67,64,60}};
    for(int mode=0;mode<9;++mode)
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,1,mode,50};juce::MidiBuffer events;
        for(int step=0;step<6;++step)
        {
            events.clear();if(step==0)for(int pitch:{67,60,64})events.addEvent(juce::MidiMessage::noteOn(2,pitch,(juce::uint8)100),0);
            unit->process(events,6000,48000,120,step*.25,a,false,false);
            int ons=0,offs=0;for(auto event:events){auto m=event.getMessage();if(m.isNoteOn()){++ons;const int n=m.getNoteNumber();if(mode==4||mode==6){if(n!=60&&n!=64&&n!=67)return 92;}else if(n!=expected[mode][step])return 93;if(event.samplePosition!=0)return 94;}if(m.isNoteOff()){++offs;if(event.samplePosition!=3000)return 95;}}
            if(ons!=(mode==6?3:1)||offs!=ons)return 96;
        }
    }
    for(int rate=0;rate<12;++rate)for(int oct=1;oct<=8;++oct)
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();MotionArpSettings a{true,rate,oct,0,50};
        const double q=MotionArpSettings::quarters[rate];const int span=(int)std::llround(q*24000);
        for(int step=0;step<oct;++step){juce::MidiBuffer events;if(step==0)events.addEvent(juce::MidiMessage::noteOn(1,36,(juce::uint8)100),0);unit->process(events,span,48000,120,step*q,a,false,false);int ons=0;for(auto event:events)if(event.getMessage().isNoteOn()){++ons;if(event.getMessage().getNoteNumber()!=36+step*12||event.samplePosition!=0)return 97;}if(ons!=1)return 98;}
    }
    auto retainedArp=std::make_unique<MotionArpEngine>();retainedArp->prepare();
    MotionArpSettings arpRetentionSettings{true,4,1,0,50,true,false,true};
    arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);arpMidi.addEvent(juce::MidiMessage::noteOff(1,60),10);
    retainedArp->process(arpMidi,6000,48000,120,0,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=1)return 99;
    arpRetentionSettings.hold=false;arpMidi.clear();retainedArp->process(arpMidi,6000,48000,120,.25,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=0)return 100;
    arpRetentionSettings.latch=true;arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);arpMidi.addEvent(juce::MidiMessage::noteOff(1,60),10);
    retainedArp->process(arpMidi,6000,48000,120,.5,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=1)return 101;
    arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::noteOn(1,65,(juce::uint8)100),0);
    retainedArp->process(arpMidi,6000,48000,120,.75,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=1||retainedArp->playedNote.load()!=65)return 102;
    arpRetentionSettings.latch=false;arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::controllerEvent(1,64,127),0);arpMidi.addEvent(juce::MidiMessage::noteOff(1,65),10);
    retainedArp->process(arpMidi,6000,48000,120,1,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=1)return 103;
    arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::controllerEvent(1,64,0),0);retainedArp->process(arpMidi,6000,48000,120,1.25,arpRetentionSettings,false,false);if(retainedArp->heldKeys.load()!=0)return 104;
    arpRetentionSettings.mode=8;arpRetentionSettings.hold=true;arpRetentionSettings.latch=true;if(!(MotionArpSettings::unpack(arpRetentionSettings.pack())==arpRetentionSettings))return 105;
    // Remaining gate duration follows tempo changes.
    auto tempoArp=std::make_unique<MotionArpEngine>();tempoArp->prepare();arpMidi.clear();arpMidi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
    tempoArp->process(arpMidi,1000,48000,120,0,{true,4,1,0,50},false,false);
    arpMidi.clear();tempoArp->process(arpMidi,4800,48000,60,1000.0/24000,{true,4,1,0,50},false,false);
    bool retimedArp=false;for(auto e:arpMidi)retimedArp|=e.getMessage().isNoteOff()&&e.samplePosition==4000;if(!retimedArp)return 106;
    std::cerr<<"[NativeGeometry] ARP dynamics and timing"<<std::endl;
    {
        auto dynamics=std::make_unique<MotionArpEngine>();dynamics->prepare();
        MotionArpSettings ds{true,4,1,0,50};ds.swing=25;ds.repeat=2;ds.velocity=50;ds.accent=50;
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
        ev.addEvent(juce::MidiMessage::noteOn(1,64,(juce::uint8)80),0);
        dynamics->process(ev,12000,48000,120,0,ds,false,false);
        const int positions[]={0,3750,7500,9750},notes[]={60,60,64,64},vels[]={75,75,40,40},offPositions[]={1875,5625,8625,10875};int on=0,off=0;
        for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(on>=4||event.samplePosition!=positions[on]||m.getNoteNumber()!=notes[on]||m.getVelocity()!=vels[on])return 107;++on;}if(m.isNoteOff()){if(off>=4||event.samplePosition!=offPositions[off])return 108;++off;}}
        if(on!=4||off!=4)return 109;
        ds.probability=0;ev.clear();dynamics->process(ev,12000,48000,120,.5,ds,false,false);for(auto e:ev)if(e.getMessage().isNoteOn())return 110;
        auto restored=MotionArpSettings::decode(ds.pack(),ds.dynamicsPack());if(!(restored==ds))return 111;
        auto proc=std::make_unique<MotionProcessor>();proc->setArp(ds);juce::MemoryBlock state;proc->getStateInformation(state);auto restoredProc=std::make_unique<MotionProcessor>();restoredProc->setStateInformation(state.getData(),(int)state.getSize());if(!(restoredProc->arpSettings()==ds))return 112;
    }
    // Real active ARP processing, 16 channels, seven buffers at 48 kHz, 32 notes per channel in chord mode.
    juce::String arpTiming="buffer_samples,blocks,mean_us,max_us,note_on,note_off\n";
    for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto load=std::make_unique<MotionArpEngine>();load->prepare();
        MotionArpSettings ds{true,4,1,6,50};ds.repeat=2;
        juce::MidiBuffer ev;ev.ensureSize(65536);int blocks=0,on=0,off=0;double total=0,peak=0;
        for(int t=0;t<24000;t+=buffer)
        {
            ev.clear();if(t==0)for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)ev.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
            const int size=std::min(buffer,24000-t);auto begin=juce::Time::getMillisecondCounterHiRes();load->process(ev,size,48000,120,t/24000.0,ds,false,false);
            const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;total+=us;peak=std::max(peak,us);++blocks;
            for(auto e:ev){if(e.getMessage().isNoteOn())++on;if(e.getMessage().isNoteOff())++off;}
        }
        if(on!=4096||off!=4096)return 113;
        arpTiming+=juce::String(buffer)+","+juce::String(blocks)+","+juce::String(total/blocks,3)+","+juce::String(peak,3)+","+juce::String(on)+","+juce::String(off)+"\n";
    }
    if(!dir.getChildFile("arp-timing.csv").replaceWithText(arpTiming))return 114;
    std::cerr<<"[NativeGeometry] ARP pattern bank"<<std::endl;
    {
        auto patEngine=std::make_unique<MotionArpEngine>();patEngine->prepare();
        MotionArpSettings a{true,4,1,0,50};a.accent=50;
        MotionArpPattern pattern;pattern.length=8;for(int i=0;i<32;++i)pattern.setStep(i,0);pattern.setStep(0,7);pattern.setStep(2,3);
        juce::MidiBuffer events;events.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)80),0);
        patEngine->process(events,24000,48000,120,0,a,false,false,pattern);
        int ons=0,offs=0;for(auto e:events){auto m=e.getMessage();if(m.isNoteOn()){if(ons>=2||e.samplePosition!=(ons==0?0:12000)||m.getVelocity()!=(ons==0?120:80))return 116;++ons;}if(m.isNoteOff())++offs;}
        if(ons!=2||offs!=2)return 117;
        a.pattern=3;for(int i=0;i<32;++i)pattern.setStep(i,3);
        events.clear();patEngine->process(events,6000,48000,120,1,a,false,false,pattern);
        bool changed=false;for(auto e:events)changed|=e.getMessage().isNoteOn()&&e.samplePosition==0;if(!changed)return 118;
        auto proc=std::make_unique<MotionProcessor>();proc->setArp(a);pattern.length=24;pattern.setStep(17,5);proc->setArpPattern(3,pattern);
        juce::MemoryBlock state;proc->getStateInformation(state);auto restored=std::make_unique<MotionProcessor>();restored->setStateInformation(state.getData(),(int)state.getSize());
        if(!(restored->arpSettings()==a)||restored->arpBank()!=proc->arpBank())return 119;
        for(int slot=0;slot<16;++slot)for(int len:{8,16,24,32}){auto p=MotionArpPattern::factory(slot);p.length=len;p.sanitize();if(p.length!=len)return 120;}
    }
    std::cerr<<"[NativeGeometry] transactional ARP publication"<<std::endl;
    {
        auto proc=std::make_unique<MotionProcessor>();MotionArpSettings first,second;first.pattern=0;second.pattern=1;
        auto bankA=motionDefaultArpBank(),bankB=bankA;for(int i=0;i<32;++i){bankA[0].setDetail(i,13,72,35);bankB[1].setDetail(i,87,145,85);}
        proc->setArpConfiguration(first,bankA);proc->updateAudioArp();
        std::atomic<bool> begin{false},finished{false};
        std::thread writer([&]{while(!begin.load())std::this_thread::yield();for(int i=0;i<512;++i){if(i%2)proc->setArpConfiguration(first,bankA);else proc->setArpConfiguration(second,bankB);}finished.store(true);});
        begin.store(true);bool valid=true;unsigned reads=0;
        do
        {
            proc->updateAudioArp();const bool isA=proc->audioArp.pattern==0;
            const auto& pattern=proc->audioPattern;
            for(int i=0;i<32;++i)if(pattern.probability(i)!=(isA?13:87)||pattern.velocity(i)!=(isA?72:145)||pattern.gate(i)!=(isA?35:85))valid=false;
            ++reads;
        }while(!finished.load()||reads<512);
        writer.join();if(!valid)return 139;
        MotionArpSettings saved;MotionArpBank snapshot;proc->readArpConfiguration(saved,snapshot);if(!(saved==first)||snapshot!=bankA)return 140;
        // Hold one input chord through a full preset-style ARP bank change.
        proc->prepareToPlay(48000,6000);proc->setSync({true,12000,44,16});
        first.enabled=true;first.gate=50;second=first;second.pattern=1;
        auto neutral=motionDefaultArpBank();auto muted=neutral;for(int i=0;i<32;++i)muted[1].setDetail(i,0,100,100);
        proc->setArpConfiguration(first,neutral);juce::AudioBuffer<float> audio(1,6000);juce::MidiBuffer events;
        events.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);proc->processBlock(audio,events);
        proc->setArpConfiguration(second,muted);
        for(int i=1;i<=16;++i){events.clear();proc->processBlock(audio,events);int notes=0;for(auto event:events)if(event.getMessage().isNoteOn())++notes;if(notes!=(i<16?1:0)||proc->arpEngine.playingPattern.load()!=(i<16?0:1))return 141;}
    }
    {
        auto unit=std::make_unique<MotionGlobalEngine>();unit->prepare(32);juce::MidiBuffer events;
        for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)events.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)91),3);
        unit->process(events,32,48000,120,0,{0,100,100,0},false);
        if(unit->allocatedVoices()!=512||events.getNumEvents()!=512)return 142;
        for(auto event:events)if(event.samplePosition!=3||event.getMessage().getVelocity()!=91)return 143;
        events.clear();for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)events.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)0),7);
        unit->process(events,32,48000,120,0,{0,100,100,0},false);
        if(unit->allocatedVoices()!=0||events.getNumEvents()!=512)return 144;
        for(auto event:events)if(event.samplePosition!=7||(event.getMessage().getRawData()[0]&0xf0)!=0x90)return 145;
        // Host measure origin 1.5 quarter notes; next measure begins at 5.5.
        auto arp=std::make_unique<MotionArpEngine>();arp->prepare();MotionArpSettings a{true,4,1,0,50};MotionArpPattern p;
        events.clear();events.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);arp->process(events,6000,48000,120,1.5,a,false,false,p,4,1.5);
        a.pattern=1;for(int i=0;i<32;++i)p.setDetail(i,0,100,100);
        events.clear();arp->process(events,6000,48000,120,4,a,false,false,p,4,1.5);if(arp->playingPattern.load()!=0)return 146;
        events.clear();arp->process(events,6000,48000,120,5.5,a,false,false,p,4,5.5);if(arp->playingPattern.load()!=1)return 147;
    }
    std::cerr<<"[NativeGeometry] ARP meter and contour qualification"<<std::endl;
    for(int signature:MotionSyncSettings::signatures)
    {
        const double bar=4.0*(signature/10)/(signature%10),origin=1.5;
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,1,0,50};a.accent=25;
        MotionArpPattern normal;normal.setDetail(6,100,100,100);normal.setStep(6,7);
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)80),0);
        unit->process(ev,6000,48000,120,origin,a,false,false,normal,bar,origin);
        const auto visual=unit->visualSteps[6].load();if(!(visual&(1u<<30))||(visual&127u)!=60||((visual>>7)&127u)!=100||!(visual&(1u<<28)))return 148;
        MotionArpPattern silent;for(int i=0;i<32;++i)silent.setDetail(i,0,100,100);
        a.pattern=1;ev.clear();unit->process(ev,6000,48000,120,origin+bar-.25,a,false,false,silent,bar,origin);
        if(unit->playingPattern.load()!=0)return 149;
        ev.clear();unit->process(ev,6000,48000,120,origin+bar,a,false,false,silent,bar,origin+bar);
        if(unit->playingPattern.load()!=1)return 150;for(auto event:ev)if(event.getMessage().isNoteOn())return 151;
    }
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();MotionArpSettings a{true,4,1,0,50};MotionArpPattern normal,silent;
        for(int i=0;i<32;++i)silent.setDetail(i,0,100,100);
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);unit->process(ev,6000,48000,120,3.5,a,false,false,normal,4,0);
        a.pattern=1;ev.clear();unit->process(ev,6000,48000,120,3.75,a,false,false,silent,4,0);if(unit->playingPattern.load()!=0)return 152;
        ev.clear();unit->process(ev,6000,48000,120,4,a,false,false,silent,3.5,4);if(unit->playingPattern.load()!=1)return 153;
    }
    std::cerr<<"[NativeGeometry] precise pattern qualification"<<std::endl;
    {
        auto bank=motionDefaultArpBank();for(int slot=0;slot<16;++slot)for(int step=0;step<32;++step)
        {auto& p=bank[slot];const int chance=(slot*32+step)%101,vel=1+(slot*32+step)%200,gate=5+(slot*32+step)%96;p.setDetail(step,chance,vel,gate);if(p.probability(step)!=chance||p.velocity(step)!=vel||p.gate(step)!=gate)return 126;}
        juce::XmlElement state("Bank");motionWriteArpBank(state,bank);if(motionReadArpBank(state)!=bank)return 127;
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,1,0,100};MotionArpPattern p;p.setDetail(0,100,50,25);
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
        unit->process(ev,6000,48000,120,0,a,false,false,p,4);
        bool on=false,off=false;for(auto event:ev){auto m=event.getMessage();on|=m.isNoteOn()&&m.getVelocity()==50&&event.samplePosition==0;off|=m.isNoteOff()&&event.samplePosition==1500;}if(!on||!off)return 128;
        a.pattern=1;MotionArpPattern silent;for(int i=0;i<32;++i)silent.setDetail(i,0,100,100);
        ev.clear();unit->process(ev,6000,48000,120,.25,a,false,false,silent,4);
        if(unit->playingPattern.load()!=0)return 129;
        ev.clear();unit->process(ev,6000,48000,120,4,a,false,false,silent,4);
        if(unit->playingPattern.load()!=1)return 130;for(auto event:ev)if(event.getMessage().isNoteOn())return 131;
    }
    std::cerr<<"[NativeGeometry] all 512 factory step playback"<<std::endl;
    for(int slot=0;slot<16;++slot)
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,1,0,50};a.pattern=slot;auto pattern=MotionArpPattern::factory(slot);pattern.length=32;
        juce::MidiBuffer ev;
        for(int step=0;step<32;++step)
        {
            ev.clear();if(step==0)ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
            unit->process(ev,6000,48000,120,step*.25,a,false,false,pattern);
            int ons=0,offs=0;
            for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){++ons;if(m.getNoteNumber()!=60||event.samplePosition!=0)return 155;}if(m.isNoteOff()){++offs;if(event.samplePosition!=3000)return 156;}}
            const bool played=pattern.probability(step)>0;const auto visual=unit->visualSteps[step].load();
            if(ons!=(played?1:0)||offs!=ons||!(visual&(1u<<29))||((visual&(1u<<30))!=0)!=played||((visual>>21)&127u)!=50||((visual&(1u<<28))!=0)!=pattern.accent(step)||unit->visualLength.load()!=32)return 157;
        }
    }
    std::cerr<<"[NativeGeometry] ARP combined endurance 60 simulated seconds"<<std::endl;
    juce::String enduranceReport="buffer_samples,simulated_seconds,blocks,mean_us,max_us,over_budget,note_on,note_off,remaining_voices\n";
    for(int buffer:{32,64})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,buffer);proc->setSync({true,12000,44,16});
        MotionArpSettings a{true,4,1,6,50};a.repeat=2;proc->setArp(a);
        juce::AudioBuffer<float> audio(1,buffer);juce::MidiBuffer ev;ev.ensureSize(65536);
        constexpr int duration=60*48000,expected=480*2*512;
        int on=0,off=0,late=0,blocks=0;double sum=0,peak=0;std::bitset<2048> active;
        for(int t=0;t<duration;t+=buffer)
        {
            ev.clear();if(t==0)for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)ev.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)100),0);
            const auto begin=juce::Time::getMillisecondCounterHiRes();proc->processBlock(audio,ev);
            const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);if(us>buffer*1000000.0/48000)++late;++blocks;
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(event.samplePosition<0||event.samplePosition>=buffer)return 158;
                if(!m.isNoteOnOrOff())continue;const int key=(m.getChannel()-1)*128+m.getNoteNumber();
                if(m.isNoteOn()){if(active.test(key))return 159;active.set(key);++on;}
                else {if(!active.test(key))return 160;active.reset(key);++off;}
            }
        }
        if(on!=expected||off!=expected||active.any()||proc->globalEngine.allocatedVoices()!=0)return 161;
        ev.clear();for(int ch=1;ch<=16;++ch)ev.addEvent(juce::MidiMessage::allNotesOff(ch),0);proc->processBlock(audio,ev);
        if(proc->arpEngine.heldKeys.load()!=0||proc->globalEngine.allocatedVoices()!=0)return 162;
        for(auto event:ev)if(event.getMessage().isNoteOn())return 163;
        enduranceReport+=juce::String(buffer)+",60,"+juce::String(blocks)+","+juce::String(sum/blocks,3)+","+juce::String(peak,3)+","+juce::String(late)+","+juce::String(on)+","+juce::String(off)+","+juce::String(proc->globalEngine.allocatedVoices())+"\n";
    }
    if(!dir.getChildFile("arp-endurance.csv").replaceWithText(enduranceReport))return 164;
    juce::String combinedTiming="buffer_samples,blocks,mean_us,max_us,note_on,note_off\n";
    for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,buffer);proc->setSync({true,12000,44,16});
        MotionArpSettings a{true,4,1,6,50};a.repeat=2;proc->setArp(a);juce::MidiBuffer ev;ev.ensureSize(65536);
        int blocks=0,on=0,off=0;double sum=0,peak=0;
        for(int t=0;t<24000;t+=buffer)
        {
            const int size=std::min(buffer,24000-t);juce::AudioBuffer<float> audio(1,size);ev.clear();
            if(t==0)for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)ev.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
            auto begin=juce::Time::getMillisecondCounterHiRes();proc->processBlock(audio,ev);
            const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);++blocks;
            for(auto event:ev){if(event.getMessage().isNoteOn())++on;if(event.getMessage().isNoteOff())++off;}
        }
        if(on!=4096||off!=4096)return 132;
        combinedTiming+=juce::String(buffer)+","+juce::String(blocks)+","+juce::String(sum/blocks,3)+","+juce::String(peak,3)+","+juce::String(on)+","+juce::String(off)+"\n";
    }
    if(!dir.getChildFile("arp-combined-timing.csv").replaceWithText(combinedTiming))return 133;
    std::cerr<<"[NativeGeometry] step sequencer foundation"<<std::endl;
    {
        for(int direction=0;direction<4;++direction)
        {
            auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;v.length=4;v.direction=direction;
            for(int i=0;i<4;++i)v.steps[i]={true,i*2,80+i,50};
            const int expected[3][8]={{0,1,2,3,0,1,2,3},{3,2,1,0,3,2,1,0},{0,1,2,3,2,1,0,1}};
            juce::MidiBuffer ev;
            for(int step=0;step<8;++step)
            {
                ev.clear();if(step==0)ev.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);
                unit->process(ev,6000,48000,120,step*.25,v,false,false);
                int on=0,off=0;for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){++on;const int index=(m.getNoteNumber()-60)/2;if(index<0||index>=4||(direction<3&&index!=expected[direction][step])||m.getVelocity()!=80+index||event.samplePosition!=0||m.getChannel()!=2)return 165;}if(m.isNoteOff()){++off;if(event.samplePosition!=3000)return 166;}}
                if(on!=1||off!=1)return 167;
            }
        }
        for(int rate=0;rate<4;++rate)for(int len:{4,8,12,16})
        {
            auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;v.rate=rate;v.length=len;
            for(int i=0;i<len;++i){v.steps[i].on=i%2==0;v.steps[i].pitch=i%12;v.steps[i].gate=50;}
            const int span=24000/(1<<rate);const double dq=1.0/(1<<rate);juce::MidiBuffer ev;
            for(int i=0;i<len;++i){ev.clear();if(i==0)ev.addEvent(juce::MidiMessage::noteOn(1,48,(juce::uint8)100),0);unit->process(ev,span,48000,120,i*dq,v,false,false);int ons=0,offs=0;for(auto event:ev){auto m=event.getMessage();if(m.isNoteOn()){++ons;if(m.getNoteNumber()!=48+i%12||event.samplePosition!=0)return 168;}if(m.isNoteOff())++offs;}if(ons!=(i%2==0?1:0)||offs!=ons)return 169;}
            ev.clear();ev.addEvent(juce::MidiMessage::allNotesOff(1),0);unit->process(ev,span,48000,120,len*dq,v,false,false);if(unit->heldRoot.load()!=-1)return 170;
        }
        auto proc=std::make_unique<MotionProcessor>();MotionSeqSettings v;v.enabled=true;v.length=12;v.steps[9]={false,-8,119,42};proc->setSeq(v);juce::MemoryBlock state;proc->getStateInformation(state);auto restored=std::make_unique<MotionProcessor>();restored->setStateInformation(state.getData(),(int)state.getSize());if(restored->seqSettings()!=v)return 171;
        // Real processor sequencing and mutual exclusion of ARP when both flags are restored.
        proc->prepareToPlay(48000,6000);proc->setSync({true,12000,44,16});proc->setArp({true,4,1,0,50});v.steps[0]={true,7,93,50};proc->setSeq(v);juce::MidiBuffer ev;juce::AudioBuffer<float> audio(1,6000);ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);proc->processBlock(audio,ev);
        int ons=0;for(auto event:ev)if(event.getMessage().isNoteOn()){++ons;if(event.getMessage().getNoteNumber()!=67||event.getMessage().getVelocity()!=93)return 172;}if(ons!=1)return 173;
    }
    std::cerr<<"[NativeGeometry] SEQ advanced lanes and groove"<<std::endl;
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;v.swing=25;v.transpose=2;v.gateScale=50;v.velocityScale=150;
        v.steps[0]={true,3,80,80,100,2};v.steps[1]={true,0,80,80,0,4};juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);
        unit->process(ev,12000,48000,120,0,v,false,false);
        const int onAt[]={0,3750},offAt[]={1500,5250};int on=0,off=0;
        for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(on>=2||event.samplePosition!=onAt[on]||m.getNoteNumber()!=65||m.getVelocity()!=120)return 179;++on;}if(m.isNoteOff()){if(off>=2||event.samplePosition!=offAt[off])return 180;++off;}}
        if(on!=2||off!=2)return 181;
        juce::XmlElement state("State");motionWriteSeq(state,v);if(motionReadSeq(state)!=v)return 182;
        const unsigned legacy=1u|(12u<<1)|(100u<<6)|(70u<<13);auto old=MotionSeqStep::decode(legacy);if(old.probability!=100||old.ratchet!=1)return 183;
        auto tempoUnit=std::make_unique<MotionSeqEngine>();tempoUnit->prepare();MotionSeqSettings timing;timing.enabled=true;timing.steps[0].ratchet=2;timing.steps[0].gate=50;
        ev.clear();ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);tempoUnit->process(ev,1000,48000,120,0,timing,false,false);
        ev.clear();tempoUnit->process(ev,8000,48000,60,1000.0/24000.0,timing,false,false);
        bool firstOff=false,repeatOn=false,repeatOff=false;for(auto event:ev){auto m=event.getMessage();firstOff|=m.isNoteOff()&&event.samplePosition==1000;repeatOn|=m.isNoteOn()&&event.samplePosition==4000;repeatOff|=m.isNoteOff()&&event.samplePosition==7000;}if(!firstOff||!repeatOn||!repeatOff)return 184;
    }
    std::cerr<<"[NativeGeometry] SEQ pattern bank and transforms"<<std::endl;
    {
        auto bank=motionDefaultSeqBank();for(int i=0;i<16;++i){if(bank[i].slot!=i||bank[i].enabled)return 185;for(int j=0;j<i;++j)if(bank[i].steps==bank[j].steps)return 186;}
        auto proc=std::make_unique<MotionProcessor>();auto v=bank[3];v.enabled=true;v.steps[7]={false,-9,113,36,47,3};proc->setSeqConfiguration(v,bank);
        proc->selectSeqSlot(8);if(!proc->seqSettings().enabled||proc->seqSettings().slot!=8||proc->seqSettings().steps!=bank[8].steps)return 187;
        proc->selectSeqSlot(3);if(proc->seqSettings()!=v)return 188;
        auto x=v;std::uint32_t rng=0x5942a1b3u;motionTransformSeq(x,4,rng);motionTransformSeq(x,5,rng);if(x!=v)return 189;
        motionTransformSeq(x,6,rng);motionTransformSeq(x,6,rng);motionTransformSeq(x,7,rng);motionTransformSeq(x,7,rng);if(x!=v)return 190;
        x.randomAmount=0;auto unchanged=x;motionTransformSeq(x,3,rng);if(x!=unchanged)return 191;
        x.randomAmount=100;auto prior=x;motionTransformSeq(x,3,rng);if(x.steps==prior.steps)return 192;
        juce::MemoryBlock state;proc->getStateInformation(state);auto restored=std::make_unique<MotionProcessor>();restored->setStateInformation(state.getData(),(int)state.getSize());
        MotionSeqSettings a,b;MotionSeqBank aa,bb;proc->readSeqConfiguration(a,aa);restored->readSeqConfiguration(b,bb);if(a!=b||aa!=bb)return 193;
        std::atomic<bool> done{false};std::thread writer([&]{for(int i=0;i<512;++i)proc->selectSeqSlot(i%16);done.store(true);});
        aa[3]=motionSeqStored(v,3);bool coherent=true;int reads=0;
        do{proc->updateAudioSeq();auto data=proc->audioSeq;if(data.slot<0||data.slot>=16||data.steps!=aa[data.slot].steps||data.feelPack()!=aa[data.slot].feelPack())coherent=false;++reads;}while(!done.load()||reads<512);
        writer.join();if(!coherent)return 194;
    }
    std::cerr<<"[NativeGeometry] SEQ all bank values and measure switching"<<std::endl;
    {
        auto bank=motionDefaultSeqBank();
        for(int slot=0;slot<16;++slot)for(int i=0;i<16;++i){const int n=slot*16+i;bank[slot].steps[i]={n%2==0,-12+n%25,1+n%127,5+n%96,n%101,1+n%4};}
        juce::String::fromUTF8(u8"\u00c9lan").copyToUTF8(bank[7].name.data(),bank[7].name.size());
        juce::XmlElement state("Bank");motionWriteSeq(state,bank[7]);motionWriteSeqBank(state,bank);auto read=motionReadSeq(state);if(motionReadSeqBank(state,read)!=bank)return 196;
        for(int slot=0;slot<16;++slot)for(int i=0;i<16;++i){const auto step=bank[slot].steps[i];if(!(MotionSeqStep::decode(step.pack())==step))return 197;}
        for(int sig:MotionSyncSettings::signatures)
        {
            auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();
            MotionSeqSettings a;a.enabled=true;for(auto& step:a.steps){step.pitch=0;step.gate=50;}auto b=a;b.slot=1;for(auto& step:b.steps)step.pitch=7;
            const double origin=1.5,bar=4.0*(sig/10)/(sig%10);juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
            unit->process(ev,6000,48000,120,origin,a,false,false,bar,origin);
            ev.clear();unit->process(ev,12000,48000,120,origin+bar-.25,b,false,false,bar,origin);
            int before=0,after=0;for(auto event:ev)if(event.getMessage().isNoteOn()){if(event.samplePosition<6000){if(event.getMessage().getNoteNumber()!=60)return 198;++before;}else{if(event.getMessage().getNoteNumber()!=67)return 199;++after;}}
            if(before!=1||after!=1||unit->playingSlot.load()!=1)return 200;
        }
    }
    std::cerr<<"[NativeGeometry] SEQ sustain and root retention"<<std::endl;
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;for(auto& step:v.steps)step.gate=50;
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);ev.addEvent(juce::MidiMessage::controllerEvent(2,64,127),0);ev.addEvent(juce::MidiMessage::noteOn(2,67,(juce::uint8)100),0);ev.addEvent(juce::MidiMessage::noteOff(2,67),10);
        unit->process(ev,6000,48000,120,0,v,false,false);
        if(unit->heldRoot.load()!=67||unit->retainedKeys.load()!=2)return 206;
        for(auto event:ev)if(event.getMessage().isController()&&event.getMessage().getControllerNumber()==64)return 207;
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(2,64,0),0);unit->process(ev,6000,48000,120,.25,v,false,false);
        bool fallback=false;for(auto event:ev)fallback|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==60&&event.getMessage().getChannel()==1;
        if(!fallback||unit->retainedKeys.load()!=1)return 208;
        const auto visual=unit->visualSteps[1].load();if(!(visual&(1u<<30))||(visual&127u)!=60||((visual>>7)&127u)!=100||((visual>>14)&127u)!=50)return 209;
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(1,64,127),0);ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);ev.addEvent(juce::MidiMessage::noteOff(1,60),20);unit->process(ev,6000,48000,120,.5,v,false,false);
        if(unit->retainedKeys.load()!=1)return 210;
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(1,60),0);ev.addEvent(juce::MidiMessage::controllerEvent(1,121,0),0);unit->process(ev,6000,48000,120,.75,v,false,false);
        if(unit->retainedKeys.load()!=0||unit->heldRoot.load()!=-1)return 211;
        for(auto event:ev)if(event.getMessage().isNoteOn())return 212;
    }
    std::cerr<<"[NativeGeometry] SEQ unrelated channel panic preserves ratchets"<<std::endl;
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();
        MotionSeqSettings v;v.enabled=true;v.steps[0].ratchet=4;v.steps[0].gate=50;
        juce::MidiBuffer ev;
        ev.addEvent(juce::MidiMessage::noteOn(1,48,(juce::uint8)100),0);
        ev.addEvent(juce::MidiMessage::controllerEvent(16,64,127),0);
        ev.addEvent(juce::MidiMessage::noteOn(16,67,(juce::uint8)100),0);
        ev.addEvent(juce::MidiMessage::allNotesOff(1),32);
        ev.addEvent(juce::MidiMessage::noteOff(16,67),64);
        unit->process(ev,6000,48000,120,0,v,false,false);
        int ons=0,offs=0;
        for(auto event:ev)
        {
            const auto m=event.getMessage();
            if(m.isNoteOn()){if(ons>=4||m.getChannel()!=16||m.getNoteNumber()!=67||event.samplePosition!=ons*1500){std::cerr<<"SEQ isolated panic onset "<<ons<<" at "<<event.samplePosition<<std::endl;return 221;}++ons;}
            if(m.isNoteOff()){if(offs>=4||m.getChannel()!=16||m.getNoteNumber()!=67||event.samplePosition!=offs*1500+750){std::cerr<<"SEQ isolated panic release "<<offs<<" at "<<event.samplePosition<<std::endl;return 222;}++offs;}
        }
        if(ons!=4||offs!=4||unit->retainedKeys.load()!=1){std::cerr<<"SEQ isolated panic counts "<<ons<<"/"<<offs<<" retained "<<unit->retainedKeys.load()<<std::endl;return 223;}
        ev.clear();ev.addEvent(juce::MidiMessage::allNotesOff(16),0);unit->process(ev,6000,48000,120,.25,v,false,false);
        if(unit->retainedKeys.load()!=0||unit->heldRoot.load()!=-1)return 224;
        for(auto event:ev)if(event.getMessage().isNoteOn())return 225;
    }
    std::cerr<<"[NativeGeometry] SEQ fractional grid exact timing matrix"<<std::endl;
    juce::String fractionalReport="sample_rate,buffer,bpm,swing,division,duration_samples,expected_on,actual_on,actual_off,max_error_samples\n";
    for(int sr:{44100,48000,96000})for(int buffer:{32,64,127,512})for(int swing:{0,25})for(int rate:{2,3})
    {
        const double bpm=137.13,perSample=bpm/(60.0*sr),dq=1.0/(1<<rate);
        const int duration=sr*5;
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();
        MotionSeqSettings v;v.enabled=true;v.rate=rate;v.swing=swing;for(auto& step:v.steps){step.ratchet=4;step.gate=40;}
        std::vector<int> expected;
        const auto gridQ=[&](int g){return (g+(g%2?swing/100.0:0.0))*dq;};
        for(int g=0;gridQ(g)/perSample<duration;++g)for(int r=0;r<4;++r)
        {
            const double q=gridQ(g)+(gridQ(g+1)-gridQ(g))*r/4.0;
            const int sample=(int)std::ceil((q-1e-9)/perSample);
            if(sample<duration)expected.push_back(std::max(0,sample));
        }
        juce::MidiBuffer ev;ev.ensureSize(65536);int on=0,off=0,sounding=-1,maxError=0;
        for(int t=0;t<duration;t+=buffer)
        {
            const int size=std::min(buffer,duration-t);ev.clear();
            if(t==0)ev.addEvent(juce::MidiMessage::noteOn(3,60,(juce::uint8)100),0);
            unit->process(ev,size,sr,bpm,t*perSample,v,false,false,4,0);
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(event.samplePosition<0||event.samplePosition>=size||m.getChannel()!=3||m.getNoteNumber()!=60)return 226;
                if(m.isNoteOn())
                {
                    if(sounding>=0||on>=(int)expected.size()){std::cerr<<"SEQ fractional extra onset "<<sr<<" "<<buffer<<" "<<swing<<" "<<rate<<" at "<<t+event.samplePosition<<std::endl;return 227;}
                    const int error=std::abs(t+event.samplePosition-expected[on]);maxError=std::max(maxError,error);
                    if(error>1){std::cerr<<"SEQ fractional onset "<<sr<<" "<<buffer<<" "<<swing<<" "<<rate<<" index "<<on<<" expected "<<expected[on]<<" actual "<<t+event.samplePosition<<std::endl;return 228;}
                    sounding=60;++on;
                }
                else{if(sounding!=60)return 229;sounding=-1;++off;}
            }
        }
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(3,60),0);unit->process(ev,buffer,sr,bpm,duration*perSample,v,false,false,4,0);
        for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn())return 230;if(m.isNoteOff()){if(sounding!=60)return 231;sounding=-1;++off;}}
        if(on!=(int)expected.size()||off!=on||sounding>=0||unit->retainedKeys.load()!=0){std::cerr<<"SEQ fractional counts expected "<<expected.size()<<" on "<<on<<" off "<<off<<std::endl;return 232;}
        fractionalReport+=juce::String(sr)+","+juce::String(buffer)+","+juce::String(bpm,2)+","+juce::String(swing)+","+juce::String(1<<(rate+2))+","+juce::String(duration)+","+juce::String((int)expected.size())+","+juce::String(on)+","+juce::String(off)+","+juce::String(maxError)+"\n";
    }
    if(!dir.getChildFile("seq-fractional-grid.csv").replaceWithText(fractionalReport))return 233;
    std::cerr<<"[NativeGeometry] SEQ transition and fractional meter switching"<<std::endl;
    for(int sig:MotionSyncSettings::signatures)
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();
        MotionSeqSettings a;a.enabled=true;for(auto& step:a.steps){step.ratchet=4;step.gate=50;}auto b=a;b.slot=1;for(auto& step:b.steps)step.pitch=7;
        constexpr int sr=48000,buffer=127;const double bpm=137.13,perSample=bpm/(60.0*sr),bar=4.0*(sig/10)/(sig%10);
        const int boundary=(int)std::ceil((bar-1e-9)/perSample),duration=boundary+12000;int before=0,after=0,sounding=-1;
        juce::MidiBuffer ev;
        for(int t=0;t<duration;t+=buffer)
        {
            const int size=std::min(buffer,duration-t);ev.clear();if(t==0)ev.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
            unit->process(ev,size,sr,bpm,t*perSample,t>=boundary-9000?b:a,false,false,bar,0);
            for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){const int expected=t+event.samplePosition<boundary?60:67;if(sounding>=0||m.getNoteNumber()!=expected){std::cerr<<"SEQ fractional meter "<<sig<<" at "<<t+event.samplePosition<<" boundary "<<boundary<<" expected "<<expected<<" actual "<<m.getNoteNumber()<<std::endl;return 234;}sounding=expected;if(expected==60)++before;else ++after;}if(m.isNoteOff()){if(sounding!=m.getNoteNumber())return 235;sounding=-1;}}
        }
        if(!before||!after||unit->playingSlot.load()!=1)return 236;
        ev.clear();unit->process(ev,buffer,sr,bpm,duration*perSample,b,true,false,bar,0);
        for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn())return 237;if(m.isNoteOff()){if(sounding!=m.getNoteNumber())return 238;sounding=-1;}}
        if(sounding>=0||unit->retainedKeys.load()!=0)return 239;
    }
    std::cerr<<"[NativeGeometry] ARP fractional grid across all twelve divisions"<<std::endl;
    juce::String arpFractional="buffer,division_index,swing,bpm,expected_on,actual_on,actual_off,max_error_samples\n";
    for(int buffer:{32,127})for(int rate=0;rate<12;++rate)for(int swing:{0,25})
    {
        constexpr int sr=48000,duration=sr*3;const double bpm=137.13,perSample=bpm/(60.0*sr),dq=MotionArpSettings::quarters[rate];
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,rate,1,0,50};a.repeat=4;a.swing=swing;
        std::vector<int> expected;
        auto gridQ=[&](int g){return (g+(g%2?swing/100.0:0.0))*dq;};
        for(int g=0;gridQ(g)/perSample<duration;++g)for(int r=0;r<4;++r)
        {
            const double q=gridQ(g)+(gridQ(g+1)-gridQ(g))*r/4.0;const int n=(int)std::ceil((q-1e-9)/perSample);
            if(n<duration)expected.push_back(std::max(0,n));
        }
        juce::MidiBuffer ev;ev.ensureSize(65536);int on=0,off=0,maxError=0;bool sounding=false;
        for(int t=0;t<duration;t+=buffer)
        {
            const int size=std::min(buffer,duration-t);ev.clear();
            if(t==0)ev.addEvent(juce::MidiMessage::noteOn(3,60,(juce::uint8)100),0);
            unit->process(ev,size,sr,bpm,t*perSample,a,false,false,MotionArpPattern::factory(0),4,0);
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(event.samplePosition<0||event.samplePosition>=size||m.getChannel()!=3||m.getNoteNumber()!=60)return 240;
                if(m.isNoteOn())
                {
                    if(sounding||on>=(int)expected.size()){std::cerr<<"ARP fractional extra onset "<<buffer<<" "<<rate<<" "<<swing<<" at "<<t+event.samplePosition<<std::endl;return 241;}
                    const int error=std::abs(t+event.samplePosition-expected[on]);maxError=std::max(maxError,error);
                    if(error>1){std::cerr<<"ARP fractional onset "<<buffer<<" "<<rate<<" "<<swing<<" index "<<on<<" expected "<<expected[on]<<" actual "<<t+event.samplePosition<<std::endl;return 242;}
                    sounding=true;++on;
                }
                else{if(!sounding)return 243;sounding=false;++off;}
            }
        }
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(3,60),0);unit->process(ev,buffer,sr,bpm,duration*perSample,a,false,false,MotionArpPattern::factory(0),4,0);
        for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn())return 244;if(m.isNoteOff()){if(!sounding)return 245;sounding=false;++off;}}
        if(on!=(int)expected.size()||off!=on||sounding||unit->heldKeys.load()!=0){std::cerr<<"ARP fractional counts "<<buffer<<" "<<rate<<" "<<swing<<" expected "<<expected.size()<<" on "<<on<<" off "<<off<<std::endl;return 246;}
        arpFractional+=juce::String(buffer)+","+juce::String(rate)+","+juce::String(swing)+","+juce::String(bpm,2)+","+juce::String((int)expected.size())+","+juce::String(on)+","+juce::String(off)+","+juce::String(maxError)+"\n";
    }
    if(!dir.getChildFile("arp-fractional-grid.csv").replaceWithText(arpFractional))return 247;
    std::cerr<<"[NativeGeometry] SEQ piecewise tempo and gate precision"<<std::endl;
    juce::String tempoReport="buffer,swing,division,tempo_changes,expected_on,actual_on,actual_off,max_error_samples\n";
    for(int buffer:{32,64,127})for(int swing:{0,25})for(int rate:{2,3})
    {
        constexpr int sr=48000;
        const int segment=buffer*113,duration=segment*6;
        constexpr double tempos[]={120.0,137.13,60.0,199.99,90.5,120.0};
        std::array<double,7> starts{};for(int i=0;i<6;++i)starts[i+1]=starts[i]+segment*tempos[i]/(60.0*sr);
        const double dq=1.0/(1<<rate);
        auto gridQ=[&](int g){return (g+(g%2?swing/100.0:0.0))*dq;};
        std::vector<int> expected;
        for(int g=0;gridQ(g)<starts.back();++g)for(int r=0;r<4;++r)
        {
            const double q=gridQ(g)+(gridQ(g+1)-gridQ(g))*r/4.0;if(q>=starts.back())continue;
            int k=0;while(k<5&&q>=starts[k+1])++k;
            const int at=k*segment+std::max(0,(int)std::ceil((q-starts[k]-1e-9)/(tempos[k]/(60.0*sr))));
            if(at<duration)expected.push_back(at);
        }
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();
        MotionSeqSettings v;v.enabled=true;v.rate=rate;v.swing=swing;for(auto& x:v.steps){x.ratchet=4;x.gate=40;}
        juce::MidiBuffer ev;ev.ensureSize(65536);int on=0,off=0,maxError=0;bool sounding=false;
        for(int t=0;t<duration;t+=buffer)
        {
            int k=t/segment;const double q=starts[k]+(t-k*segment)*tempos[k]/(60.0*sr);ev.clear();if(t==0)ev.addEvent(juce::MidiMessage::noteOn(2,62,(juce::uint8)100),0);
            unit->process(ev,buffer,sr,tempos[k],q,v,false,false,4,0);
            for(auto event:ev){const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(event.samplePosition<0||event.samplePosition>=buffer||m.getChannel()!=2||m.getNoteNumber()!=62)return 248;
                if(m.isNoteOn()){if(sounding||on>=(int)expected.size())return 249;const int error=std::abs(t+event.samplePosition-expected[on]);maxError=std::max(maxError,error);if(error>1){std::cerr<<"SEQ tempo onset "<<buffer<<" "<<swing<<" "<<rate<<" expected "<<expected[on]<<" actual "<<t+event.samplePosition<<std::endl;return 250;}sounding=true;++on;}
                else{if(!sounding)return 251;sounding=false;++off;}}
        }
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(2,62),0);unit->process(ev,buffer,sr,tempos[5],starts.back(),v,false,false,4,0);
        for(auto event:ev){if(event.getMessage().isNoteOn())return 252;if(event.getMessage().isNoteOff()){if(!sounding)return 253;sounding=false;++off;}}
        if(on!=(int)expected.size()||off!=on||sounding||unit->retainedKeys.load()!=0){std::cerr<<"SEQ tempo counts "<<buffer<<" "<<swing<<" "<<rate<<" expected "<<expected.size()<<" on "<<on<<" off "<<off<<std::endl;return 254;}
        tempoReport+=juce::String(buffer)+","+juce::String(swing)+","+juce::String(1<<(rate+2))+",5,"+juce::String((int)expected.size())+","+juce::String(on)+","+juce::String(off)+","+juce::String(maxError)+"\n";
    }
    if(!dir.getChildFile("seq-tempo-transitions.csv").replaceWithText(tempoReport))return 255;
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;for(auto& x:v.steps){x.ratchet=4;x.gate=100;}
        juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::controllerEvent(2,64,127),0);ev.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);ev.addEvent(juce::MidiMessage::noteOff(2,60),20);
        unit->process(ev,500,48000,120,0,v,false,false,4,0);if(unit->retainedKeys.load()!=1)return 256;
        ev.clear();unit->process(ev,2000,48000,60,500.0/24000,v,false,false,4,0);for(auto event:ev)if(event.getMessage().isNoteOnOrOff())return 257;
        ev.clear();unit->process(ev,100,48000,60,1500.0/24000,v,false,false,4,0);
        int ons=0,offs=0;for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOnOrOff()&&event.samplePosition!=0)return 258;if(m.isNoteOn())++ons;if(m.isNoteOff())++offs;}if(ons!=1||offs!=1)return 259;
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(2,64,0),17);unit->process(ev,100,48000,60,1500.0/24000+100.0/48000,v,false,false,4,0);
        offs=0;for(auto event:ev){if(event.getMessage().isNoteOn())return 260;if(event.getMessage().isNoteOff()){if(event.samplePosition!=17)return 261;++offs;}}if(offs!=1||unit->retainedKeys.load()!=0)return 262;
    }
    std::cerr<<"[NativeGeometry] processor ARP SEQ BYPASS transitions"<<std::endl;
    for(int channel:{1,8,16})for(bool startArp:{false,true})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,6000);proc->setSync({true,12000,44,16});
        MotionArpSettings arp{startArp,4,1,0,100};MotionSeqSettings seq;seq.enabled=!startArp;for(auto& step:seq.steps){step.pitch=7;step.gate=100;}
        proc->setArp(arp);proc->setSeq(seq);
        juce::AudioBuffer<float> audio(1,6000);juce::MidiBuffer ev;
        ev.addEvent(juce::MidiMessage::controllerEvent(channel,64,127),0);ev.addEvent(juce::MidiMessage::noteOn(channel,60,(juce::uint8)100),0);
        proc->processBlock(audio,ev);int on=0;for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(m.getChannel()!=channel||m.getNoteNumber()!=(startArp?60:67))return 263;++on;}}if(on!=1)return 264;
        arp.enabled=!startArp;seq.enabled=startArp;proc->setArp(arp);proc->setSeq(seq);
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(channel,64,127),0);ev.addEvent(juce::MidiMessage::noteOn(channel,62,(juce::uint8)100),0);proc->processBlock(audio,ev);
        on=0;for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(m.getChannel()!=channel||m.getNoteNumber()!=(startArp?69:62))return 265;++on;}}if(on!=1)return 266;
        if(startArp?proc->arpEngine.heldKeys.load()!=0:proc->seqEngine.retainedKeys.load()!=0)return 267;
        proc->performance.setBypass(true);ev.clear();proc->processBlock(audio,ev);for(auto event:ev)if(event.getMessage().isNoteOn())return 268;
        if(proc->arpEngine.heldKeys.load()!=0||proc->seqEngine.retainedKeys.load()!=0||proc->globalEngine.allocatedVoices()!=0)return 269;
        proc->performance.setBypass(false);ev.clear();proc->processBlock(audio,ev);for(auto event:ev)if(event.getMessage().isNoteOn())return 270;
    }
    std::cerr<<"[NativeGeometry] physical sustain across engine activation"<<std::endl;
    for(int channel:{1,8,16})for(int source:{0,1,2})for(int destination:{1,2})
    {
        if(source==destination)continue;
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,6000);proc->setSync({true,12000,44,16});
        MotionArpSettings arp{source==1,4,1,0,50};MotionSeqSettings seq;seq.enabled=source==2;for(auto& x:seq.steps){x.pitch=7;x.gate=50;}
        proc->setArp(arp);proc->setSeq(seq);
        juce::AudioBuffer<float> audio(1,6000);juce::MidiBuffer ev;
        ev.addEvent(juce::MidiMessage::controllerEvent(channel,64,127),0);proc->processBlock(audio,ev);
        arp.enabled=destination==1;seq.enabled=destination==2;proc->setArp(arp);proc->setSeq(seq);
        ev.clear();ev.addEvent(juce::MidiMessage::noteOn(channel,60,(juce::uint8)100),0);ev.addEvent(juce::MidiMessage::noteOff(channel,60),20);
        proc->processBlock(audio,ev);
        auto retained=[&](){return destination==1?proc->arpEngine.heldKeys.load():proc->seqEngine.retainedKeys.load();};
        if(retained()!=1){std::cerr<<"Sustain activation source "<<source<<" dest "<<destination<<" channel "<<channel<<std::endl;return 271;}
        int ons=0;for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(m.getChannel()!=channel||m.getNoteNumber()!=(destination==1?60:67))return 272;++ons;}if(m.isController()&&m.getControllerNumber()==64&&m.getControllerValue()>=64)return 273;}
        if(ons!=1)return 274;
        ev.clear();proc->processBlock(audio,ev);ons=0;for(auto event:ev)if(event.getMessage().isNoteOn())++ons;if(ons!=1||retained()!=1)return 275;
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(channel,64,0),0);proc->processBlock(audio,ev);
        if(retained()!=0||proc->globalEngine.allocatedVoices()!=0)return 276;
        for(auto event:ev)if(event.getMessage().isNoteOn())return 277;
    }
    std::cerr<<"[NativeGeometry] engine cleanup isolation with sounding notes"<<std::endl;
    for(bool startArp:{false,true})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,256);proc->setSync({true,12000,44,16});
        MotionArpSettings arp{startArp,4,1,0,100};MotionSeqSettings seq;seq.enabled=!startArp;for(auto& x:seq.steps){x.pitch=7;x.gate=100;}
        proc->setArp(arp);proc->setSeq(seq);
        juce::AudioBuffer<float> audio(1,256);juce::MidiBuffer ev;ev.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);proc->processBlock(audio,ev);
        arp.enabled=!startArp;seq.enabled=startArp;proc->setArp(arp);proc->setSeq(seq);
        ev.clear();ev.addEvent(juce::MidiMessage::noteOn(2,62,(juce::uint8)100),17);proc->processBlock(audio,ev);
        bool cleanup=false;for(auto event:ev){const auto m=event.getMessage();if(m.getChannel()==2&&(m.isAllSoundOff()||m.isNoteOff())&&event.samplePosition==0)cleanup=true;if(m.isNoteOn())return 278;}
        if(!cleanup||proc->globalEngine.allocatedVoices()!=0||(startArp?proc->seqEngine.retainedKeys.load():proc->arpEngine.heldKeys.load())!=1)return 279;
        proc->performance.setBypass(true);ev.clear();proc->processBlock(audio,ev);if(proc->globalEngine.allocatedVoices()!=0||proc->seqEngine.retainedKeys.load()!=0||proc->arpEngine.heldKeys.load()!=0)return 280;
    }
    std::cerr<<"[NativeGeometry] SEQ 60-second combined endurance"<<std::endl;
    juce::String seqEndurance="buffer_samples,simulated_seconds,blocks,mean_us,max_us,over_budget,note_on,note_off,slot_switches,remaining_voices\n";
    for(int buffer:{32,64})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,buffer);proc->setSync({true,12000,44,16});
        auto bank=motionDefaultSeqBank();for(int slot=0;slot<16;++slot){auto& p=bank[slot];p=MotionSeqSettings{};p.slot=slot;for(auto& step:p.steps){step.pitch=slot%12;step.ratchet=4;step.gate=50;}}
        auto v=bank[0];v.enabled=true;proc->setSeqConfiguration(v,bank);
        juce::AudioBuffer<float> audio(1,buffer);juce::MidiBuffer ev;ev.ensureSize(65536);
        constexpr int duration=60*48000,bar=4*24000;int on=0,off=0,late=0,blocks=0,requested=0,switches=0,previous=0;double sum=0,peak=0;int sounding=-1;
        for(int t=0;t<duration;t+=buffer)
        {
            const int desired=std::min(29,(t+12000)/bar)%16;if(desired!=requested){requested=desired;proc->selectSeqSlot(requested);}
            ev.clear();if(t==0){ev.addEvent(juce::MidiMessage::controllerEvent(16,64,127),0);for(int ch=1;ch<=16;++ch)for(int note=36;note<68;++note)ev.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)100),0);}
            if(t==buffer)for(int ch=1;ch<=15;++ch)ev.addEvent(juce::MidiMessage::allNotesOff(ch),0);
            if(t==buffer*2)for(int note=36;note<68;++note)ev.addEvent(juce::MidiMessage::noteOff(16,note),0);
            auto begin=juce::Time::getMillisecondCounterHiRes();proc->processBlock(audio,ev);const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);if(us>buffer*1000000.0/48000)++late;++blocks;
            const int playing=proc->seqEngine.playingSlot.load();if(playing!=previous){++switches;previous=playing;}
            for(auto event:ev){const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;if(event.samplePosition<0||event.samplePosition>=buffer||m.getChannel()!=16){std::cerr<<"SEQ endurance 213 buffer "<<buffer<<" block "<<t<<" sample "<<event.samplePosition<<" channel "<<m.getChannel()<<std::endl;return 213;}
                if(m.isNoteOn()){const int phase=std::min(29,(t+event.samplePosition)/bar);if(sounding>=0||m.getNoteNumber()!=67+(phase%16)%12){std::cerr<<"SEQ endurance 214 buffer "<<buffer<<" block "<<t<<" sample "<<event.samplePosition<<" expected "<<67+(phase%16)%12<<" actual "<<m.getNoteNumber()<<" sounding "<<sounding<<" slot "<<playing<<std::endl;return 214;}sounding=m.getNoteNumber();++on;}
                else{if(sounding!=m.getNoteNumber()){std::cerr<<"SEQ endurance 215 buffer "<<buffer<<" block "<<t<<" sounding "<<sounding<<" off "<<m.getNoteNumber()<<std::endl;return 215;}sounding=-1;++off;}}
        }
        if(on!=1920||off!=1920||switches!=29||sounding>=0||proc->globalEngine.allocatedVoices()!=0||proc->seqEngine.retainedKeys.load()!=32){std::cerr<<"SEQ endurance 216 buffer "<<buffer<<" on "<<on<<" off "<<off<<" switches "<<switches<<" sounding "<<sounding<<" voices "<<proc->globalEngine.allocatedVoices()<<" retained "<<proc->seqEngine.retainedKeys.load()<<std::endl;return 216;}
        ev.clear();ev.addEvent(juce::MidiMessage::controllerEvent(16,64,0),0);proc->processBlock(audio,ev);if(proc->seqEngine.retainedKeys.load()!=0||proc->globalEngine.allocatedVoices()!=0){std::cerr<<"SEQ endurance 217 buffer "<<buffer<<" retained "<<proc->seqEngine.retainedKeys.load()<<" voices "<<proc->globalEngine.allocatedVoices()<<std::endl;return 217;}
        for(auto event:ev)if(event.getMessage().isNoteOn()){std::cerr<<"SEQ endurance 218 unexpected note after pedal release buffer "<<buffer<<std::endl;return 218;}
        seqEndurance+=juce::String(buffer)+",60,"+juce::String(blocks)+","+juce::String(sum/blocks,3)+","+juce::String(peak,3)+","+juce::String(late)+","+juce::String(on)+","+juce::String(off)+","+juce::String(switches)+","+juce::String(proc->globalEngine.allocatedVoices())+"\n";
    }
    if(!dir.getChildFile("seq-endurance.csv").replaceWithText(seqEndurance))return 219;
    juce::String seqTiming="buffer_samples,blocks,mean_us,max_us,over_budget,note_on,note_off\n";
    for(int buffer:{32,64,128,256,512,1024,2048})
    {
        auto proc=std::make_unique<MotionProcessor>();proc->prepareToPlay(48000,buffer);proc->setSync({true,12000,44,16});
        MotionSeqSettings v;v.enabled=true;for(auto& step:v.steps){step.ratchet=4;step.gate=50;}proc->setSeq(v);
        juce::AudioBuffer<float> audio(1,buffer);juce::MidiBuffer ev;ev.ensureSize(65536);int blocks=0,on=0,off=0,late=0;double sum=0,peak=0;bool sounding=false;
        constexpr int duration=240000;
        for(int t=0;t<duration;t+=buffer)
        {
            const int size=std::min(buffer,duration-t);audio.setSize(1,size,false,false,true);ev.clear();
            if(t==0)for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)ev.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
            auto begin=juce::Time::getMillisecondCounterHiRes();proc->processBlock(audio,ev);const double us=(juce::Time::getMillisecondCounterHiRes()-begin)*1000.0;sum+=us;peak=std::max(peak,us);if(us>size*1000000.0/48000)++late;++blocks;
            for(auto event:ev){const auto m=event.getMessage();if(m.isNoteOn()){if(sounding)return 201;sounding=true;++on;}if(m.isNoteOff()){if(!sounding)return 202;sounding=false;++off;}}
        }
        if(on!=160||off!=160||sounding||proc->globalEngine.allocatedVoices()!=0)return 203;
        seqTiming+=juce::String(buffer)+","+juce::String(blocks)+","+juce::String(sum/blocks,3)+","+juce::String(peak,3)+","+juce::String(late)+","+juce::String(on)+","+juce::String(off)+"\n";
    }
    if(!dir.getChildFile("seq-timing.csv").replaceWithText(seqTiming))return 204;
    std::cerr<<"[NativeGeometry] editor and presets"<<std::endl;
    auto visualProcessorStorage=std::make_unique<MotionProcessor>();auto& visualProcessor=*visualProcessorStorage;
    auto headerDirectory=dir.getChildFile("test-header-"+juce::Uuid().toString());
    juce::String workflowReport;
    {
        auto headerEditorStorage=std::make_unique<MotionEditor>(visualProcessor,headerDirectory);auto& headerEditor=*headerEditorStorage;
        if(!headerEditor.qualifyMacroRouting(workflowReport)){std::cerr<<workflowReport.toStdString();return 65;}
        if(!headerEditor.qualifyMatrixWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 70;}
        if(!headerEditor.qualifyArpDynamics(workflowReport)){std::cerr<<workflowReport.toStdString();return 115;}
        if(!headerEditor.qualifyArpPatternWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 121;}
        if(!headerEditor.qualifyAdvancedPattern(workflowReport)){std::cerr<<workflowReport.toStdString();return 134;}
        if(!headerEditor.qualifySeqNamedWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 205;}
        if(!headerEditor.qualifySeqBankWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 195;}
        if(!headerEditor.qualifySeqWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 174;}
        if(!headerEditor.qualifyWorkflow(workflowReport)){std::cerr<<workflowReport.toStdString();return 14;}
    }
    {
        auto liveProcessor=std::make_unique<MotionProcessor>();
        auto liveEditor=std::make_unique<MotionEditor>(*liveProcessor,headerDirectory);
        if(!liveEditor->qualifyLiveSeqPreset(workflowReport)){std::cerr<<workflowReport.toStdString();return 220;}
        if(!liveEditor->qualifyLiveArpPreset(workflowReport)){std::cerr<<workflowReport.toStdString();return 154;}
        if(!liveEditor->qualifyLivePreset(workflowReport)){std::cerr<<workflowReport.toStdString();return 81;}
    }
    if(!headerDirectory.deleteRecursively())return 17;
    std::cerr<<"[NativeGeometry] native capture setup"<<std::endl;
    auto captureProcessorStorage=std::make_unique<MotionProcessor>();auto& captureProcessor=*captureProcessorStorage;
    auto editorStorage=std::make_unique<MotionEditor>(captureProcessor);auto& editor=*editorStorage;
    if(!editor.qualifyMenus(dir,workflowReport)){std::cerr<<workflowReport.toStdString();return 18;}
    auto isolated=dir.getChildFile("test-presets-"+juce::Uuid().toString());
    {
        auto storageStorage=std::make_unique<MotionPresetBrowser>(isolated);auto& storage=*storageStorage;
        if(!storage.qualifyStorage(workflowReport)){std::cerr<<workflowReport.toStdString();return 15;}
    }
    if(!isolated.deleteRecursively())return 16;
    const int widths[]={900,1200,1500,1800,1280,850};
    const int heights[]={562,750,937,1125,720,530};
    const char* labels[]={"75","100","125","150","13inch-model","minimum"};
    const int scales[]={75,100,125,150,100,75};
    // Real processor MIDI events feed populated QA views, never production demo notes.
    captureProcessor.prepareToPlay(48000,4800);
    juce::AudioBuffer<float> captureAudio(1,4800);
    for(int i=0;i<64;++i)
    {
        juce::MidiBuffer events;
        if(i%3==0)events.addEvent(juce::MidiMessage::noteOn(1+i%4,48+(i*7)%25,(juce::uint8)(55+i%65)),100);
        if(i%3==1)events.addEvent(juce::MidiMessage::noteOff(1+(i-1)%4,48+((i-1)*7)%25),200);
        captureProcessor.processBlock(captureAudio,events);
    }
    std::cerr<<"[NativeGeometry] native main and preset captures"<<std::endl;
    int total=0;
    for(int i=0;i<6;++i)for(bool fr:{true,false})for(bool lib:{false,true})
    {
        juce::String report;
        const auto name=juce::String(labels[i])+"-"+(fr?"fr":"en")+"-"+(lib?"presets":"main");
        if(!editor.qualifyUI(widths[i],heights[i],fr,lib,report,scales[i]))
        {std::cerr<<name.toStdString()<<": "<<report.toStdString();return 3;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());
        if(!motionHasVisibleContent(image))return 22;
        auto file=dir.getChildFile(name+".png");
        {
            juce::FileOutputStream stream(file);
            if(!stream.openedOk())return 4;
            juce::PNGImageFormat png;
            if(!png.writeImageToStream(image,stream))return 5;
            stream.flush();
            if(stream.getStatus().failed())return 23;
        }
        const auto decoded=juce::ImageFileFormat::loadFrom(file);
        if(decoded.getBounds()!=image.getBounds()||!motionHasVisibleContent(decoded))return 24;
        ++total;
    }
    for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;
        captureProcessor.performance.setDestination(0,0,12,100,1);
        captureProcessor.performance.setDestination(0,1,0,127,2);
        if(!editor.qualifyMatrix(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 71;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());
        if(!motionHasVisibleContent(image))return 72;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-matrix.png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 73;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 74;
    }
    captureProcessor.setArp({true,4,3,0,70});
    for(int i=0;i<64;++i)
    {
        juce::MidiBuffer events;
        if(i==0)for(int note:{48,52,55})events.addEvent(juce::MidiMessage::noteOn(1,note,(juce::uint8)100),0);
        captureProcessor.processBlock(captureAudio,events);
    }
    for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;
        if(!editor.qualifyArp(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 88;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 89;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-arp.png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 90;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 91;
    }
    {auto a=captureProcessor.arpSettings();a.pattern=2;captureProcessor.setArp(a);auto pattern=captureProcessor.arpPattern(2);pattern.length=32;captureProcessor.setArpPattern(2,pattern);}
    for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;if(!editor.qualifyArp(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 122;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 123;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-arp-pattern32.png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 124;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 125;
    }
    for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;if(!editor.qualifyArpEditor(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 135;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 136;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-arp-editor.png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 137;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 138;
    }
    {MotionSeqSettings v;v.enabled=true;for(int i=0;i<16;++i){v.steps[i].on=i%3!=1;v.steps[i].pitch=(i%5)*3;v.steps[i].velocity=60+i*4;v.steps[i].gate=40+i*3;v.steps[i].probability=i%5==0?50:100;v.steps[i].ratchet=1+i%4;}v.swing=20;v.slot=3;captureProcessor.setSeq(v);}
    for(int i=0;i<16;++i){juce::MidiBuffer events;if(i==0)events.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);captureProcessor.processBlock(captureAudio,events);}
    for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;if(!editor.qualifySeq(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 175;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 176;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-seq.png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 177;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 178;
    }
    {juce::String report;if(!editor.qualifyChordPresetWorkflow(report)){std::cerr<<report.toStdString();return 305;}}
    {auto a=captureProcessor.arpSettings();a.enabled=false;captureProcessor.setArp(a);auto s=captureProcessor.seqSettings();s.enabled=false;captureProcessor.setSeq(s);}
    for(int mode=0;mode<2;++mode)for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        captureProcessor.setChord({true,14,1,1,mode?1:0,2,false});juce::String report;
        if(!editor.qualifyChord(widths[i],heights[i],fr,report,scales[i])){std::cerr<<"Chord geometry: "<<report.toStdString();return 301;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 302;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+(mode?"-chord-progression.png":"-chord-library.png"));
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 303;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 304;
    }
    // Inspect native routing-specific geometry at every supported test size and language.
    for(int route:{1,2})for(int i=0;i<6;++i)for(bool fr:{true,false}){
        MotionChordSettings chord{true,14,1,1};chord.route=route;captureProcessor.setChord(chord);
        auto a=captureProcessor.arpSettings();a.enabled=route==1;captureProcessor.setArp(a);
        auto s=captureProcessor.seqSettings();s.enabled=route==2;captureProcessor.setSeq(s);
        juce::String report;if(!editor.qualifyChord(widths[i],heights[i],fr,report,scales[i])){std::cerr<<report.toStdString();return 306;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 307;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+(route==1?"-chord-arp.png":"-seq-chord.png"));
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 308;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 309;
    }
    for(int page=4;page<=6;++page)for(int i=0;i<6;++i)for(bool fr:{true,false})
    {
        juce::String report;if(!editor.qualifyAux(page,widths[i],heights[i],fr,report,scales[i])){std::cerr<<"Aux "<<page<<": "<<report.toStdString();return 310;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());if(!motionHasVisibleContent(image))return 311;
        auto file=dir.getChildFile(juce::String(labels[i])+"-"+(fr?"fr":"en")+"-module-"+juce::String(page)+".png");
        {juce::FileOutputStream stream(file);juce::PNGImageFormat png;if(!stream.openedOk()||!png.writeImageToStream(image,stream))return 312;stream.flush();}
        if(!motionHasVisibleContent(juce::ImageFileFormat::loadFrom(file)))return 313;
    }
    for(int i=0;i<6;++i)for(bool fr:{true,false}){juce::String report;if(!editor.qualifyUI(widths[i],heights[i],fr,false,report,scales[i])||!editor.qualifyAllTabsWorkflow(report)){std::cerr<<"All tabs workflow "<<labels[i]<<" "<<(fr?"FR":"EN")<<": "<<report.toStdString();return 314;}}
    std::cout<<"All seven tab callbacks qualified at six sizes in FR/EN (84 page visits minimum)\n";
    std::cout<<"Native child geometry checks and PNG captures: "<<total<<"; plus 12 matrix and 4 context-menu item-render images\n";
    return total==24?0:6;
}
