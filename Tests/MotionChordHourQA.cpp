#include "../Source/Plugin.cpp"
#include <iostream>
#include <array>
int main(){juce::ScopedJuceInitialiser_GUI gui;
 constexpr int rate=48000,block=512,blocks=60*60*rate/block;
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(rate,block);p->setSync({true,12000,44,16});
 juce::AudioBuffer<float> audio(1,block);juce::MidiBuffer midi;midi.ensureSize(65536);
 std::array<std::array<bool,128>,16> held{};unsigned long long ons=0,offs=0;
 int root=60,ch=1;
 for(int k=0;k<blocks;++k){
 midi.clear();
 if(k%32==0){root=36+(k/32)%48;ch=1+(k/32)%16;MotionChordSettings s{true,(k/32)%16,0,0};s.humanize=(k/32)%2!=0;s.voiceLeading=(k/32)%4>=2;p->setChord(s);midi.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),7);}
 if(k%32==16)midi.addEvent(juce::MidiMessage::noteOff(ch,root),13);
 p->processBlock(audio,midi);
 for(auto event:midi){if(event.samplePosition<0||event.samplePosition>=block)return 1;auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;auto& state=held[m.getChannel()-1][m.getNoteNumber()];if(m.isNoteOn()){if(state)return 2;state=true;++ons;}else if(state){state=false;++offs;}}
 if(k%32==31){if(p->chordEngine.activeOutputs())return 3;for(auto& channel:held)for(bool n:channel)if(n)return 4;}
 }
 midi.clear();midi.addEvent(juce::MidiMessage::noteOff(ch,root),0);p->processBlock(audio,midi);for(auto event:midi){auto m=event.getMessage();if(m.isNoteOff()&&held[m.getChannel()-1][m.getNoteNumber()]){held[m.getChannel()-1][m.getNoteNumber()]=false;++offs;}}
 if(p->chordEngine.activeOutputs()||ons!=offs||ons==0)return 5;for(auto& channel:held)for(bool n:channel)if(n)return 6;
 std::cout<<blocks<<" blocks, "<<ons<<" note-ons, "<<offs<<" matching note-offs, 60 simulated minutes\n";return 0;}
