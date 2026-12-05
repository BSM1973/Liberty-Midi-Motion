#include "MotionChordEngine.h"
#include "MotionStrumVoiceQueue.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <algorithm>
int main(){
 using Clock=std::chrono::steady_clock;
 constexpr int iterations=20000;
 std::cout<<"mode,median_ns,p95_ns,p99_ns,max_ns,events,engine_bytes,queue_bytes\n";
 for(int mode=0;mode<4;++mode){
 MotionChordEngine engine;MotionChordSettings settings{true,14,1,1};settings.humanize=(mode&1)!=0;settings.voiceLeading=(mode&2)!=0;
 std::vector<long long> elapsed;elapsed.reserve(iterations);unsigned long long events=0;
 auto emit=[&](int,int,int,bool){++events;};
 for(int i=0;i<iterations;++i){int ch=i%16+1,root=36+i%48;auto t=Clock::now();engine.noteOn(ch,root,100,settings,emit);engine.noteOff(ch,root,emit);auto d=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();elapsed.push_back(d);}
 if(engine.activeOutputs()||!events)return 1;
 std::sort(elapsed.begin(),elapsed.end());std::cout<<mode<<","<<elapsed[iterations/2]<<","<<elapsed[iterations*95/100]<<","<<elapsed[iterations*99/100]<<","<<elapsed.back()<<","<<events<<","<<sizeof(MotionChordEngine)<<","<<sizeof(MotionStrumVoiceQueue<4096>)<<"\n";
 }return 0;}
