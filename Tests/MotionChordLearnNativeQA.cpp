#include "../Source/Plugin.cpp"
#include <iostream>
#include <memory>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int param=1;param<=6;++param){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(48000,64);p->setSync({true,12000,44,16});
 MotionChordSettings initial{true,0,0,0};p->setChord(initial);p->armChordLearn(param);
 juce::AudioBuffer<float> a(1,64);juce::MidiBuffer m;m.addEvent(juce::MidiMessage::controllerEvent(ch,74,127),0);p->processBlock(a,m);
 auto target=static_cast<MotionChordParameter>(param);auto expected=motionChordApplyCC(initial,target,127);
 if(p->chordLearn.armed()!=-1||p->chordSettings().pack()!=expected.pack())return 1;
 m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,74,0),0);p->processBlock(a,m);expected=motionChordApplyCC(expected,target,0);if(p->chordSettings().pack()!=expected.pack())return 2;
 p->performance.setBypass(true);m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,74,127),0);p->processBlock(a,m);if(p->chordSettings().pack()!=expected.pack())return 3;
 ++cases;
 }std::cout<<cases<<" native chord learn cases\n";return 0;}
