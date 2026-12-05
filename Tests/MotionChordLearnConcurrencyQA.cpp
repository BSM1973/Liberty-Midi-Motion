#include "MotionChordLearn.h"
#include <thread>
#include <iostream>
int main(){MotionChordLearn learn;std::atomic<unsigned> word{MotionChordSettings{true,0,0,0}.pack()};std::atomic<bool> start{false},valid{true};
 auto check=[&](std::array<int,7> r){for(int i=0;i<7;++i){if(r[i]<-1||r[i]>=2048||(r[i]>=0&&r[i]%128>=120))valid=false;for(int j=0;j<i;++j)if(r[i]>=0&&r[i]==r[j])valid=false;}};
 std::thread control([&]{while(!start.load())std::this_thread::yield();for(int i=0;i<20000;++i){std::array<int,7> r{{-1,74,75,76,77,78,79}};r[1]=(i%16)*128+74;learn.restore(r);check(learn.snapshot());learn.arm(i%6+1);}});
 start=true;for(int i=0;i<100000;++i){learn.observe(i%16+1,74+i%6,i%128,word);if(i%128==0)check(learn.snapshot());}
 control.join();check(learn.snapshot());if(!valid)return 1;
 learn.restore({-1,74,75,76,77,78,79});if(!learn.observe(1,74,127,word)||MotionChordSettings::decode(word.load()).type!=15)return 2;
 std::cout<<"100000 MIDI observations, 20000 control restores\n";return 0;}
