#include "MotionChordMidi.h"
#include <iostream>
int main()
{
 for(int ch=1;ch<=16;++ch)for(int size:{32,127,512})
 {
  MotionChordMidi e;e.prepare();MotionChordSettings s{true,0,0,0};juce::MidiBuffer m;m.ensureSize(65536);
  m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),7);e.process(m,size,s,false,false,0);
  int on=0;for(auto x:m)if(x.getMessage().isNoteOn()){if(x.samplePosition!=7||x.getMessage().getChannel()!=ch)return 1;++on;}if(on!=3)return 2;
  m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,64,127),0);m.addEvent(juce::MidiMessage::noteOff(ch,60),10);e.process(m,size,s,false,false,0);
  if(e.activeOutputs()!=3)return 3;for(auto x:m)if(x.getMessage().isNoteOff())return 4;
  m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,64,0),11);e.process(m,size,s,false,false,0);
  int off=0;for(auto x:m)if(x.getMessage().isNoteOff()){if(x.samplePosition!=11)return 5;++off;}if(off!=3||e.activeOutputs())return 6;
  m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,62,(juce::uint8)100),0);e.process(m,size,s,false,false,0);
  m.clear();e.process(m,size,s,true,false,0);if(e.activeOutputs())return 7;
  m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,65,(juce::uint8)90),4);e.process(m,size,s,true,false,0);on=0;for(auto x:m)if(x.getMessage().isNoteOn()){if(x.getMessage().getNoteNumber()!=65||x.samplePosition!=4)return 8;++on;}if(on!=1)return 9;
 }
 std::cout<<"48 MIDI adapter scenarios passed\n";
}
