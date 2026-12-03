#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
struct MotionSeqStep
{
    bool on=true;int pitch=0,velocity=100,gate=70;
    void sanitize()noexcept{pitch=std::clamp(pitch,-12,12);velocity=std::clamp(velocity,1,127);gate=std::clamp(gate,5,100);}
    unsigned pack()const noexcept{return (on?1u:0u)|((unsigned)(pitch+12)<<1)|((unsigned)velocity<<6)|((unsigned)gate<<13);}
    static MotionSeqStep decode(unsigned v)noexcept{MotionSeqStep t{(v&1u)!=0,(int)((v>>1)&31u)-12,(int)((v>>6)&127u),(int)((v>>13)&127u)};t.sanitize();return t;}
    bool operator==(const MotionSeqStep& t)const noexcept{return pack()==t.pack();}
};
struct MotionSeqSettings
{
    bool enabled=false;int rate=2,direction=0,length=16;
    std::array<MotionSeqStep,16> steps{};
    void sanitize()noexcept{rate=std::clamp(rate,0,3);direction=std::clamp(direction,0,3);length=std::clamp((std::clamp(length,4,16)+2)/4,1,4)*4;for(auto& x:steps)x.sanitize();}
    unsigned pack()const noexcept{return (enabled?1u:0u)|((unsigned)rate<<1)|((unsigned)direction<<3)|((unsigned)(length/4-1)<<5);}
    void read(unsigned v)noexcept{enabled=(v&1u)!=0;rate=(v>>1)&3u;direction=(v>>3)&3u;length=4*(((v>>5)&3u)+1);}
    bool operator==(const MotionSeqSettings& t)const noexcept{return pack()==t.pack()&&steps==t.steps;}
    bool operator!=(const MotionSeqSettings& t)const noexcept{return !(*this==t);}
};
