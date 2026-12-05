#include "MotionCaptureNativeAdapter.h"
#include <iostream>
#include <array>
int main(){unsigned cases=0;std::array<juce::uint8,4096> sysex{};sysex.front()=0xf0;sysex.back()=0xf7;
 for(int ch=1;ch<=16;++ch)for(int n=0;n<128;++n)for(bool zeroOff:{false,true}){
 MotionCaptureNativeAdapter<4> recorder;recorder.start();juce::MidiBuffer m;
 m.addEvent(sysex.data(),int(sysex.size()),0);m.addEvent(juce::MidiMessage::controllerEvent(ch,74,127),1);m.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),2);
 if(!recorder.record(m,64,48000,120))return 1;
 m.clear();m.addEvent(sysex.data(),int(sysex.size()),0);if(zeroOff)m.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)0),3);else m.addEvent(juce::MidiMessage::noteOff(ch,n),3);
 if(!recorder.record(m,64,48000,120))return 2;recorder.stop();std::vector<std::uint8_t> bytes;if(!recorder.exportMidi(bytes))return 3;
 juce::MemoryInputStream input(bytes.data(),bytes.size(),false);juce::MidiFile file;if(!file.readFrom(input)||file.getNumTracks()!=1)return 4;
 int on=0,off=0;auto* track=file.getTrack(0);for(int i=0;i<track->getNumEvents();++i){auto msg=track->getEventPointer(i)->message;if(msg.isNoteOn()||msg.isNoteOff()){if(msg.getChannel()!=ch||msg.getNoteNumber()!=n)return 5;if(msg.isNoteOn())++on;else ++off;}}
 if(on!=1||off!=1)return 6;++cases;}
 std::cout<<cases<<" raw note capture with interleaved SysEx cases\n";return 0;}
