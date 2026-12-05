#include "MotionStrumNativeAdapter.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int root=36;root<=84;++root)for(int block:{7,32,64,128,512}){
 MotionStrumNativeAdapter a;a.prepare();MotionChordSettings s{true,0,0,0};
 std::array<int,128> on{},off{};on.fill(-1);off.fill(-1);bool ok=true;
 for(int cursor=0;cursor<512;cursor+=block){juce::MidiBuffer m;if(cursor==0)m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),3);
 a.process(m,block,s,11,80,false,false);
 for(auto e:m){auto msg=e.getMessage();if(msg.getChannel()!=ch||e.samplePosition<0||e.samplePosition>=block){ok=false;continue;}int n=msg.getNoteNumber();if(msg.isNoteOn()){if(on[n]!=-1)ok=false;on[n]=cursor+e.samplePosition;}else if(msg.isNoteOff()){if(off[n]!=-1)ok=false;off[n]=cursor+e.samplePosition;}}
 }
 auto chord=motionBuildChord(root,s);for(int i=0;i<chord.count;++i){int n=chord.notes[i];if(on[n]!=3+11*i||off[n]!=83+11*i)return 1;}
 if(!ok||a.overflowed())return 2;
 juce::MidiBuffer m;m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),0);a.process(m,1,s,11,80,false,false);m.clear();a.process(m,128,s,11,80,false,true);
 int released=0;for(auto e:m){auto msg=e.getMessage();if(msg.isNoteOn())return 3;if(msg.isNoteOff()&&msg.getNoteNumber()==root&&e.samplePosition==0)++released;}
 if(released!=1)return 4;++cases;
 }std::cout<<cases<<" native strum adapter cases\n";return 0;}
