#include "MotionChordLearn.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int cc=0;cc<120;++cc)for(int p=0;p<7;++p){
  MotionChordLearn l;std::atomic<unsigned> word{MotionChordSettings{}.pack()};l.arm(p);
  if(l.observe(0,cc,127,word)||l.armed()!=p)return 1;
  if(!l.observe(ch,cc,127,word)||l.armed()!=-1||l.snapshot()[p]!=MotionChordLearn::key(ch,cc))return 2;
  auto expected=motionChordApplyCC(MotionChordSettings{},static_cast<MotionChordParameter>(p),127);
  if(word.load()!=expected.pack())return 3;
  auto before=word.load();if(l.observe(ch,120,0,word)||word.load()!=before)return 4;
  l.arm((p+1)%7);if(!l.observe(ch,cc,0,word)||l.snapshot()[p]!=-1)return 5;
  MotionChordLearn restored;restored.restore(l.snapshot());if(restored.snapshot()!=l.snapshot()||!restored.observe(ch,cc,127,word))return 6;
  ++cases;
 }
 MotionChordLearn l;l.restore({1,1,-1,2048,120,0,-1});if(l.snapshot()!=std::array<int,7>{-1,1,-1,-1,-1,0,-1})return 7;
 std::cout<<cases<<" MIDI learn scenarios\n";return 0;}
