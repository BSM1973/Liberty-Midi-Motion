#pragma once
#include <algorithm>
#include <array>
#include "MotionArpPattern.h"
struct MotionArpSettings
{
    bool enabled=false;int rate=4,octaves=1,mode=0,gate=70;
    bool hold=false,latch=false,retrigger=false;
    int swing=0,velocity=100,repeat=1,probability=100,accent=0;
    int pattern=0;
    static constexpr std::array<double,12> quarters{4.,2.,1.,.5,.25,.125,2./3,1./3,1./6,1./12,.75,.375};
    void sanitize() noexcept{rate=std::clamp(rate,0,11);octaves=std::clamp(octaves,1,8);mode=std::clamp(mode,0,8);gate=std::clamp(gate,5,100);swing=std::clamp(swing,0,50);velocity=std::clamp(velocity,1,200);repeat=std::clamp(repeat,1,4);probability=std::clamp(probability,0,100);accent=std::clamp(accent,0,100);pattern=std::clamp(pattern,0,15);}
    int pack() const noexcept{return (enabled?1:0)|(rate<<1)|((octaves-1)<<5)|((mode&7)<<8)|(gate<<11)|((mode>>3)<<18)|(hold?1<<19:0)|(latch?1<<20:0)|(retrigger?1<<21:0)|(pattern<<22);}
    static MotionArpSettings unpack(int p) noexcept
    {
        if(p<0||p>=67108864)return {};
        MotionArpSettings a{(p&1)!=0,(p>>1)&15,((p>>5)&7)+1,((p>>8)&7)|((p>>18)&1)*8,(p>>11)&127,(p&(1<<19))!=0,(p&(1<<20))!=0,(p&(1<<21))!=0};a.pattern=(p>>22)&15;a.sanitize();return a;
    }
    int dynamicsPack()const noexcept{return swing|(velocity<<6)|((repeat-1)<<14)|(probability<<16)|(accent<<23);}
    void readDynamics(int p)noexcept
    {
        if(p<0||p>=1073741824)return;
        swing=p&63;velocity=(p>>6)&255;repeat=((p>>14)&3)+1;probability=(p>>16)&127;accent=(p>>23)&127;sanitize();
    }
    static MotionArpSettings decode(int p,int d)noexcept{auto a=unpack(p);a.readDynamics(d);return a;}
    bool operator==(const MotionArpSettings& o) const noexcept{return pack()==o.pack()&&dynamicsPack()==o.dynamicsPack();}
    int dynamic(int i)const noexcept
    {switch(i){case 0:return gate;case 1:return swing;case 2:return velocity;case 3:return repeat;case 4:return probability;default:return accent;}}
    void setDynamic(int i,int v)noexcept
    {switch(i){case 0:gate=v;break;case 1:swing=v;break;case 2:velocity=v;break;case 3:repeat=v;break;case 4:probability=v;break;case 5:accent=v;break;}sanitize();}
};
