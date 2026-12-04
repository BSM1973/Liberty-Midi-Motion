#pragma once
#include <vector>
#include <cstdint>
#include <cstddef>
struct MotionExportEvent{std::uint32_t tick;int channel,note,velocity;bool on;};
inline void motionWriteBE(std::vector<std::uint8_t>& out,std::uint32_t x,int n){for(int i=n-1;i>=0;--i)out.push_back(std::uint8_t(x>>(8*i)));}
inline void motionWriteVLQ(std::vector<std::uint8_t>& out,std::uint32_t x){std::uint8_t bytes[5];int n=0;bytes[n++]=std::uint8_t(x&127);while((x>>=7)!=0)bytes[n++]=std::uint8_t((x&127)|128);while(n)out.push_back(bytes[--n]);}
inline bool motionExportChordMidi(const MotionExportEvent* events,std::size_t count,std::vector<std::uint8_t>& out,int ppq=480){
 if((count&&!events)||ppq<1||ppq>32767||count>1000000)return false;
 std::vector<std::uint8_t> track;std::uint32_t last=0;
 for(std::size_t i=0;i<count;++i){auto e=events[i];if(e.tick<last||e.tick-last>0x0fffffffu||e.channel<1||e.channel>16||e.note<0||e.note>127||e.velocity<0||e.velocity>127||(e.on&&!e.velocity))return false;
 motionWriteVLQ(track,e.tick-last);last=e.tick;track.push_back(std::uint8_t((e.on?0x90:0x80)|(e.channel-1)));track.push_back(std::uint8_t(e.note));track.push_back(std::uint8_t(e.on?e.velocity:0));}
 track.insert(track.end(),{0,0xff,0x2f,0});std::vector<std::uint8_t> file{'M','T','h','d'};motionWriteBE(file,6,4);motionWriteBE(file,0,2);motionWriteBE(file,1,2);motionWriteBE(file,std::uint32_t(ppq),2);file.insert(file.end(),{'M','T','r','k'});motionWriteBE(file,std::uint32_t(track.size()),4);file.insert(file.end(),track.begin(),track.end());out.swap(file);return true;
}
