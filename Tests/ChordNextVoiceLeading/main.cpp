#include "MotionVoiceLeading.h"
#include <iostream>
int main(){unsigned cases=0;bool improved=false;
for(int r=24;r<=84;r+=2)for(int p=24;p<=84;p+=3)for(int t=0;t<16;++t)for(int v=0;v<6;++v){
 auto previous=motionBuildChord(p,{true,0,0,0});MotionChordSettings s{true,t,0,v};
 auto baseline=motionBuildChord(r,s),out=motionVoiceLead(previous,r,s);
 if(out.count!=baseline.count||motionVoiceCost(previous,out)>motionVoiceCost(previous,baseline))return 1;
 std::array<int,12> x{},y{};for(int j=0;j<out.count;++j){++x[out.notes[j]%12];++y[baseline.notes[j]%12];if(j&&out.notes[j]<=out.notes[j-1])return 2;}
 if(x!=y)return 3;if(motionVoiceCost(previous,out)<motionVoiceCost(previous,baseline))improved=true;++cases;
}if(!improved)return 4;std::cout<<cases<<" voice leading cases\n";return 0;}
