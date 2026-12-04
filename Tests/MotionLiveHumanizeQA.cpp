#include "MotionChordEngine.h"
#include <iostream>
int main(){unsigned cases=0;bool varied=false;
 for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root)for(int t=0;t<16;++t)for(int vel:{1,64,127}){
  MotionChordSettings s{true,t,0,0};s.humanize=true;
  if(!MotionChordSettings::decode(s.pack()).humanize||MotionChordSettings::decode(0).humanize)return 1;
  MotionChordEngine e;unsigned n=0,off=0;bool ok=true;auto expected=motionBuildChord(root,s);
  auto emit=[&](int c,int p,int v,bool on){if(on){ok=ok&&c==ch&&n<unsigned(expected.count)&&p==expected.notes[n]&&v==motionHumanize(0x4c494245u,n,vel,0,8).velocity;varied|=v!=vel;++n;}else{++off;ok=ok&&v==0;}};
  e.noteOn(ch,root,vel,s,emit);e.noteOff(ch,root,emit);
  if(!ok||n!=unsigned(expected.count)||off!=n||e.activeOutputs())return 2;
  s.humanize=false;unsigned plain=0;e.noteOn(ch,root,vel,s,[&](int,int,int v,bool on){if(on){ok=ok&&v==vel;++plain;}});e.panic(0,[](int,int,int,bool){});
  if(!ok||plain!=n||e.activeOutputs())return 3;++cases;
 }if(!varied)return 4;std::cout<<cases<<" live velocity cases\n";return 0;}
