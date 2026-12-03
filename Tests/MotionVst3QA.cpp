#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
int main(int argc,char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc!=2){std::cerr<<"VST3 path required\n";return 1;}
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
    if(!on||audio.getMagnitude(0,256)!=0.0f){std::cerr<<"VST3 note-on / silent output mismatch\n";return 7;}
    midi.clear();midi.addEvent(juce::MidiMessage::noteOff(1,60),37);plugin->processBlock(audio,midi);
    bool off=false;for(auto event:midi)off|=event.getMessage().isNoteOff()&&event.getMessage().getNoteNumber()==60&&event.samplePosition==37;
    if(!off){std::cerr<<"VST3 missing note-off\n";return 8;}
    plugin->releaseResources();
    std::cout<<"Native VST3 scan, instantiate, instrument category, stereo silence, MIDI on/off passed\n";
    return 0;
}
