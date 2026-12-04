#include "MotionChordEngine.h"
#include <iostream>
int main(){int cases=0;for(int ch=1;ch<=16;++ch)for(int pr=1;pr<=8;++pr)for(int key=0;key<12;++key)for(bool minor:{false,true}){
 MotionChordEngine e;std::array<bool,128> live{},expected{};bool ok=true;
 auto emit=[&](int c,int n,int,bool on){if(c!=ch||live[n]==on)ok=false;live[n]=on;};
 MotionChordSettings s{true,0,1,1,pr,key,minor};for(int n=48;n<52;++n)e.noteOn(ch,n,100,s,emit);
 for(int released=48;released<52;++released){e.noteOff(ch,released,emit);expected.fill(false);for(int remaining=released+1;remaining<52;++remaining){auto notes=motionBuildChord(remaining,s);for(int i=0;i<notes.count;++i)expected[notes.notes[i]]=true;}if(!ok||live!=expected)return 1;}
 if(e.activeOutputs())return 2;++cases;
 }std::cout<<cases<<" progression overlap release cases\n";}
