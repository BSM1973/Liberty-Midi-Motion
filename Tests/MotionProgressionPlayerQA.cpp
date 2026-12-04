#include "MotionProgressionPlayer.h"
#include <iostream>
int main(){int cases=0;for(int ch:{1,8,16})for(int size:{32,127,512})for(int d=0;d<4;++d){
 MotionProgressionPlayer e;e.prepare();juce::MidiBuffer m;m.ensureSize(65536);MotionChordSettings s{true,0,0,0,1,0,false,true,d};
 const double rate=1./24000.;const int length=(1<<d)*24000*4;std::array<bool,128> live{};bool ok=true;int count=0;
 for(int start=0;start<length;start+=size){m.clear();e.process(m,std::min(size,length-start),start*rate,rate,s,ch,true,true,start==0);for(auto ev:m){auto msg=ev.getMessage();if(!msg.isNoteOnOrOff())continue;int n=msg.getNoteNumber();if(msg.getChannel()!=ch||live[n]==msg.isNoteOn()||(start+ev.samplePosition)%((1<<d)*24000)!=0)ok=false;live[n]=msg.isNoteOn();++count;}}
 if(!ok||count<3||e.activeNotes()!=3)return 1;
 m.clear();e.process(m,size,length*rate,rate,s,ch,true,false,true);for(auto ev:m)if(ev.getMessage().isNoteOff())live[ev.getMessage().getNoteNumber()]=false;
 if(e.activeNotes()||std::any_of(live.begin(),live.end(),[](bool x){return x;}))return 2;++cases;
 }std::cout<<cases<<" progression transport cases\n";}
