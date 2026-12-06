#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
// Check actual samples, including NaNs, without trusting the buffer's isClear hint.
static bool motionIsSilent(const juce::AudioBuffer<float>& audio) noexcept
{
    for(int channel=0;channel<audio.getNumChannels();++channel)
        for(int sample=0;sample<audio.getNumSamples();++sample)
            if(audio.getReadPointer(channel)[sample]!=0.0f)return false;
    return true;
}

int main(int argc,char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc!=2&&argc!=3){std::cerr<<"VST3 path required [fresh]\n";return 1;}
    const bool freshMode=argc==3&&juce::String(argv[2])=="fresh";
    const juce::File file(juce::String::fromUTF8(argv[1]));
    if(!file.isDirectory()){std::cerr<<"Missing bundle: "<<file.getFullPathName()<<std::endl;return 2;}
    juce::AudioPluginFormatManager manager;
    manager.addFormat(new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> types;
    manager.getFormat(0)->findAllTypesForFile(types,file.getFullPathName());
    if(types.size()!=1){std::cerr<<"VST3 scanned classes: "<<types.size()<<std::endl;return 3;}
    if(!types[0]->isInstrument){std::cerr<<"Missing instrument category\n";return 4;}
    juce::String error;auto plugin=manager.createPluginInstance(*types[0],48000,256,error);
    if(!plugin){std::cerr<<error.toStdString()<<std::endl;return 5;}
    if(!plugin->acceptsMidi()||!plugin->producesMidi()||plugin->getTotalNumInputChannels()!=0||plugin->getTotalNumOutputChannels()!=2)
    {std::cerr<<"VST3 bus mismatch MIDI "<<plugin->acceptsMidi()<<"/"<<plugin->producesMidi()<<" audio "<<plugin->getTotalNumInputChannels()<<"/"<<plugin->getTotalNumOutputChannels()<<std::endl;return 6;}
    plugin->prepareToPlay(48000,256);
    juce::AudioBuffer<float> audio(2,256);audio.clear();juce::MidiBuffer midi;
    for(int c=0;c<2;++c)audio.setSample(c,0,.5f);
    midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),17);
    plugin->processBlock(audio,midi);
    bool on=false;for(auto event:midi)on|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==60&&event.samplePosition==17;
    if(!on||!motionIsSilent(audio)){std::cerr<<"VST3 note-on / silent output mismatch\n";return 7;}
    midi.clear();midi.addEvent(juce::MidiMessage::noteOff(1,60),37);plugin->processBlock(audio,midi);
    bool off=false;for(auto event:midi)off|=event.getMessage().isNoteOff()&&event.getMessage().getNoteNumber()==60&&event.samplePosition==37;
    if(!off){std::cerr<<"VST3 missing note-off\n";return 8;}
    plugin->releaseResources();
    juce::MemoryBlock initial;plugin->getStateInformation(initial);
    int scenarios=0,events=0;
    for(double rate:{44100.0,48000.0,88200.0,96000.0,192000.0})for(int buffer:{32,64,127,128,256,512,1024,2048})
    {
        std::unique_ptr<juce::AudioPluginInstance> fresh;
        if(freshMode){fresh=manager.createPluginInstance(*types[0],rate,buffer,error);if(!fresh){std::cerr<<error.toStdString();return 15;}}
        auto* current=freshMode?fresh.get():plugin.get();
        current->setStateInformation(initial.getData(),(int)initial.getSize());
        current->prepareToPlay(rate,buffer);
        juce::AudioBuffer<float> block(2,buffer);
        for(int channel=1;channel<=16;++channel)
        {
            const int note=40+channel;
            for(int phase=0;phase<2;++phase)
            {
                block.clear();for(int c=0;c<2;++c)block.setSample(c,0,.5f);
                midi.clear();const int pos=phase?buffer-1:buffer/2;
                midi.addEvent(phase?juce::MidiMessage::noteOff(channel,note):juce::MidiMessage::noteOn(channel,note,(juce::uint8)100),pos);
                current->processBlock(block,midi);
                int matched=0,notes=0;
                for(auto event:midi)
                {
                    const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;++notes;
                    if(m.getChannel()==channel&&m.getNoteNumber()==note&&event.samplePosition==pos&&(phase?m.isNoteOff():m.isNoteOn()))++matched;
                }
                if(matched!=1||notes!=1||!motionIsSilent(block))
                {std::cerr<<"VST3 matrix rate "<<rate<<" buffer "<<buffer<<" channel "<<channel<<" phase "<<phase<<" matches "<<matched<<" notes "<<notes<<" L "<<block.getMagnitude(0,0,buffer)<<" R "<<block.getMagnitude(1,0,buffer)<<std::endl;return 9;}
                ++events;
            }
        }
        ++scenarios;current->releaseResources();
    }
    std::cout<<(freshMode?"Fresh instance: ":"Reconfigured instance: ")<<"VST3 matrix scenarios "<<scenarios<<", MIDI events "<<events<<", silence and state reload passed\n";
    std::vector<std::unique_ptr<juce::AudioPluginInstance>> instances;
    for(int i=0;i<8;++i)
    {
        auto instance=manager.createPluginInstance(*types[0],48000,128,error);
        if(!instance){std::cerr<<"Multi-instance "<<i<<" "<<error<<std::endl;return 10;}
        instance->prepareToPlay(48000,128);instances.push_back(std::move(instance));
    }
    juce::AudioBuffer<float> block(2,128);
    for(int cycle=0;cycle<64;++cycle)for(int i=0;i<8;++i)
    {
        const int ch=i+1,note=48+i;auto& instance=*instances[i];midi.clear();block.clear();
        midi.addEvent(juce::MidiMessage::noteOn(ch,note,(juce::uint8)100),i);
        instance.processBlock(block,midi);
        int matched=0;for(auto ev:midi)if(ev.getMessage().isNoteOn()){if(ev.getMessage().getNoteNumber()!=note||ev.getMessage().getChannel()!=ch||ev.samplePosition!=i)return 11;++matched;}
        if(matched!=1||!motionIsSilent(block))return 12;
        midi.clear();midi.addEvent(juce::MidiMessage::noteOff(ch,note),127);instance.processBlock(block,midi);
        matched=0;for(auto ev:midi)if(ev.getMessage().isNoteOff()){if(ev.getMessage().getNoteNumber()!=note||ev.getMessage().getChannel()!=ch||ev.samplePosition!=127)return 13;++matched;}
        if(matched!=1)return 14;
    }
    for(auto& instance:instances)instance->releaseResources();
    std::cout<<"Eight native instances, 1024 independently routed note events\n";
    std::cout<<"Native VST3 scan, instantiate, instrument category, stereo silence, MIDI on/off passed\n";
    return 0;
}
