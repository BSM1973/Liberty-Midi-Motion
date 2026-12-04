#include "MotionChordCapture.h"
#include "MotionChordEngine.h"
#include <iostream>
int main(){
 unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root)for(int t=0;t<16;++t){
 MotionChordCapture<16> c;MotionChordEngine engine;c.start();int tick=10;bool ok=true;
 auto emit=[&](int channel,int note,int velocity,bool on){ok=c.append({tick,channel,note,velocity,on})&&ok;};
 engine.noteOn(ch,root,100,{true,t,0,0},emit);auto n=c.size();tick=20;engine.noteOff(ch,root,emit);c.stop();
 if(!ok||n==0||c.size()!=2*n||engine.activeOutputs()!=0)return 1;
 for(std::size_t i=0;i<n;++i){auto a=c.data()[i],b=c.data()[n+i];if(!a.on||b.on||a.note!=b.note||a.channel!=ch||b.channel!=ch||a.tick!=10||b.tick!=20||b.velocity!=0)return 2;}
 if(c.append({30,ch,root,100,true}))return 3;++cases;
 }
 MotionChordCapture<2> c;c.start();if(!c.append({1,1,60,100,true})||c.append({0,1,60,0,false})||c.append({1,0,60,100,true})||!c.append({2,1,60,0,false})||c.append({3,1,61,100,true})||!c.overflowed()||c.isRecording()||c.size()!=2)return 4;
 c.start();if(c.size()!=0||c.overflowed()||!c.isRecording())return 5;
 std::cout<<cases<<" capture round trips plus overflow and restart\n";return 0;
}
