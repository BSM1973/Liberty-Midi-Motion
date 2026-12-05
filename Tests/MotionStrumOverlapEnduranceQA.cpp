#include "MotionStrumVoiceQueue.h"
#include <iostream>
#include <array>
int main(){
 unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int note=0;note<128;++note)for(int block:{1,7,32,64,127,512}){
 MotionStrumVoiceQueue<64> q;MotionChordTimingPlan p;p.count=1;p.events[0]={note,100,0};
 std::array<int,2048> held{};bool ok=true;int ons=0,offs=0;
 auto emit=[&](MotionScheduledNote e,int pos){if(e.channel!=ch||e.note!=note||pos<0){ok=false;return;}auto& n=held[(e.channel-1)*128+e.note];if(e.on){if(n||e.velocity!=100)ok=false;n=1;++ons;}else{if(!n||e.velocity)ok=false;n=0;++offs;}};
 if(!q.schedule(p,ch,100))return 1;p.events[0].delay=25;if(!q.schedule(p,ch,125))return 2;
 for(int t=0;t<200;t+=block)if(!q.process(block,emit))return 3;
 if(!ok||ons!=1||offs!=1||q.pending())return 4;
 p.events[0].delay=0;if(!q.schedule(p,ch,100)||!q.process(1,emit))return 5;
 p.events[0].delay=50;if(!q.schedule(p,ch,100))return 6;
 q.panic(emit);if(!q.process(512,emit)||!ok||ons!=2||offs!=2||q.pending())return 7;
 for(auto n:held)if(n)return 8;
 ++cases;
 }
 std::cout<<cases<<" overlapping strum and panic scenarios\n";return 0;
}
