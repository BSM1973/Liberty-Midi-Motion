#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
struct MotionArpPattern
{
    std::array<std::uint32_t,4> words{0x33373337u,0x33373337u,0x33373337u,0x33373337u};
    int length=16;
    static constexpr int probabilities[4]={0,50,75,100};
    int step(int n)const noexcept {n=std::clamp(n,0,31);return (words[n/8]>>((n%8)*4))&7u;}
    int probability(int n)const noexcept{return probabilities[step(n)&3];}
    bool accent(int n)const noexcept{return (step(n)&4)!=0;}
    void setStep(int n,int value)noexcept
    {if(n<0||n>=32)return;const int shift=(n%8)*4;words[n/8]=(words[n/8]&~(15u<<shift))|((unsigned)(value&7)<<shift);}
    void sanitize()noexcept{length=(std::clamp(length,8,32)+4)/8*8;for(auto& w:words)w&=0x77777777u;}
    bool operator==(const MotionArpPattern& o)const noexcept{return length==o.length&&words==o.words;}
    bool operator!=(const MotionArpPattern& o)const noexcept{return !(*this==o);}
    static MotionArpPattern factory(int slot)noexcept
    {
        constexpr unsigned masks[]={0xffff,0xaaaa,0xb6db,0x1111,0x5555,0x7777,0x9999,0xeeee,0x9249,0x8421,0xf0f0,0xcccc,0xa5a5,0xd5d5,0xe739,0x7bde};
        MotionArpPattern p;slot=std::clamp(slot,0,15);
        for(int i=0;i<32;++i)p.setStep(i,((masks[slot]>>(i%16))&1u?3:0)|(i%4==0?4:0));
        return p;
    }
};
using MotionArpBank=std::array<MotionArpPattern,16>;
inline MotionArpBank motionDefaultArpBank()noexcept{MotionArpBank b;for(int i=0;i<16;++i)b[i]=MotionArpPattern::factory(i);return b;}
