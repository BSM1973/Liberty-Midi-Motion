#include "MotionChordEngine.h"
#include <iostream>
int main(){
 for(unsigned x=0;x<65536;++x){auto s=MotionChordSettings::decode(x);if(s.type<0||s.type>15||s.inversion<0||s.inversion>4||s.voicing<0||s.voicing>2)return 1;if(MotionChordSettings::decode(s.pack()).pack()!=s.pack())return 2;}
 MotionChordEngine e;std::array<bool,128> active{};bool ok=true;
 auto emit=[&](int ch,int n,int,bool on){if(ch!=1||active[n]==on)ok=false;active[n]=on;};
 for(int t=0;t<16;++t)for(int v=0;v<3;++v){
  e.noteOn(1,60,100,{true,t,0,v},emit);auto before=active;
  e.noteOn(1,60,100,{true,(t+1)%16,3,(v+1)%3},emit);
  if(!ok||before!=active)return 3;
  e.noteOff(1,60,emit);if(before!=active)return 4;
  e.noteOff(1,60,emit);if(!ok||e.activeOutputs())return 5;
 }
 std::cout<<"65536 encoded states and 48 held-settings transitions\n";
}
