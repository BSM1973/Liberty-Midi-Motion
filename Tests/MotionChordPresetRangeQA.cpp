#include "MotionChordPresets.h"
#include "MotionChordMidi.h"
#include <iostream>
#include <array>
int main(){unsigned cases=0;
 for(auto preset:motionChordPresets)for(int ch=1;ch<=16;++ch){
 MotionChordMidi adapter;adapter.prepare();juce::MidiBuffer m;m.ensureSize(65536);
 adapter.process(m,64,preset.settings,false,false,0);
 for(int root=0;root<128;++root){
 auto expected=motionBuildChord(root,preset.settings);m.clear();
 m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),5);adapter.process(m,64,preset.settings,false,false,0);
 int on=0;std::array<bool,128> held{};
 for(auto e:m){auto msg=e.getMessage();if(!msg.isNoteOn()||msg.getChannel()!=ch||e.samplePosition!=5||on>=expected.count||msg.getNoteNumber()!=expected.notes[on]||msg.getVelocity()!=100)return 1;held[msg.getNoteNumber()]=true;++on;}
 if(on!=expected.count)return 2;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,root),13);adapter.process(m,64,preset.settings,false,false,0);
 int off=0;for(auto e:m){auto msg=e.getMessage();if(!msg.isNoteOff()||msg.getChannel()!=ch||e.samplePosition!=13||!held[msg.getNoteNumber()])return 3;held[msg.getNoteNumber()]=false;++off;}
 if(off!=on||adapter.activeOutputs())return 4;++cases;
 }}
 std::cout<<cases<<" native factory preset pitch/channel lifetimes\n";return 0;
}
