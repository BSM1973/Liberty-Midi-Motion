#include "../Source/Plugin.cpp"
#include <iostream>
int main(int argc,char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc!=2)return 1;
    auto dir=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[1]));
    if(!dir.createDirectory().wasOk())return 2;
    MotionProcessor processor;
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
    juce::MemoryBlock state;processor.getStateInformation(state);MotionProcessor restored;restored.setStateInformation(state.getData(),(int)state.getSize());
    if(restored.performance.values[1].load()!=77||restored.performance.routes[1].load()!=458)return 11;
    MotionProcessor visualProcessor;
    MotionEditor editor(visualProcessor);
    const int widths[]={900,1200,1500,1800,1280,850};
    const int heights[]={562,750,937,1125,720,530};
    const char* labels[]={"75","100","125","150","13inch-model","minimum"};
    int total=0;
    for(int i=0;i<6;++i)for(bool fr:{true,false})for(bool lib:{false,true})
    {
        juce::String report;
        const auto name=juce::String(labels[i])+"-"+(fr?"fr":"en")+"-"+(lib?"presets":"main");
        if(!editor.qualifyUI(widths[i],heights[i],fr,lib,report))
        {std::cerr<<name.toStdString()<<": "<<report.toStdString();return 3;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());
        juce::FileOutputStream stream(dir.getChildFile(name+".png"));
        if(!stream.openedOk())return 4;
        juce::PNGImageFormat png;
        if(!png.writeImageToStream(image,stream))return 5;
        ++total;
    }
    std::cout<<"Native child geometry checks and PNG captures: "<<total<<"\n";
    return total==24?0:6;
}
