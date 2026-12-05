#include "MotionCaptureNativeAdapter.h"
#include <iostream>
int main(){
 unsigned cases=0;
 for(int sr:{44100,48000,88200,96000,192000})for(int block:{32,64,127,256,512,1024})for(int bpm:{60,90,120,180,240})for(int ch:{1,8,16}){
 MotionCaptureNativeAdapter<8> rec;rec.start();juce::MidiBuffer m;
 m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);
 if(!rec.record(m,block,sr,bpm))return 1;
 m.clear();int shortBlock=block/2+1;
 if(!rec.record(m,shortBlock,sr,bpm*2))return 2;
 m.addEvent(juce::MidiMessage::noteOff(ch,60),shortBlock-1);
 if(!rec.record(m,shortBlock,sr,bpm/2.0))return 3;
 rec.stop();std::vector<std::uint8_t> bytes;if(!rec.exportMidi(bytes))return 4;
 juce::MemoryInputStream input(bytes.data(),bytes.size(),false);juce::MidiFile file;
 if(!file.readFrom(input)||file.getNumTracks()!=1||file.getTimeFormat()!=480)return 5;
 double expected=std::llround((block*bpm+shortBlock*bpm*2+(shortBlock-1)*bpm/2.0)*8.0/sr);
 int on=0,off=0;auto* track=file.getTrack(0);
 for(int i=0;i<track->getNumEvents();++i){auto msg=track->getEventPointer(i)->message;
 if(msg.isNoteOn()){if(msg.getChannel()!=ch||msg.getNoteNumber()!=60||msg.getTimeStamp()!=0)return 6;++on;}
 else if(msg.isNoteOff()){if(msg.getChannel()!=ch||msg.getNoteNumber()!=60||msg.getTimeStamp()!=expected)return 7;++off;}}
 if(on!=1||off!=1)return 8;++cases;
 }
 std::cout<<cases<<" capture timing cases\n";return 0;
}
