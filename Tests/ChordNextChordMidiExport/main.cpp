#include "MotionChordMidiExport.h"
#include <iostream>
int main(){unsigned cases=0;for(int ch=1;ch<=16;++ch)for(int n=0;n<128;++n)for(std::uint32_t tick:{0u,127u,128u,16383u,16384u,0x0fffffffu}){
 MotionExportEvent e[]={{0,ch,n,100,true},{tick,ch,n,0,false}};std::vector<std::uint8_t> out;
 if(!motionExportChordMidi(e,2,out)||out.size()<30||out[0]!='M'||out[14]!='M'||out[22]!=0||out[23]!=(0x90|(ch-1))||out[24]!=n||out[25]!=100)return 1;
 unsigned len=0;for(int i=18;i<22;++i)len=(len<<8)|out[i];if(len!=out.size()-22)return 2;
 std::size_t i=26;std::uint32_t d=0;int k=0;for(;;){if(i>=out.size()||++k>4)return 3;auto x=out[i++];d=(d<<7)|(x&127);if(!(x&128))break;}
 if(d!=tick||out[i++]!=(0x80|(ch-1))||out[i++]!=n||out[i++]!=0||out[i++]!=0||out[i++]!=0xff||out[i++]!=0x2f||out[i++]!=0||i!=out.size())return 4;++cases;
 }std::vector<std::uint8_t> out{42};MotionExportEvent e{0,0,60,100,true};if(motionExportChordMidi(&e,1,out)||out!=std::vector<std::uint8_t>{42})return 5;
 std::cout<<cases<<" standard MIDI file round trips\n";return 0;}
