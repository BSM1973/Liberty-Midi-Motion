#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int rate:{44100,48000,96000,192000})for(int block:{32,64,256,512}){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(rate,block);p->setSync({true,12000,44,16});
 MotionChordSettings s{true,0,0,0};s.strum=true;s.strumGateChoice=0;p->setChord(s);
 juce::AudioBuffer<float> audio(1,block);juce::MidiBuffer midi;p->processBlock(audio,midi);
 midi.clear();midi.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);p->processBlock(audio,midi);bool sounded=false;
 for(auto e:midi){auto m=e.getMessage();if(m.isNoteOn()&&m.getNoteNumber()==60&&m.getChannel()==ch)sounded=true;}if(!sounded)return 1;
 p->panicRequested.store(true);midi.clear();p->processBlock(audio,midi);
 bool released=false;for(auto e:midi){auto m=e.getMessage();if(m.isNoteOff()&&m.getNoteNumber()==60&&m.getChannel()==ch)released=true;}
 if(!released)return 2;
 for(int i=0;i<32;++i){midi.clear();p->processBlock(audio,midi);for(auto e:midi)if(e.getMessage().isNoteOn())return 3;}
 ++cases;
 }std::cout<<cases<<" native strum panic recovery cases\n";return 0;}
