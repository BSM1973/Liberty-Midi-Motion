#include "MotionStrumNativeAdapter.h"
#include <iostream>
int main(){unsigned cases=0;std::array<juce::uint8,4096> sysex{};sysex.front()=0xf0;sysex.back()=0xf7;
 for(int ch=1;ch<=16;++ch)for(int root=36;root<=84;++root)for(bool zero:{false,true}){
 MotionStrumNativeAdapter a;a.prepare();MotionChordSettings s{true,0,0,0};juce::MidiBuffer m;m.addEvent(sysex.data(),int(sysex.size()),0);m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),1);m.addEvent(juce::MidiMessage::controllerEvent(ch,74,60),2);
 if(zero)m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)0),3);else m.addEvent(juce::MidiMessage::noteOff(ch,root),3);
 a.process(m,128,s,7,40,false,false);int on=0,off=0,sys=0,cc=0;for(auto e:m){auto msg=e.getMessage();if(msg.isSysEx()){if(e.numBytes!=4096||e.samplePosition!=0)return 1;++sys;}else if(msg.isController()){if(msg.getChannel()!=ch||e.samplePosition!=2)return 2;++cc;}else if(msg.isNoteOn()){if(msg.getChannel()!=ch)return 3;++on;}else if(msg.isNoteOff())++off;}
 if(on!=3||off!=3||sys!=1||cc!=1||a.overflowed())return 4;++cases;}
 std::cout<<cases<<" raw strum forwarding cases\n";return 0;}
