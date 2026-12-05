#include "MotionChordEngine.h"
#include <iostream>
int main(){unsigned cases=0;for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root)for(int depth:{0,8,16,24,32})for(int vel:{1,64,127}){
 MotionChordEngine e;MotionChordSettings s{true,0,0,0};s.humanize=true;s.humanizeAmount=depth;unsigned index=0,off=0;bool ok=true;
 auto emit=[&](int c,int,int v,bool on){if(on){ok=ok&&c==ch&&v==motionHumanize(0x4c494245u,index++,vel,0,depth).velocity;}else ++off;};
 e.noteOn(ch,root,vel,s,emit);e.noteOff(ch,root,emit);if(!ok||off!=index||e.activeOutputs())return 1;++cases;
 }std::cout<<cases<<" humanization depth cases\n";}
