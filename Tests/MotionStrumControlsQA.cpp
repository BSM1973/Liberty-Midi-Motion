#include "MotionChordTimingPlan.h"
#include <iostream>
int main(){unsigned cases=0;for(int root=0;root<128;++root)for(int t=0;t<16;++t)for(int speed=0;speed<4;++speed)for(int dir=0;dir<2;++dir){
 MotionChordSettings s{true,t,0,0};s.strum=true;s.strumSpeed=speed;s.strumDown=dir!=0;auto decoded=MotionChordSettings::decode(s.pack());
 if(decoded.pack()!=s.pack()||decoded.strumSpeed!=speed||decoded.strumDown!=(dir!=0))return 1;
 int expected[]={12,6,24,48};if(motionStrumSpacingMs(decoded)!=expected[speed])return 2;
 auto chord=motionBuildChord(root,s);auto plan=motionChordTiming(chord,48*expected[speed],decoded.strumDown,100,0,0,0);
 if(plan.count!=chord.count)return 3;for(int i=0;i<plan.count;++i)if(plan.events[i].delay!=i*48*expected[speed]||plan.events[i].note!=chord.notes[dir?plan.count-1-i:i])return 4;++cases;
 }auto old=MotionChordSettings::decode(0);if(old.strum||old.strumDown||motionStrumSpacingMs(old)!=12)return 5;std::cout<<cases<<" strum control scenarios\n";return 0;}
