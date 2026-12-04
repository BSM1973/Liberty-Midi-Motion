#include "MotionChordAutomation.h"
#include <iostream>
std::array<int,7> vals(MotionChordSettings s){return {int(s.enabled),s.type,s.inversion,s.voicing,s.progression,s.tonic,int(s.minor)};}
int main(){unsigned cases=0;
 for(int t=0;t<16;++t)for(int v=0;v<6;++v)for(int p=0;p<7;++p)for(int cc=-1;cc<=128;++cc){
  MotionChordSettings s{true,t,3,v,7,10,true};auto param=static_cast<MotionChordParameter>(p);auto before=vals(s);
  std::atomic<unsigned> word{s.pack()};if(!motionTryChordCC(word,param,cc))return 1;
  auto after=vals(MotionChordSettings::decode(word.load()));for(int j=0;j<7;++j)if(after[j]!=(j==p?(std::clamp(cc,0,127)*motionChordParamMax(param)+63)/127:before[j]))return 2;
  ++cases;
 }std::cout<<cases<<" chord automation state cases\n";return 0;
}
