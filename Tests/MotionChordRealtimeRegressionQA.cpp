#include "MotionChordEngine.h"
#include <array>
#include <iostream>
int main(){unsigned cases=0;for(int ch=1;ch<=16;++ch)for(int root=12;root<=108;++root)for(int type=0;type<16;++type)for(int mode=0;mode<4;++mode){
 MotionChordEngine e;MotionChordSettings s{true,type,0,0};s.humanize=(mode&1)!=0;s.voiceLeading=(mode&2)!=0;
 std::array<int,128> held{};bool ok=true;auto emit=[&](int c,int n,int v,bool on){if(c!=ch||n<0||n>127){ok=false;return;}if(on){if(held[n]||v<1||v>127)ok=false;held[n]=1;}else{if(!held[n]||v)ok=false;held[n]=0;}};
 e.noteOn(ch,root,100,s,emit);e.noteOn(ch,root+1,80,s,emit);e.noteOn(ch,root,90,s,emit);e.noteOff(ch,root,emit);e.pedal(ch,true,emit);e.noteOff(ch,root,emit);e.noteOff(ch,root+1,emit);
 e.pedal(ch,false,emit);e.panic(ch,emit);
 if(!ok||e.activeOutputs())return 1;for(int x:held)if(x)return 2;
 e.noteOn(ch,root,100,s,emit);e.panic(0,emit);if(!ok||e.activeOutputs())return 3;for(int x:held)if(x)return 4;++cases;
 }std::cout<<cases<<" overlap sustain panic regression cases\n";return 0;}
