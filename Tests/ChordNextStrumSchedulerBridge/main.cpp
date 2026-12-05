#include "MotionStrumSchedulerBridge.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int root=0;root<128;++root)for(int t=0;t<16;++t)for(int d=0;d<2;++d)for(int block:{7,32,64,128,512}){
 auto chord=motionBuildChord(root,{true,t,0,0});auto plan=motionChordTiming(chord,13,d!=0,96,7,5,42);MotionChordScheduler<10> q;
 if(!motionScheduleChord(q,plan,16,80)||q.size()!=std::size_t(2*plan.count))return 1;
 int cursor=0,on=0,off=0;bool ok=true;std::array<bool,128> held{};
 while(q.size()&&cursor<1024){q.process(block,[&](MotionScheduledNote e,int pos){
 bool found=false;for(int i=0;i<plan.count;++i){auto p=plan.events[i];if(e.note==p.note){found=true;ok=ok&&e.sample==p.delay+(e.on?0:80)&&e.velocity==(e.on?p.velocity:0);}}
 ok=ok&&found&&e.channel==16&&e.sample==cursor+pos&&pos>=0&&pos<block&&held[e.note]!=e.on;
 held[e.note]=e.on;if(e.on)++on;else ++off;});cursor+=block;}
 if(!ok||q.size()||on!=plan.count||off!=plan.count)return 2;
 ++cases;}
 MotionChordScheduler<3> small;auto p=motionChordTiming(motionBuildChord(60,{true,0,0,0}),12,false,90,0,0,0);
 if(motionScheduleChord(small,p,1,100)||small.size())return 3;
 MotionChordScheduler<10> q;p.events[1].note=p.events[0].note;if(motionScheduleChord(q,p,1,100)||q.size())return 4;
 std::cout<<cases<<" strum scheduler bridge cases\n";return 0;}
