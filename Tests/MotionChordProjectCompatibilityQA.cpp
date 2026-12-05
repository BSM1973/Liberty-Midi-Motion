#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;auto p=std::make_unique<MotionProcessor>();unsigned cases=0;
 for(auto preset:motionChordPresets)for(bool french:{false,true})for(int scale:{75,100,125,150}){
 juce::XmlElement legacy("MidiMotionState");legacy.setAttribute("chord",int(preset.settings.pack()));legacy.setAttribute("language",french?"fr":"en");legacy.setAttribute("scale",scale);
 juce::MemoryBlock state;juce::AudioProcessor::copyXmlToBinary(legacy,state);
 auto dirty=preset.settings;dirty.humanizeAmount=32;dirty.strumGateChoice=3;p->setChord(dirty);p->setStateInformation(state.getData(),int(state.getSize()));
 auto c=p->chordSettings();if(c.pack()!=preset.settings.pack()||c.humanizeAmount!=8||c.strumGateChoice!=1||p->french.load()!=french||p->uiScale.load()!=scale)return 1;
 for(int route:p->chordLearn.snapshot())if(route!=-1)return 2;
 ++cases;
 }
 juce::XmlElement invalid("MidiMotionState");invalid.setAttribute("chord",-1);invalid.setAttribute("chordHumanizeAmount",999);invalid.setAttribute("strumGateChoice",-999);invalid.setAttribute("scale",999);invalid.setAttribute("channel",99);
 juce::MemoryBlock state;juce::AudioProcessor::copyXmlToBinary(invalid,state);p->setStateInformation(state.getData(),int(state.getSize()));
 auto c=p->chordSettings();if(c.humanizeAmount!=32||c.strumGateChoice!=0||p->uiScale.load()!=100||p->channel.load()!=16||c.type>15||c.inversion>4||c.voicing>5||c.progression>8||c.tonic>11||c.route>2)return 3;
 auto expected=c.pack();juce::XmlElement wrong("UnrelatedState");wrong.setAttribute("chord",0);juce::AudioProcessor::copyXmlToBinary(wrong,state);p->setStateInformation(state.getData(),int(state.getSize()));if(p->chordSettings().pack()!=expected)return 4;
 std::cout<<cases<<" legacy project cases plus invalid-state guards\n";return 0;
}
