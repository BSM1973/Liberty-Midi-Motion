#include "MotionStrumVoiceQueue.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root)for(int block:{1,7,32,64,128,512}){
 MotionStrumVoiceQueue<32> q;MotionChordTimingPlan a{},b{};a.count=b.count=1;a.events[0]={root,90,0};b.events[0]={root,110,20};
 if(!q.schedule(a,ch,60)||!q.schedule(b,ch,80))return 1;
 int cursor=0,on=0,off=0;bool ok=true;
 while(cursor<=100){if(!q.process(block,[&](MotionScheduledNote e,int pos){ok=ok&&e.channel==ch&&e.note==root&&pos>=0&&pos<block;if(e.on){++on;ok=ok&&cursor+pos==0&&e.velocity==90;}else{++off;ok=ok&&cursor+pos==100;}}))return 2;cursor+=block;}
 if(!ok||on!=1||off!=1||q.pending())return 3;
 if(!q.schedule(a,ch,60)||!q.schedule(b,ch,80))return 4;
 q.process(1,[&](MotionScheduledNote,int){});int panic=0;q.panic([&](MotionScheduledNote e,int pos){if(!e.on&&e.channel==ch&&e.note==root&&pos==0)++panic;});
 if(panic!=1||q.pending())return 5;
 q.process(512,[&](MotionScheduledNote,int){ok=false;});if(!ok)return 6;
 ++cases;
 }std::cout<<cases<<" overlap and panic cases\n";return 0;}
