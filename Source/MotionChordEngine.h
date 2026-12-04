#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
// Foundation: deterministic chord spelling, no allocations or host dependencies.
struct MotionChordSettings
{
    bool enabled=false;
    int type=0,inversion=0,voicing=0;
    void sanitize() noexcept {type=std::clamp(type,0,15);inversion=std::clamp(inversion,0,4);voicing=std::clamp(voicing,0,2);}
    unsigned pack() const noexcept {return (enabled?1u:0u)|(unsigned(type)<<1)|(unsigned(inversion)<<5)|(unsigned(voicing)<<8);}
    static MotionChordSettings decode(unsigned x) noexcept {MotionChordSettings s{bool(x&1),int((x>>1)&15),int((x>>5)&7),int((x>>8)&3)};s.sanitize();return s;}
};
struct MotionChordShape {std::array<int,5> intervals;int count;};
inline constexpr std::array<MotionChordShape,16> motionChordLibrary{{
    {{{0,4,7,0,0}},3}, {{{0,3,7,0,0}},3}, {{{0,3,6,0,0}},3}, {{{0,4,8,0,0}},3},
    {{{0,2,7,0,0}},3}, {{{0,5,7,0,0}},3}, {{{0,4,7,10,0}},4}, {{{0,4,7,11,0}},4},
    {{{0,3,7,10,0}},4}, {{{0,3,6,10,0}},4}, {{{0,3,6,9,0}},4}, {{{0,4,7,9,0}},4},
    {{{0,3,7,9,0}},4}, {{{0,4,7,10,14}},5}, {{{0,4,7,11,14}},5}, {{{0,3,7,10,14}},5}
}};
struct MotionChordNotes {std::array<int,5> notes{};int count=0;};
inline MotionChordNotes motionBuildChord(int root,MotionChordSettings s) noexcept
{
    s.sanitize();root=std::clamp(root,0,127);const auto& shape=motionChordLibrary[s.type];
    auto pitches=shape.intervals;const int n=shape.count;
    for(int i=0;i<std::min(s.inversion,n-1);++i){int lowest=pitches[0];std::rotate(pitches.begin(),pitches.begin()+1,pitches.begin()+n);while(lowest<=pitches[n-2])lowest+=12;pitches[n-1]=lowest;}
    if(s.voicing==1&&n>=3)pitches[n-2]-=12;
    if(s.voicing==2&&n>=3)pitches[1]+=12;
    std::sort(pitches.begin(),pitches.begin()+n);
    MotionChordNotes out;
    for(int i=0;i<n;++i){int p=root+pitches[i];if(p>=0&&p<=127&&(out.count==0||out.notes[out.count-1]!=p))out.notes[out.count++]=p;}
    return out;
}
// Reference-counted overlapping outputs. Each input key remembers its original voicing.
// Repeated note-on of the same key shares its original mapping until all releases arrive.
class MotionChordEngine
{
    struct Key {MotionChordNotes chord;unsigned count=0;bool retained=false;};
    std::array<Key,2048> held{};
    std::array<unsigned,2048> refs{};
    std::array<bool,16> sustain{};
    template<class Emit> void releaseKey(int ch,Key& k,Emit emit)
    {
        for(int i=0;i<k.chord.count;++i){int n=k.chord.notes[i];auto& r=refs[(ch-1)*128+n];if(r&&--r==0)emit(ch,n,0,false);}
        k=Key{};
    }
public:
    template<class Emit> void noteOn(int ch,int root,int velocity,MotionChordSettings s,Emit emit)
    {
        if(ch<1||ch>16||root<0||root>127)return;
        auto& k=held[(ch-1)*128+root];if(k.count==65535)return;
        if(k.count==0&&k.retained){k.retained=false;k.count=1;return;}
        if(k.count++==0){if(s.enabled)k.chord=motionBuildChord(root,s);else {k.chord={};k.chord.notes[0]=root;k.chord.count=1;}
        for(int i=0;i<k.chord.count;++i){int n=k.chord.notes[i];if(refs[(ch-1)*128+n]++==0)emit(ch,n,std::clamp(velocity,1,127),true);}}
    }
    template<class Emit> void noteOff(int ch,int root,Emit emit)
    {
        if(ch<1||ch>16||root<0||root>127)return;auto& k=held[(ch-1)*128+root];
        if(!k.count||--k.count)return;
        if(sustain[ch-1]){k.retained=true;return;}
        releaseKey(ch,k,emit);
    }
    template<class Emit> void pedal(int ch,bool down,Emit emit)
    {
        if(ch<1||ch>16)return;sustain[ch-1]=down;if(!down)for(int n=0;n<128;++n){auto& k=held[(ch-1)*128+n];if(k.retained&&!k.count)releaseKey(ch,k,emit);}
    }
    template<class Emit> void panic(int ch,Emit emit)
    {
        for(int c=1;c<=16;++c)if(ch==0||ch==c){sustain[c-1]=false;for(int n=0;n<128;++n){int id=(c-1)*128+n;if(refs[id])emit(c,n,0,false);refs[id]=0;held[id]=Key{};}}
    }
    unsigned activeOutputs() const noexcept {unsigned n=0;for(auto r:refs)n+=r!=0;return n;}
};
