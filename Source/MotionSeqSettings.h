#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
struct MotionSeqStep
{
    bool on=true;int pitch=0,velocity=100,gate=70,probability=100,ratchet=1;
    void sanitize()noexcept{pitch=std::clamp(pitch,-12,12);velocity=std::clamp(velocity,1,127);gate=std::clamp(gate,5,100);probability=std::clamp(probability,0,100);ratchet=std::clamp(ratchet,1,4);}
    unsigned pack()const noexcept{return (on?1u:0u)|((unsigned)(pitch+12)<<1)|((unsigned)velocity<<6)|((unsigned)gate<<13)|((unsigned)probability<<20)|((unsigned)(ratchet-1)<<27)|(1u<<29);}
    static MotionSeqStep decode(unsigned v)noexcept{MotionSeqStep t{(v&1u)!=0,(int)((v>>1)&31u)-12,(int)((v>>6)&127u),(int)((v>>13)&127u),(v&(1u<<29))?(int)((v>>20)&127u):100,(v&(1u<<29))?(int)((v>>27)&3u)+1:1};t.sanitize();return t;}
    bool operator==(const MotionSeqStep& t)const noexcept{return pack()==t.pack();}
};
struct MotionSeqSettings
{
    bool enabled=false;int rate=2,direction=0,length=16;
    std::array<MotionSeqStep,16> steps{};
    int swing=0,gateScale=100,velocityScale=100,transpose=0;
    void sanitize()noexcept{rate=std::clamp(rate,0,3);direction=std::clamp(direction,0,3);length=std::clamp((std::clamp(length,4,16)+2)/4,1,4)*4;for(auto& x:steps)x.sanitize();swing=std::clamp(swing,0,50);gateScale=std::clamp(gateScale,5,100);velocityScale=std::clamp(velocityScale,1,200);transpose=std::clamp(transpose,-12,12);}
    unsigned pack()const noexcept{return (enabled?1u:0u)|((unsigned)rate<<1)|((unsigned)direction<<3)|((unsigned)(length/4-1)<<5);}
    void read(unsigned v)noexcept{enabled=(v&1u)!=0;rate=(v>>1)&3u;direction=(v>>3)&3u;length=4*(((v>>5)&3u)+1);}
    unsigned feelPack()const noexcept{return (unsigned)swing|((unsigned)gateScale<<6)|((unsigned)velocityScale<<13)|((unsigned)(transpose+12)<<21);}
    void readFeel(unsigned v)noexcept{swing=v&63u;gateScale=(v>>6)&127u;velocityScale=(v>>13)&255u;transpose=(int)((v>>21)&31u)-12;}
    int feel(int i)const noexcept{return i==0?swing:i==1?gateScale:i==2?velocityScale:transpose;}
    void setFeel(int i,int v)noexcept{if(i==0)swing=v;else if(i==1)gateScale=v;else if(i==2)velocityScale=v;else transpose=v;sanitize();}
    bool operator==(const MotionSeqSettings& t)const noexcept{return pack()==t.pack()&&feelPack()==t.feelPack()&&steps==t.steps;}
    bool operator!=(const MotionSeqSettings& t)const noexcept{return !(*this==t);}
};
