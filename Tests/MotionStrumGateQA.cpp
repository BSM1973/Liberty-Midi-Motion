#include "MotionStrumGate.h"
#include "MotionStrumVoiceQueue.h"
#include <iostream>
int main(){unsigned cases=0;for(int rate:{44100,48000,88200,96000,192000})for(int g=0;g<4;++g)for(int ch=1;ch<=16;++ch)for(int root=36;root<=84;++root){
 int gate=motionStrumGateSamples(g,rate);if(gate!=std::lround(rate*motionStrumGateMs(g)/1000.0))return 1;
 MotionStrumVoiceQueue<16> q;MotionChordTimingPlan p{};p.count=1;p.events[0]={root,100,17};if(!q.schedule(p,ch,gate))return 2;
 int cursor=0,on=-1,off=-1;while(q.pending()&&cursor<gate+2048){q.process(512,[&](MotionScheduledNote e,int pos){if(e.on)on=cursor+pos;else off=cursor+pos;});cursor+=512;}
 if(on!=17||off!=17+gate||q.pending())return 3;++cases;
 }if(motionStrumGateMs(1)!=180)return 4;std::cout<<cases<<" gate duration cases\n";}
