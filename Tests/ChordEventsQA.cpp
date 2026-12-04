#include "MotionChordMidi.h"
#include <iostream>
int main(){int cases=0;for(int ch=1;ch<=16;++ch)for(int type=0;type<16;++type){
 MotionChordMidi e;e.prepare();juce::MidiBuffer m;m.ensureSize(65536);MotionChordSettings s{true,type,0,0};
 m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)91),3);
 m.addEvent(juce::MidiMessage::pitchWheel(ch,10001),4);
 m.addEvent(juce::MidiMessage::controllerEvent(ch,74,63),5);
 m.addEvent(juce::MidiMessage::channelPressureChange(ch,80),6);
 m.addEvent(juce::MidiMessage::noteOff(ch,60),15);e.process(m,32,s,false,false,0);
 int on=0,off=0,bend=0,cc=0,pressure=0;for(auto ev:m){auto msg=ev.getMessage();if(msg.isNoteOn()){if(ev.samplePosition!=3||msg.getChannel()!=ch||msg.getVelocity()!=91)return 1;++on;}if(msg.isNoteOff()){if(ev.samplePosition!=15||msg.getChannel()!=ch)return 2;++off;}if(msg.isPitchWheel()){if(ev.samplePosition!=4||msg.getPitchWheelValue()!=10001)return 3;++bend;}if(msg.isController()&&msg.getControllerNumber()==74){if(ev.samplePosition!=5||msg.getControllerValue()!=63)return 4;++cc;}if(msg.isChannelPressure()){if(ev.samplePosition!=6||msg.getChannelPressureValue()!=80)return 5;++pressure;}}
 if(on!=motionChordLibrary[type].count||off!=on||bend!=1||cc!=1||pressure!=1||e.activeOutputs())return 6;++cases;
 }std::cout<<cases<<" MIDI controller preservation cases\n";}