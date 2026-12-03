#include "MotionSeqSettings.h"
#include "MotionArpSettings.h"
#include <iostream>
int main()
{
    int fields=0,transforms=0,arpCases=0;
    for(int slot=0;slot<16;++slot)for(int step=0;step<16;++step)
    {
        const auto initial=motionFactorySeq(slot).steps[step];
        for(int field=0;field<6;++field)
        {
            const int lows[]={0,-12,1,5,0,1},highs[]={1,12,127,100,100,4};
            for(int value=lows[field];value<=highs[field];++value)
            {
                auto s=initial;
                switch(field){case 0:s.on=value!=0;break;case 1:s.pitch=value;break;case 2:s.velocity=value;break;case 3:s.gate=value;break;case 4:s.probability=value;break;case 5:s.ratchet=value;break;}
                s.sanitize();if(!(MotionSeqStep::decode(s.pack())==s)){std::cerr<<"SEQ field "<<slot<<"/"<<step<<"/"<<field<<"/"<<value<<std::endl;return 1;}++fields;
            }
        }
        const unsigned legacy=initial.pack()&((1u<<20)-1);
        auto migrated=MotionSeqStep::decode(legacy);
        if(migrated.probability!=100||migrated.ratchet!=1||migrated.pitch!=initial.pitch||migrated.velocity!=initial.velocity||migrated.gate!=initial.gate||migrated.on!=initial.on)return 2;
    }
    for(int slot=0;slot<16;++slot)for(int length:{4,8,12,16})
    {
        auto initial=motionFactorySeq(slot);initial.length=length;std::uint32_t rng=0x491ca8b5;
        for(auto pair:std::array<std::array<int,2>,3>{{{{4,5}},{{6,6}},{{7,7}}}})
        {
            auto v=initial;motionTransformSeq(v,pair[0],rng);
            for(int i=length;i<16;++i)if(!(v.steps[i]==initial.steps[i]))return 3;
            motionTransformSeq(v,pair[1],rng);if(v!=initial)return 4;++transforms;
        }
        auto zero=initial;zero.randomAmount=0;auto unchanged=zero;motionTransformSeq(zero,3,rng);if(zero!=unchanged)return 5;++transforms;
        auto cleared=initial;motionTransformSeq(cleared,2,rng);for(int i=0;i<16;++i){if(i<length){if(cleared.steps[i].on)return 6;}else if(!(cleared.steps[i]==initial.steps[i]))return 7;}++transforms;
    }
    for(int mode=0;mode<9;++mode)for(int rate=0;rate<12;++rate)for(int oct=1;oct<=8;++oct)for(int repeat=1;repeat<=4;++repeat)
    {
        MotionArpSettings a{true,rate,oct,mode,75};a.repeat=repeat;a.pattern=(mode+rate)%16;a.swing=25;a.velocity=127;a.accent=50;
        if(!(MotionArpSettings::decode(a.pack(),a.dynamicsPack())==a))return 8;++arpCases;
    }
    std::cout<<"SEQ field roundtrips "<<fields<<", transform scenarios "<<transforms<<", ARP roundtrips "<<arpCases<<std::endl;
}
