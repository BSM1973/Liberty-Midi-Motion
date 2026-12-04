#include "MotionChordEngine.h"
#include <iostream>
int main()
{
    int cases=0;
    for(int ch=1;ch<=16;++ch)for(int type=0;type<16;++type)for(int voice=0;voice<3;++voice)
    {
        MotionChordEngine e;std::array<bool,2048> active{};bool ok=true;int on=0,off=0;
        auto emit=[&](int c,int n,int,bool attack){int id=(c-1)*128+n;if(active[id]==attack)ok=false;active[id]=attack;attack?++on:++off;};
        MotionChordSettings s{true,type,0,voice};auto count=motionBuildChord(60,s).count;
        e.pedal(ch,true,emit);e.noteOn(ch,60,100,s,emit);e.noteOff(ch,60,emit);
        if(!ok||e.activeOutputs()!=unsigned(count)||off)return 1;
        e.noteOn(ch,60,100,{true,7,1,0},emit);if(on!=count)return 2;
        e.pedal(ch,false,emit);if(e.activeOutputs()!=unsigned(count))return 3;
        e.noteOff(ch,60,emit);if(!ok||e.activeOutputs()||on!=off)return 4;
        e.pedal(ch,true,emit);e.noteOn(ch,60,100,s,emit);e.noteOn(ch,64,100,s,emit);e.noteOff(ch,60,emit);
        e.panic(ch==16?1:ch+1,emit);if(!e.activeOutputs())return 5;
        e.panic(ch,emit);if(!ok||e.activeOutputs()||on!=off)return 6;
        e.noteOff(ch,64,emit);if(!ok||on!=off)return 7;++cases;
    }
    std::cout<<"Chord sustain scenarios "<<cases<<std::endl;
}
