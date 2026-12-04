#include "MotionChordEngine.h"
#include <iostream>
#include <array>
int main()
{
    int shapes=0;
    for(int root=0;root<128;++root)for(int type=0;type<16;++type)for(int inv=0;inv<5;++inv)for(int voice=0;voice<3;++voice)
    {
        MotionChordSettings s{true,type,inv,voice};if(MotionChordSettings::decode(s.pack()).pack()!=s.pack())return 1;
        auto c=motionBuildChord(root,s);if(c.count<0||c.count>5)return 2;
        for(int i=0;i<c.count;++i){if(c.notes[i]<0||c.notes[i]>127||(i&&c.notes[i]<=c.notes[i-1]))return 3;}
        if(root==60&&inv==0&&voice==0){auto shape=motionChordLibrary[type];if(c.count!=shape.count)return 4;for(int i=0;i<c.count;++i)if(c.notes[i]!=root+shape.intervals[i])return 5;}
        ++shapes;
    }
    MotionChordEngine engine;std::array<bool,2048> sounding{};int on=0,off=0;bool valid=true;
    auto emit=[&](int ch,int n,int v,bool attack){int id=(ch-1)*128+n;if(sounding[id]==attack)valid=false;sounding[id]=attack;if(attack){++on;if(v!=100)valid=false;}else ++off;};
    for(int ch=1;ch<=16;++ch){engine.noteOn(ch,60,100,{true,0,0,0},emit);engine.noteOn(ch,64,100,{true,1,0,0},emit);engine.noteOn(ch,60,100,{true,7,2,1},emit);}
    if(!valid||engine.activeOutputs()!=64)return 6;
    for(int ch=1;ch<=16;++ch){engine.noteOff(ch,60,emit);engine.noteOff(ch,60,emit);}
    if(!valid||engine.activeOutputs()!=48)return 7;
    engine.panic(8,emit);if(engine.activeOutputs()!=45)return 8;
    engine.panic(0,emit);if(!valid||engine.activeOutputs()!=0||on!=off)return 9;
    for(int ch=1;ch<=16;++ch)for(int n=0;n<128;++n)engine.noteOn(ch,n,100,{true,14,2,2},emit);
    for(int ch=1;ch<=16;++ch)for(int n=127;n>=0;--n)engine.noteOff(ch,n,emit);
    if(!valid||engine.activeOutputs()!=0||on!=off)return 10;
    std::cout<<"Chord shapes "<<shapes<<", matched events "<<on<<"/"<<off<<", no residual outputs\n";
}
