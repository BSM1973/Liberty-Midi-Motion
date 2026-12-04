#include "MotionProgressionClock.h"
#include <vector>
#include <utility>
#include <iostream>
int main(){
 int cases=0;
 for(double bpm:{60.,120.,137.13,199.99})for(double duration:{0.5,1.,2.,4.})for(int size:{32,64,127,256,512,1024}){
  constexpr int length=480000;const double rate=bpm/(60.*48000.);
  std::vector<std::pair<int,int>> actual,expected;
  for(int start=0;start<length;start+=size)motionProgressionBoundaries(std::min(size,length-start),start*rate,rate,0.,duration,[&](int pos,int slot){actual.emplace_back(start+pos,slot);});
  for(int n=0;;++n){int pos=int(std::ceil(n*duration/rate-1e-8));if(pos>=length)break;expected.emplace_back(pos,n%4);}
  if(actual!=expected){std::cerr<<"grid mismatch "<<bpm<<" "<<duration<<" "<<size<<" "<<actual.size()<<" "<<expected.size()<<std::endl;return 1;}++cases;
 }
 std::cout<<cases<<" clock partition cases\n";
}
