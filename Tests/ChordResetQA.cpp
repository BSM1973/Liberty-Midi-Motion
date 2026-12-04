#include "MotionChordMidi.h"
#include <iostream>
int main(){
 int cases=0;
 for(int ch=1;ch<=16;++ch)for(int size:{32,64,127,256,512})for(bool pedal:{false,true}){
 MotionChordMidi e;e.prepare();juce::MidiBuffer m;m.ensureSize(65536);MotionChordSettings s{true,14,1,1};
 m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),3);e.process(m,size,s,false,false,pedal?(1u<<(ch-1)):0);
 int count=motionBuildChord(60,s).count;if(e.activeOutputs()!=unsigned(count))return 1;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),5);e.process(m,size,s,false,false,0);
 if(e.activeOutputs()!=unsigned(pedal?count:0))return 2;
 m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,67,(juce::uint8)90),7);e.process(m,size,s,false,true,0);
 int on=0;for(auto event:m){auto msg=event.getMessage();if(msg.isNoteOn()){if(event.samplePosition!=7||msg.getChannel()!=ch)return 3;++on;}}
 if(on!=motionBuildChord(67,s).count)return 4;
 m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,121,0),1);m.addEvent(juce::MidiMessage::noteOff(ch,67),11);e.process(m,size,s,false,false,0);if(e.activeOutputs())return 5;
 m.clear();e.process(m,size,s,true,false,0);if(e.activeOutputs())return 6;++cases;
 }
 std::cout<<cases<<" reset and pedal transition cases\n";
}