#include "MotionChordMidi.h"
#include <iostream>
#include <vector>
#include <tuple>
using Event=std::tuple<int,int,int,int>;
std::vector<Event> simulate(int size,int pr,int ch){
 MotionChordMidi e;e.prepare();juce::MidiBuffer m;m.ensureSize(65536);MotionChordSettings s{true,0,1,1,pr,3,true};std::vector<Event> out;
 for(int start=0;start<4096;start+=size){m.clear();int length=std::min(size,4096-start);auto add=[&](int pos,const juce::MidiMessage& msg){if(pos>=start&&pos<start+length)m.addEvent(msg,pos-start);};
 for(int i=0;i<16;++i){add(17+i*200,juce::MidiMessage::noteOn(ch,48+i%4,(juce::uint8)100));add(89+i*200,juce::MidiMessage::noteOff(ch,48+i%4));}
 add(20,juce::MidiMessage::controllerEvent(ch,64,127));add(3100,juce::MidiMessage::controllerEvent(ch,64,0));e.process(m,length,s,false,false,0);
 for(auto x:m){auto msg=x.getMessage();if(msg.isNoteOnOrOff())out.emplace_back(start+x.samplePosition,msg.getChannel(),msg.getNoteNumber(),msg.isNoteOn()?msg.getVelocity():0);}
 }
 if(e.activeOutputs())out.emplace_back(-1,0,0,0);return out;
}
int main(){int cases=0;for(int pr=0;pr<=8;++pr)for(int ch:{1,8,16}){auto baseline=simulate(4096,pr,ch);if(baseline.empty()||std::get<0>(baseline.back())==-1)return 1;for(int size:{32,64,127,256,512}){if(simulate(size,pr,ch)!=baseline)return 2;++cases;}}std::cout<<cases<<" block partition equivalences\n";}