#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;auto p=std::make_unique<MotionProcessor>();unsigned cases=0;
 for(auto preset:motionChordPresets)for(bool french:{false,true})for(int scale:{75,100,125,150}){
 juce::XmlElement legacy("MidiMotionState");legacy.setAttribute("chord",int(preset.settings.pack()));legacy.setAttribute("language",french?"fr":"en");legacy.setAttribute("scale",scale);
 juce::MemoryBlock state;juce::AudioProcessor::copyXmlToBinary(legacy,state);
 p->outputFeelWord.store(3|(2<<4)|(12<<8));auto dirty=preset.settings;dirty.humanizeAmount=32;dirty.strumGateChoice=3;p->setChord(dirty);p->setStateInformation(state.getData(),int(state.getSize()));
 auto c=p->chordSettings();if(p->outputFeelWord.load()!=0||c.pack()!=preset.settings.pack()||c.humanizeAmount!=8||c.strumGateChoice!=1||p->french.load()!=french||p->uiScale.load()!=scale)return 1;
 for(int route:p->chordLearn.snapshot())if(route!=-1)return 2;
 ++cases;
 }
 juce::XmlElement invalid("MidiMotionState");invalid.setAttribute("chord",-1);invalid.setAttribute("chordHumanizeAmount",999);invalid.setAttribute("strumGateChoice",-999);invalid.setAttribute("scale",999);invalid.setAttribute("channel",99);
 juce::MemoryBlock state;juce::AudioProcessor::copyXmlToBinary(invalid,state);p->setStateInformation(state.getData(),int(state.getSize()));
 auto c=p->chordSettings();if(c.humanizeAmount!=32||c.strumGateChoice!=0||p->uiScale.load()!=100||p->channel.load()!=16||c.type>15||c.inversion>4||c.voicing>5||c.progression>8||c.tonic>11||c.route>2)return 3;
 // Explicit legacy schema with established macro/transport settings and no new output-feel field.
 juce::XmlElement legacyFull("MidiMotionState");legacyFull.setAttribute("language","en");legacyFull.setAttribute("channel",9);legacyFull.setAttribute("scale",125);legacyFull.setAttribute("macro0",77);legacyFull.setAttribute("route0",74);legacyFull.setAttribute("internal",true);legacyFull.setAttribute("bpm100",13750);legacyFull.setAttribute("signature",44);legacyFull.setAttribute("division",16);
 p->outputFeelWord.store(5|(6<<4)|(32<<8));juce::AudioProcessor::copyXmlToBinary(legacyFull,state);p->setStateInformation(state.getData(),int(state.getSize()));
 if(p->outputFeelWord.load()!=0||p->channel.load()!=9||p->french.load()||p->uiScale.load()!=125||p->performance.values[0].load()!=77||p->performance.routes[0].load()!=74||p->internalBpm.load()!=13750||!p->internalSync.load())return 5;
 legacyFull.setAttribute("outputFeel",5|(6<<4)|(32<<8));juce::AudioProcessor::copyXmlToBinary(legacyFull,state);p->setStateInformation(state.getData(),int(state.getSize()));if(p->outputFeelWord.load()!=(5|(6<<4)|(32<<8)))return 6;
 juce::MemoryBlock roundtrip;p->getStateInformation(roundtrip);p->outputFeelWord.store(0);p->setStateInformation(roundtrip.getData(),int(roundtrip.getSize()));if(p->outputFeelWord.load()!=(5|(6<<4)|(32<<8)))return 7;
 legacyFull.setAttribute("outputFeel",-1);juce::AudioProcessor::copyXmlToBinary(legacyFull,state);p->setStateInformation(state.getData(),int(state.getSize()));if(p->outputFeelWord.load()!=0)return 8;
 auto expected=p->chordSettings().pack();juce::XmlElement wrong("UnrelatedState");wrong.setAttribute("chord",0);juce::AudioProcessor::copyXmlToBinary(wrong,state);p->setStateInformation(state.getData(),int(state.getSize()));if(p->chordSettings().pack()!=expected)return 4;
 std::cout<<cases<<" legacy project cases plus invalid-state guards\n";return 0;
}
