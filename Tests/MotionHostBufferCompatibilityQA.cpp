#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int sr:{44100,48000,88200,96000,192000})for(int block:{32,64,127,256,512,1024})for(int ch:{1,8,16}){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(sr,block);p->setSync({true,12000,44,16});MotionChordSettings s{true,0,0,0};p->setChord(s);
 juce::AudioBuffer<float> audio(1,block);juce::MidiBuffer midi;p->processBlock(audio,midi);
 int pos=block/2;midi.clear();midi.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),pos);p->processBlock(audio,midi);
 std::array<bool,128> held{};int on=0;for(auto event:midi){auto m=event.getMessage();if(m.isNoteOn()){if(m.getChannel()!=ch||event.samplePosition!=pos||held[m.getNoteNumber()])return 1;held[m.getNoteNumber()]=true;++on;}}if(on!=3)return 2;
 int shorter=std::max(1,block/3);juce::AudioBuffer<float> other(1,shorter);midi.clear();midi.addEvent(juce::MidiMessage::noteOff(ch,60),shorter-1);p->processBlock(other,midi);int off=0;
 for(auto event:midi){auto m=event.getMessage();if(m.isNoteOn())return 3;if(m.isNoteOff()&&m.getChannel()==ch&&held[m.getNoteNumber()]){if(event.samplePosition!=shorter-1)return 4;held[m.getNoteNumber()]=false;++off;}}
 if(off!=3||p->chordEngine.activeOutputs())return 5;++cases;
 }
 std::cout<<cases<<" native variable buffer cases\n";return 0;}
