#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int rate:{44100,48000,96000,192000})for(int block:{32,64,128,512}){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(rate,block);p->setSync({true,12000,44,16});
 MotionChordSettings s{true,0,0,0};s.strum=true;p->setChord(s);
 juce::AudioBuffer<float> a(1,block);juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);p->processBlock(a,m);
 bool started=false;for(auto event:m){auto msg=event.getMessage();if(msg.isNoteOn()&&msg.getChannel()==ch&&msg.getNoteNumber()==60)started=true;}if(!started)return 1;
 s.strum=false;p->setChord(s);m.clear();juce::AudioBuffer<float> zero(1,0);p->processBlock(zero,m);
 m.clear();p->processBlock(a,m);bool off=false;for(auto event:m){auto msg=event.getMessage();if(msg.isNoteOn())return 2;if(msg.isNoteOff()&&msg.getChannel()==ch&&msg.getNoteNumber()==60)off=true;}if(!off)return 3;
 for(int i=0;i<32;++i){m.clear();p->processBlock(a,m);for(auto event:m)if(event.getMessage().isNoteOn())return 4;}
 ++cases;
 }std::cout<<cases<<" strum transition cases\n";return 0;}
