#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int rate:{44100,48000,96000,192000})for(int block:{32,64,256,512}){
 auto a=std::make_unique<MotionProcessor>();auto b=std::make_unique<MotionProcessor>();a->prepareToPlay(rate,block);b->prepareToPlay(rate,block);a->setSync({true,12000,44,16});b->setSync({true,12000,44,16});
 MotionChordSettings sa{true,0,0,0},sb{true,1,0,0};a->setChord(sa);b->setChord(sb);
 juce::AudioBuffer<float> audio(1,block);juce::MidiBuffer ma,mb;a->processBlock(audio,ma);b->processBlock(audio,mb);ma.clear();mb.clear();
 ma.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),1);mb.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),1);
 a->processBlock(audio,ma);b->processBlock(audio,mb);
 auto notes=[](const juce::MidiBuffer& m){std::array<bool,128> result{};for(auto e:m){auto msg=e.getMessage();if(msg.isNoteOn())result[msg.getNoteNumber()]=true;}return result;};
 auto na=notes(ma),nb=notes(mb);if(!na[60]||!na[64]||!na[67]||na[63]||!nb[60]||!nb[63]||!nb[67]||nb[64])return 1;
 a->panicRequested.store(true);ma.clear();a->processBlock(audio,ma);if(a->chordEngine.activeOutputs()!=0||b->chordEngine.activeOutputs()!=3)return 2;
 mb.clear();mb.addEvent(juce::MidiMessage::noteOff(ch,60),block-1);b->processBlock(audio,mb);int off=0;for(auto e:mb){auto m=e.getMessage();if(m.isNoteOff()&&m.getChannel()==ch&&nb[m.getNoteNumber()]&&e.samplePosition==block-1)++off;}if(off!=3||b->chordEngine.activeOutputs())return 3;
 ++cases;
 }std::cout<<cases<<" isolated dual-instance chord cases\n";return 0;}
