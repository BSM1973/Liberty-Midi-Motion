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
    std::array<char,64> name{};
    int swing=0,gateScale=100,velocityScale=100,transpose=0,slot=0,randomAmount=50;
    void sanitize()noexcept{rate=std::clamp(rate,0,3);direction=std::clamp(direction,0,3);length=std::clamp((std::clamp(length,4,16)+2)/4,1,4)*4;for(auto& x:steps)x.sanitize();swing=std::clamp(swing,0,50);gateScale=std::clamp(gateScale,5,100);velocityScale=std::clamp(velocityScale,1,200);transpose=std::clamp(transpose,-12,12);slot=std::clamp(slot,0,15);randomAmount=std::clamp(randomAmount,0,100);name.back()=0;}
    unsigned pack()const noexcept{return (enabled?1u:0u)|((unsigned)rate<<1)|((unsigned)direction<<3)|((unsigned)(length/4-1)<<5)|((unsigned)slot<<7)|((unsigned)randomAmount<<11)|(1u<<18);}
    void read(unsigned v)noexcept{enabled=(v&1u)!=0;rate=(v>>1)&3u;direction=(v>>3)&3u;length=4*(((v>>5)&3u)+1);slot=(v>>7)&15u;randomAmount=(v&(1u<<18))?(int)((v>>11)&127u):50;randomAmount=std::clamp(randomAmount,0,100);}
    unsigned feelPack()const noexcept{return (unsigned)swing|((unsigned)gateScale<<6)|((unsigned)velocityScale<<13)|((unsigned)(transpose+12)<<21);}
    void readFeel(unsigned v)noexcept{swing=v&63u;gateScale=(v>>6)&127u;velocityScale=(v>>13)&255u;transpose=(int)((v>>21)&31u)-12;}
    int feel(int i)const noexcept{return i==0?swing:i==1?gateScale:i==2?velocityScale:transpose;}
    void setFeel(int i,int v)noexcept{if(i==0)swing=v;else if(i==1)gateScale=v;else if(i==2)velocityScale=v;else transpose=v;sanitize();}
    bool operator==(const MotionSeqSettings& t)const noexcept{return pack()==t.pack()&&feelPack()==t.feelPack()&&steps==t.steps&&name==t.name;}
    bool operator!=(const MotionSeqSettings& t)const noexcept{return !(*this==t);}
};

using MotionSeqBank=std::array<MotionSeqSettings,16>;
inline MotionSeqSettings motionFactorySeq(int slot)noexcept
{
    MotionSeqSettings v;v.slot=std::clamp(slot,0,15);if(v.slot==0)return v;
    constexpr unsigned masks[]={0xffff,0xaaaa,0xb6db,0xd5d5,0xeeee,0x9999,0x7777,0xa5a5,0x9249,0x8421,0xf0f0,0xcccc,0xe739,0x7bde,0xff55,0xf7df};
    constexpr int pitches[8]={0,3,7,12,0,-5,7,10};
    for(int i=0;i<16;++i){auto& x=v.steps[i];x.on=((masks[v.slot]>>i)&1u)!=0;x.pitch=pitches[(i*(1+v.slot%3)+v.slot)%8];x.velocity=80+(i*11+v.slot*7)%48;x.gate=40+(i*13+v.slot*9)%61;x.probability=(i+v.slot)%7==0?75:100;x.ratchet=(i+v.slot)%5==0?2:1;}
    v.swing=v.slot%4*10;return v;
}
inline MotionSeqBank motionDefaultSeqBank()noexcept{MotionSeqBank bank;for(int i=0;i<16;++i)bank[i]=motionFactorySeq(i);return bank;}
inline MotionSeqSettings motionSeqStored(MotionSeqSettings v,int slot)noexcept{v.enabled=false;v.slot=slot;v.sanitize();return v;}
inline void motionTransformSeq(MotionSeqSettings& v,int action,std::uint32_t& random)noexcept
{
    const int n=v.length;
    if(action==2){for(int i=0;i<n;++i){v.steps[i]=MotionSeqStep{};v.steps[i].on=false;}}
    else if(action==3)
    {
        auto draw=[&](int low,int high){random^=random<<13;random^=random>>17;random^=random<<5;return low+(int)(random%(unsigned)(high-low+1));};
        const int amount=v.randomAmount;if(!amount)return;
        auto blend=[&](int a,int b){const int d=(b-a)*amount;return a+(d>=0?d+50:d-50)/100;};
        for(int i=0;i<n;++i){auto& x=v.steps[i];if(draw(0,99)<amount)x.on=draw(0,3)!=0;x.pitch=blend(x.pitch,draw(-12,12));x.velocity=blend(x.velocity,draw(1,127));x.gate=blend(x.gate,draw(5,100));x.probability=blend(x.probability,draw(0,100));x.ratchet=blend(x.ratchet,draw(1,4));}
    }
    else if(action==4)std::rotate(v.steps.begin(),v.steps.begin()+1,v.steps.begin()+n);
    else if(action==5)std::rotate(v.steps.begin(),v.steps.begin()+n-1,v.steps.begin()+n);
    else if(action==6)std::reverse(v.steps.begin(),v.steps.begin()+n);
    else if(action==7)for(int i=0;i<n;++i)v.steps[i].pitch=-v.steps[i].pitch;
    v.sanitize();
}
