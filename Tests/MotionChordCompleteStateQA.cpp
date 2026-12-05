#include "../Source/Plugin.cpp"
#include <iostream>
int main(){juce::ScopedJuceInitialiser_GUI gui;unsigned cases=0;
auto a=std::make_unique<MotionProcessor>();auto b=std::make_unique<MotionProcessor>();
for(int speed=0;speed<4;++speed)for(int gate=0;gate<4;++gate)for(int depth:{0,8,16,24,32})for(bool down:{false,true})for(int route=0;route<3;++route){
 MotionChordSettings s{true,14,2,4,0,0,false};s.strumSpeed=speed;s.strumGateChoice=gate;s.humanizeAmount=depth;s.strumDown=down;s.route=route;s.strum=route==0;s.humanize=route!=0;s.voiceLeading=route!=0;
 a->setChord(s);std::array<int,7> routes{{-1,74,75,76,77,78,79}};a->chordLearn.restore(routes);
 juce::MemoryBlock state;a->getStateInformation(state);b->setChord({});b->setStateInformation(state.getData(),int(state.getSize()));auto r=b->chordSettings();
 if(r.pack()!=s.pack()||r.humanizeAmount!=depth||r.strumGateChoice!=gate||b->chordLearn.snapshot()!=routes)return 1;
 MotionSnapshot x,y;x.chord=s;y.chord=r;if(x!=y)return 2;y.chord.humanizeAmount=(depth+8)%40;if(x==y)return 3;
 ++cases;}
 juce::XmlElement legacy("MidiMotionState");legacy.setAttribute("chord",1);juce::MemoryBlock state;juce::AudioProcessor::copyXmlToBinary(legacy,state);b->setStateInformation(state.getData(),int(state.getSize()));auto r=b->chordSettings();if(r.humanizeAmount!=8||r.strumGateChoice!=1)return 4;for(int v:b->chordLearn.snapshot())if(v!=-1)return 5;
 std::cout<<cases<<" combined project state scenarios\n";return 0;}
