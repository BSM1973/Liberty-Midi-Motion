#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int chord=1;chord<=6;++chord)for(int macro=0;macro<8;++macro){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(48000,64);p->setSync({true,12000,44,16});p->channel.store(ch);p->setChord({true,0,0,0});
 p->armChordLearn(chord);p->armMacroLearn(macro);
 if(p->chordLearn.armed()!=-1||p->performance.learnTarget.load()!=macro)return 1;
 juce::AudioBuffer<float> a(1,64);juce::MidiBuffer m;m.addEvent(juce::MidiMessage::controllerEvent(ch,74,127),0);p->processBlock(a,m);
 if(p->performance.routeFor(macro).load()!=MotionChordLearn::key(ch,74)||p->chordLearn.snapshot()[chord]!=-1)return 2;
 p->armMacroLearn(macro);p->armChordLearn(chord);if(p->performance.learnTarget.load()!=-1||p->chordLearn.armed()!=chord)return 3;
 m.clear();m.addEvent(juce::MidiMessage::controllerEvent(ch,75,127),0);p->processBlock(a,m);
 if(p->chordLearn.snapshot()[chord]!=MotionChordLearn::key(ch,75)||p->performance.routeFor(macro).load()!=MotionChordLearn::key(ch,74))return 4;
 ++cases;}std::cout<<cases<<" mutual learn arbitration cases\n";return 0;}
