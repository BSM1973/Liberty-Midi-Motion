#include "MotionChordTimingPlan.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int root=0;root<128;++root)for(int t=0;t<16;++t)for(int d=0;d<2;++d)for(int s:{0,1,128,2147483647})for(int j:{0,1,128,1000000})for(unsigned seed:{0u,42u,999u}){
  auto chord=motionBuildChord(root,{true,t,0,0});auto a=motionChordTiming(chord,s,d!=0,64,j,j?20:0,seed),b=motionChordTiming(chord,s,d!=0,64,j,j?20:0,seed);
  if(a.count!=chord.count||b.count!=a.count)return 1;
  for(int i=0;i<a.count;++i){auto x=a.events[i],y=b.events[i];if(x.note!=chord.notes[d?a.count-1-i:i]||x.velocity<1||x.velocity>127||x.delay<0||(i&&x.delay<a.events[i-1].delay)||x.delay!=y.delay||x.velocity!=y.velocity)return 2;
  if(!j&&(x.delay!=std::int64_t(i)*s||x.velocity!=64))return 3;}
  ++cases;
 }std::cout<<cases<<" combined timing plans\n";return 0;
}
