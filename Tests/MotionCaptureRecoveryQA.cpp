#include "MotionCaptureNativeAdapter.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root){
 MotionCaptureNativeAdapter<4> recorder;recorder.start();juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),0);
 if(!recorder.record(m,64,48000,120))return 1;recorder.stop();std::vector<std::uint8_t> bytes{42};if(recorder.exportMidi(bytes)||bytes!=std::vector<std::uint8_t>{42})return 2;
 recorder.start();if(!recorder.record(m,64,48000,120))return 3;m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,root),0);if(!recorder.record(m,64,48000,120))return 4;recorder.stop();if(!recorder.exportMidi(bytes)||bytes.size()<22)return 5;
 ++cases;}
 std::cout<<cases<<" recovery after incomplete capture cases\n";return 0;}
