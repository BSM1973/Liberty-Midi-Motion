#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 auto p=std::make_unique<MotionProcessor>();
 if(p->getTotalNumInputChannels()!=0||p->getTotalNumOutputChannels()!=2)return 1;
 for(int rate:{44100,48000,88200,96000,192000})for(int block:{32,64,127,128,256,512,1024,2048}){
 p->prepareToPlay(rate,block);p->setSync({true,12000,44,16});p->setChord({true,0,0,0});
 juce::AudioBuffer<float> audio(2,block);juce::MidiBuffer midi;
 for(int phase=0;phase<2;++phase){
 for(int c=0;c<2;++c)for(int i=0;i<block;++i)audio.setSample(c,i,(c==0?.25f:-.5f));
 midi.clear();midi.addEvent(phase?juce::MidiMessage::noteOff(1,60):juce::MidiMessage::noteOn(1,60,(juce::uint8)100),block/2);
 p->processBlock(audio,midi);
 for(int c=0;c<2;++c)if(audio.getMagnitude(c,block)!=0.0f){std::cerr<<rate<<" "<<block<<" "<<phase<<" "<<c<<" "<<audio.getMagnitude(c,block)<<"\n";return 2;}
 }
 p->releaseResources();++cases;
 }std::cout<<cases<<" direct instrument stereo clear configurations\n";return 0;}
