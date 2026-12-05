#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int param=1;param<=6;++param){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(48000,64);p->setSync({true,12000,44,16});p->setChord({true,0,0,0});p->armChordLearn(param);
 juce::AudioBuffer<float> a(1,64);juce::MidiBuffer m;m.addEvent(juce::MidiMessage::controllerEvent(ch,74,127),0);p->processBlock(a,m);
 if(p->chordLearn.snapshot()[param]!=MotionChordLearn::key(ch,74))return 1;
 juce::MemoryBlock state;p->getStateInformation(state);auto restored=std::make_unique<MotionProcessor>();restored->prepareToPlay(48000,64);restored->setStateInformation(state.getData(),int(state.getSize()));
 if(restored->chordLearn.snapshot()!=p->chordLearn.snapshot())return 2;
 auto expected=motionChordApplyCC(restored->chordSettings(),static_cast<MotionChordParameter>(param),0);
 m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,74,0),0);restored->processBlock(a,m);if(restored->chordSettings().pack()!=expected.pack())return 3;
 ++cases;
 }std::cout<<cases<<" native project route cases\n";return 0;}
