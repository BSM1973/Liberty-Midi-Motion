#pragma once
#include <algorithm>
#include <array>
struct MotionArpSettings
{
    bool enabled=false;int rate=4,octaves=1,mode=0,gate=70;
    static constexpr std::array<double,12> quarters{4.,2.,1.,.5,.25,.125,2./3,1./3,1./6,1./12,.75,.375};
    void sanitize() noexcept{rate=std::clamp(rate,0,11);octaves=std::clamp(octaves,1,8);mode=std::clamp(mode,0,5);gate=std::clamp(gate,5,100);}
    int pack() const noexcept{return (enabled?1:0)|(rate<<1)|((octaves-1)<<5)|(mode<<8)|(gate<<11);}
    static MotionArpSettings unpack(int p) noexcept
    {
        if(p<0||p>=262144)return {};
        MotionArpSettings a{(p&1)!=0,(p>>1)&15,((p>>5)&7)+1,(p>>8)&7,(p>>11)&127};a.sanitize();return a;
    }
    bool operator==(const MotionArpSettings& o) const noexcept{return pack()==o.pack();}
};
