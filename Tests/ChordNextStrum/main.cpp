#include "MotionStrum.h"
#include <iostream>
int main(){unsigned cases=0;
for(int r=0;r<128;++r)for(int t=0;t<16;++t)for(int inv=0;inv<5;++inv)for(int v=0;v<6;++v)for(int d=0;d<2;++d)for(int s:{-1,0,1,128,2147483647}){
 auto chord=motionBuildChord(r,{true,t,inv,v});auto a=motionStrum(chord,s,d!=0);
 if(a.count!=chord.count)return 1;
 for(int i=0;i<a.count;++i)if(a.events[i].note!=chord.notes[d?a.count-1-i:i]||a.events[i].delay!=std::int64_t(i)*std::max(0,s))return 2;
 ++cases;
}std::cout<<cases<<" strum plans\n";return 0;}
