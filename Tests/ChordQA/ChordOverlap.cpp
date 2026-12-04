#include "MotionChordEngine.h"
#include <iostream>
int main(){
 int cases=0;
 for(int t=0;t<16;++t)for(int u=0;u<16;++u)for(int shift=1;shift<=12;++shift){
  MotionChordEngine e;std::array<bool,128> live{};bool ok=true;
  auto emit=[&](int ch,int n,int,bool on){if(ch!=3||live[n]==on)ok=false;live[n]=on;};
  MotionChordSettings a{true,t,1,1},b{true,u,2,2};
  auto ca=motionBuildChord(48,a),cb=motionBuildChord(48+shift,b);
  e.noteOn(3,48,100,a,emit);e.noteOn(3,48+shift,90,b,emit);
  std::array<bool,128> expected{};for(int i=0;i<ca.count;++i)expected[ca.notes[i]]=true;for(int i=0;i<cb.count;++i)expected[cb.notes[i]]=true;
  if(!ok||live!=expected)return 1;
  e.noteOff(3,48,emit);expected.fill(false);for(int i=0;i<cb.count;++i)expected[cb.notes[i]]=true;if(!ok||live!=expected)return 2;
  e.noteOff(3,48+shift,emit);if(!ok||e.activeOutputs())return 3;++cases;
 }
 std::cout<<"Overlapping chord cases "<<cases<<std::endl;
}
