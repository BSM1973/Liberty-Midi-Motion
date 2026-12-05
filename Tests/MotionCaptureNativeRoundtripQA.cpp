#include "MotionCaptureExportBridge.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <iostream>
int main(){unsigned cases=0;
 for(int ch=1;ch<=16;++ch)for(int note=0;note<128;++note)for(int ppq:{96,480,960})for(int gate:{1,127,128,480,16384}){
 MotionChordCapture<4> cap;cap.start();if(!cap.append({1000,ch,note,90,true})||!cap.append({1000+gate,ch,note,0,false}))return 1;cap.stop();
 std::vector<std::uint8_t> bytes;if(!motionExportCapture(cap,bytes,ppq))return 2;
 juce::MemoryInputStream in(bytes.data(),bytes.size(),false);juce::MidiFile file;
 if(!file.readFrom(in)||file.getNumTracks()!=1||file.getTimeFormat()!=ppq)return 3;
 const auto* tr=file.getTrack(0);int on=0,off=0;
 for(int i=0;i<tr->getNumEvents();++i){auto m=tr->getEventPointer(i)->message;
 if(m.isNoteOn()){if(m.getChannel()!=ch||m.getNoteNumber()!=note||m.getVelocity()!=90||m.getTimeStamp()!=0)return 4;++on;}
 if(m.isNoteOff()){if(m.getChannel()!=ch||m.getNoteNumber()!=note||m.getTimeStamp()!=gate)return 5;++off;}}
 if(on!=1||off!=1)return 6;++cases;
 }std::cout<<cases<<" native JUCE SMF round trips\n";return 0;}
