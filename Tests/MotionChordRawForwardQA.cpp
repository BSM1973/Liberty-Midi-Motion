#include "MotionChordMidi.h"
#include <iostream>
#include <array>
#include <cstring>
int main(){
 std::array<juce::uint8,4096> sysex{};sysex.front()=0xf0;sysex.back()=0xf7;
 for(int ch=1;ch<=16;++ch)for(int block:{32,64,127,256,512,1024})for(bool active:{false,true}){
 MotionChordMidi adapter;adapter.prepare();MotionChordSettings s{true,0,0,0};juce::MidiBuffer m;m.ensureSize(65536);
 adapter.process(m,block,s,!active,false,0);m.clear();
 m.addEvent(sysex.data(),int(sysex.size()),1);m.addEvent(juce::MidiMessage::programChange(ch,25),2);
 m.addEvent(juce::MidiMessage::pitchWheel(ch,9234),3);m.addEvent(juce::MidiMessage::controllerEvent(ch,74,99),4);
 m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),5);adapter.process(m,block,s,!active,false,0);
 int raw=0,on=0;for(auto e:m){if(e.samplePosition==1){if(e.numBytes!=int(sysex.size())||std::memcmp(e.data,sysex.data(),sysex.size()))return 1;++raw;}
 else{auto msg=e.getMessage();if(msg.isProgramChange()&&msg.getProgramChangeNumber()==25&&e.samplePosition==2)++raw;
 if(msg.isPitchWheel()&&msg.getPitchWheelValue()==9234&&e.samplePosition==3)++raw;
 if(msg.isController()&&msg.getControllerNumber()==74&&msg.getControllerValue()==99&&e.samplePosition==4)++raw;
 if(msg.isNoteOn()&&msg.getChannel()==ch&&e.samplePosition==5)++on;}}
 if(raw!=4||on!=(active?3:1))return 2;
 m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)0),7);adapter.process(m,block,s,!active,false,0);
 int off=0;for(auto e:m)if(e.getMessage().isNoteOff()&&e.samplePosition==7)++off;
 if(off!=(active?3:1)||adapter.activeOutputs())return 3;
 }
 std::cout<<"192 raw MIDI forwarding scenarios\n";return 0;
}
