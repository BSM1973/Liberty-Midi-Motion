#include "MotionChordEngine.h"
#include <iostream>
int main(){unsigned cases=0;bool improved=false;
 for(int ch=1;ch<=16;++ch)for(int root=36;root<=84;root+=4)for(int next=36;next<=84;next+=4)for(int type=0;type<16;++type){
 MotionChordSettings s{true,type,0,0};s.voiceLeading=true;MotionChordEngine e;
 if(!MotionChordSettings::decode(s.pack()).voiceLeading||MotionChordSettings::decode(0).voiceLeading)return 1;
 MotionChordNotes got{};unsigned off=0;bool ok=true;auto emit=[&](int c,int n,int v,bool on){ok=ok&&c==ch;if(on){if(got.count>=5){ok=false;return;}got.notes[got.count++]=n;}else{++off;ok=ok&&v==0;}};
 e.noteOn(ch,root,100,s,emit);auto first=motionBuildChord(root,s);if(got.notes!=first.notes||got.count!=first.count)return 2;
 e.noteOff(ch,root,emit);if(e.activeOutputs()||off!=unsigned(first.count))return 3;
 got={};off=0;e.noteOn(ch,next,100,s,emit);auto expected=motionVoiceLead(first,next,s);auto plain=motionBuildChord(next,s);
 if(got.notes!=expected.notes||got.count!=expected.count||motionVoiceCost(first,got)>motionVoiceCost(first,plain))return 4;
 improved|=motionVoiceCost(first,got)<motionVoiceCost(first,plain);
 e.panic(ch,emit);if(e.activeOutputs()||off!=unsigned(expected.count)||!ok)return 5;
 got={};e.noteOn(ch,next,100,s,emit);if(got.notes!=plain.notes||got.count!=plain.count)return 6;++cases;
 }if(!improved)return 7;std::cout<<cases<<" live voice leading cases\n";return 0;}
