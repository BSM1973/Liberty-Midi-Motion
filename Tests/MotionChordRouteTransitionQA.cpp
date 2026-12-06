#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
 for(int ch:{1,8,16})for(int sr:{44100,48000,96000})for(int from:{0,1,2})for(int to:{0,1,2}){
 if(from==to)continue;
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(sr,512);p->setSync({true,12000,44,16});
 auto setRoute=[&](int route){MotionChordSettings c{true,14,0,0};c.route=route;p->setChord(c);MotionArpSettings a{route==1,4,1,6,50};p->setArp(a);MotionSeqSettings s;s.enabled=route==2;s.rate=2;s.steps[0].on=true;s.steps[0].pitch=0;s.steps[0].gate=50;p->setSeq(s);};
 juce::AudioBuffer<float> audio(1,512);juce::MidiBuffer m;
 setRoute(from);m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);p->processBlock(audio,m);
 setRoute(to);m.clear();p->processBlock(audio,m);
 for(auto e:m)if(e.samplePosition<0||e.samplePosition>=512)return 1;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),20);p->processBlock(audio,m);
 p->performance.setBypass(true);m.clear();p->panicRequested.store(true);p->processBlock(audio,m);
 if(p->chordEngine.activeOutputs())return 2;
 m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,67,(juce::uint8)90),17);p->processBlock(audio,m);
 int on=0;for(auto e:m){auto msg=e.getMessage();if(msg.isNoteOn()){if(msg.getChannel()!=ch||msg.getNoteNumber()!=67||e.samplePosition!=17||msg.getVelocity()!=90)return 3;++on;}}if(on!=1)return 4;
 m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,67),19);p->processBlock(audio,m);
 int off=0;for(auto e:m){auto msg=e.getMessage();if(msg.isNoteOff()&&msg.getChannel()==ch&&msg.getNoteNumber()==67&&e.samplePosition==19)++off;}if(off!=1)return 5;
 ++cases;
 }std::cout<<cases<<" native route transition and bypass cases\n";return 0;}
