#include "../Source/Plugin.cpp"
#include <iostream>
#include <memory>
int main(){
 juce::ScopedJuceInitialiser_GUI gui;int cases=0;
 for(int ch:{1,8,16})for(int type:{0,1,7,14}){
 auto storage=std::make_unique<MotionProcessor>();auto& p=*storage;p.prepareToPlay(48000,6000);p.setSync({true,12000,44,16});
 MotionChordSettings chord{true,type,0,0,0,0,false,false,2,1};p.setChord(chord);
 MotionArpSettings a{true,4,1,6,50};p.setArp(a);
 juce::AudioBuffer<float> audio(1,6000);juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);p.processBlock(audio,m);
 auto expected=motionBuildChord(60,chord);std::array<bool,128> got{};int on=0;for(auto event:m){auto msg=event.getMessage();if(msg.isNoteOn()){if(msg.getChannel()!=ch)return 1;got[msg.getNoteNumber()]=true;++on;}}
 if(on!=expected.count){std::cerr<<"Chord linked note count "<<on<<" expected "<<expected.count<<std::endl;return 2;}for(int i=0;i<expected.count;++i)if(!got[expected.notes[i]])return 3;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),0);p.processBlock(audio,m);for(auto event:m)if(event.getMessage().isNoteOn())return 4;
 p.performance.setBypass(true);m.clear();p.processBlock(audio,m);if(p.chordEngine.activeOutputs())return 5;
 m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,66,(juce::uint8)90),7);p.processBlock(audio,m);on=0;for(auto event:m)if(event.getMessage().isNoteOn()){if(event.getMessage().getNoteNumber()!=66||event.samplePosition!=7)return 6;++on;}if(on!=1)return 7;++cases;
 }
 std::cout<<cases<<" linked processor scenarios\n";
}
