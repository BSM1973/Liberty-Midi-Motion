#include "MotionCaptureExportBridge.h"
#include "MotionChordEngine.h"
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int root=0;root<128;++root)for(int type=0;type<16;++type){
 MotionChordCapture<16> cap;cap.start();MotionChordEngine engine;int tick=2400;bool ok=true;
 auto emit=[&](int c,int n,int v,bool on){ok=cap.append({tick,c,n,v,on})&&ok;};
 engine.noteOn(ch,root,100,{true,type,0,0},emit);tick+=480;engine.noteOff(ch,root,emit);
 std::vector<std::uint8_t> out{42};if(motionExportCapture(cap,out)||out!=std::vector<std::uint8_t>{42})return 1;cap.stop();
 if(!ok||!motionExportCapture(cap,out)||out.size()<30||out[22]!=0||out[23]!=(0x90|(ch-1)))return 2;
 std::vector<MotionExportEvent> expected;for(std::size_t i=0;i<cap.size();++i){auto e=cap.data()[i];expected.push_back({std::uint32_t(e.tick-2400),e.channel,e.note,e.velocity,e.on});}
 std::vector<std::uint8_t> reference;if(!motionExportChordMidi(expected.data(),expected.size(),reference)||out!=reference)return 3;++cases;
 }
 MotionChordCapture<2> c;std::vector<std::uint8_t> out{42};c.start();c.append({0,1,60,90,true});c.stop();if(motionExportCapture(c,out)||out!=std::vector<std::uint8_t>{42})return 4;
 c.start();c.append({0,1,60,90,true});c.append({1,1,60,0,false});c.append({2,1,61,90,true});if(motionExportCapture(c,out))return 5;
 c.start();c.append({0,1,60,0,false});c.stop();if(motionExportCapture(c,out))return 6;
 std::cout<<cases<<" capture export cases\n";return 0;}
