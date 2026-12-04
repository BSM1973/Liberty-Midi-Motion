#include "MotionChordScheduler.h"
#include <iostream>
#include <vector>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int note=0;note<128;++note)for(int block:{1,7,32,64,127,512}){
 MotionChordScheduler<8> q;std::vector<std::int64_t> seen;bool ok=true;
 for(int d:{128,0,64,64,256})if(!q.schedule(d,ch,note,100,d!=256))return 1;
 int cursor=0;auto emit=[&](MotionScheduledNote e,int offset){seen.push_back(cursor+offset);ok=ok&&e.channel==ch&&e.note==note&&offset>=0&&offset<block&&e.sample==cursor+offset;};
 while(cursor<=256){if(!q.process(block,emit))return 2;cursor+=block;}
 if(!ok||seen!=std::vector<std::int64_t>{0,64,64,128,256}||q.size())return 3;++cases;
 }
 MotionChordScheduler<1> q;if(!q.schedule(0,1,60,90,true)||q.schedule(1,1,61,90,true))return 4;q.clear();if(q.size()||q.schedule(-1,1,60,90,true)||q.schedule(0,0,60,90,true))return 5;
 std::cout<<cases<<" scheduler partition cases\n";return 0;}
