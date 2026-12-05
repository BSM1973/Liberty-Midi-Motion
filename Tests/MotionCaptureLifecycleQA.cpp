#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int rate:{44100,48000,96000})for(int block:{32,64,128,512}){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(rate,block);p->setSync({true,12000,44,16});
 p->setChord({true,0,0,0});juce::AudioBuffer<float> a(1,block);juce::MidiBuffer m;
 p->processBlock(a,m);p->toggleCapture();m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);p->processBlock(a,m);
 if(p->captureState.load()!=2)return 1;
 std::vector<std::uint8_t> bytes{42};if(p->exportCapturedMidi(bytes)||bytes!=std::vector<std::uint8_t>{42})return 2;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),0);p->processBlock(a,m);
 p->toggleCapture();m.clear();p->processBlock(a,m);if(p->captureState.load()!=4||!p->exportCapturedMidi(bytes))return 3;
 juce::MemoryInputStream stream(bytes.data(),bytes.size(),false);juce::MidiFile file;if(!file.readFrom(stream)||file.getNumTracks()!=1||file.getTimeFormat()!=480)return 4;
 int on=0,off=0;const auto* track=file.getTrack(0);for(int i=0;i<track->getNumEvents();++i){auto msg=track->getEventPointer(i)->message;if(msg.isNoteOn()){if(msg.getChannel()!=ch)return 5;++on;}else if(msg.isNoteOff())++off;}if(on!=3||off!=3)return 6;
 p->toggleCapture();m.clear();p->processBlock(a,m);p->toggleCapture();m.clear();p->processBlock(a,m);if(p->exportCapturedMidi(bytes)||p->captureState.load()!=6)return 7;++cases;
 }std::cout<<cases<<" native capture lifecycle cases\n";return 0;}
