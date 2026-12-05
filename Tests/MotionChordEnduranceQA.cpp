#include "MotionChordEngine.h"
#include <array>
#include <iostream>
#include <cstdint>
int main(){
 MotionChordEngine engine;std::array<std::array<unsigned char,128>,16> held{};
 bool valid=true;unsigned long long messages=0;
 auto emit=[&](int ch,int n,int v,bool on){if(ch<1||ch>16||n<0||n>127){valid=false;return;}auto& cell=held[ch-1][n];if(on){if(cell||v<1||v>127)valid=false;cell=1;}else{if(!cell||v!=0)valid=false;cell=0;}++messages;};
 uint32_t rng=0x4c494245u;auto next=[&](){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;};
 constexpr int cycles=10000;
 for(int k=0;k<cycles;++k){int ch=int(next()%16)+1;MotionChordSettings s{true,int(next()%16),int(next()%5),int(next()%6)};s.humanize=k%2;s.voiceLeading=k%4==0;s.humanizeAmount=k%33;
 int root=24+int(next()%72),second=root+1;engine.noteOn(ch,root,100,s,emit);engine.noteOn(ch,second,80,s,emit);engine.pedal(ch,true,emit);engine.noteOff(ch,root,emit);engine.noteOff(ch,second,emit);engine.pedal(ch,false,emit);if(k%127==0)engine.panic(0,emit);
 if(!valid||engine.activeOutputs())return 1;
 }
 engine.panic(0,emit);for(auto c:held)for(auto x:c)if(x)return 2;
 std::cout<<cycles<<" deterministic stress cycles; "<<messages<<" output messages\n";return 0;}
