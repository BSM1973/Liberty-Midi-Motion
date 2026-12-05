#include "MotionCaptureNativeAdapter.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int n=0;n<128;++n)for(int rate:{44100,48000,96000}){
 MotionCaptureNativeAdapter<8> a;a.start();juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
 if(!a.record(m,rate/2,rate,120))return 1;m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,n),0);
 if(!a.record(m,rate/2,rate,60))return 2;a.stop();
 std::vector<std::uint8_t> out,expected;MotionExportEvent e[]={{0,ch,n,100,true},{480,ch,n,0,false}};
 if(!a.exportMidi(out)||!motionExportChordMidi(e,2,expected)||out!=expected)return 3;++cases;
 }
 MotionCaptureNativeAdapter<1> a;a.start();juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);m.addEvent(juce::MidiMessage::noteOff(1,60),1);
 std::vector<std::uint8_t> out{42};if(a.record(m,32,48000,120)||a.exportMidi(out)||out!=std::vector<std::uint8_t>{42})return 4;
 std::cout<<cases<<" native capture adapter cases\n";return 0;}
