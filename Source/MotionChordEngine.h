#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include "MotionHumanize.h"
// Foundation: deterministic chord spelling, no allocations or host dependencies.
struct MotionChordSettings
{
    bool enabled=false;
    int type=0,inversion=0,voicing=0;
    int progression=0,tonic=0;bool minor=false;bool autoPlay=false;int duration=2;int route=0;bool voiceLeading=false;bool humanize=false;bool strum=false;int strumSpeed=0;bool strumDown=false;int humanizeAmount=8;int strumGateChoice=1;
    void sanitize() noexcept {type=std::clamp(type,0,15);inversion=std::clamp(inversion,0,4);voicing=std::clamp(voicing,0,5);progression=std::clamp(progression,0,8);tonic=std::clamp(tonic,0,11);duration=std::clamp(duration,0,3);route=std::clamp(route,0,2);strumSpeed=std::clamp(strumSpeed,0,3);humanizeAmount=std::clamp(humanizeAmount,0,32);strumGateChoice=std::clamp(strumGateChoice,0,3);}
    unsigned pack() const noexcept {return (enabled?1u:0u)|(unsigned(type)<<1)|(unsigned(inversion)<<5)|((unsigned(voicing==3?6:voicing)&3u)<<8)|((unsigned(voicing==3?6:voicing)&4u)<<17)|(unsigned(progression)<<10)|(unsigned(tonic)<<14)|(minor?1u<<18:0u)|(autoPlay?1u<<20:0u)|(unsigned(duration^2)<<21)|(unsigned(route)<<23)|(voiceLeading?1u<<25:0u)|(humanize?1u<<26:0u)|(strum?1u<<27:0u)|(unsigned(strumSpeed)<<28)|(strumDown?1u<<30:0u);}
    static MotionChordSettings decode(unsigned x) noexcept {MotionChordSettings s{bool(x&1),int((x>>1)&15),int((x>>5)&7),int((x>>8)&3)};if(x&(1u<<19)){int v=int((x>>8)&3);s.voicing=v==2?3:std::min(5,4+v);}else s.voicing=std::min(s.voicing,2);s.progression=int((x>>10)&15);s.tonic=int((x>>14)&15);s.minor=(x&(1u<<18))!=0;s.autoPlay=(x&(1u<<20))!=0;s.duration=int((x>>21)&3)^2;s.route=int((x>>23)&3);s.voiceLeading=(x&(1u<<25))!=0;s.humanize=(x&(1u<<26))!=0;s.strum=(x&(1u<<27))!=0;s.strumSpeed=int((x>>28)&3);s.strumDown=(x&(1u<<30))!=0;s.sanitize();return s;}
};
inline int motionStrumSpacingMs(MotionChordSettings s) noexcept { constexpr int times[]={12,6,24,48};return times[std::clamp(s.strumSpeed,0,3)]; }
struct MotionChordShape {std::array<int,5> intervals;int count;};
inline constexpr std::array<MotionChordShape,16> motionChordLibrary{{
    {{{0,4,7,0,0}},3}, {{{0,3,7,0,0}},3}, {{{0,3,6,0,0}},3}, {{{0,4,8,0,0}},3},
    {{{0,2,7,0,0}},3}, {{{0,5,7,0,0}},3}, {{{0,4,7,10,0}},4}, {{{0,4,7,11,0}},4},
    {{{0,3,7,10,0}},4}, {{{0,3,6,10,0}},4}, {{{0,3,6,9,0}},4}, {{{0,4,7,9,0}},4},
    {{{0,3,7,9,0}},4}, {{{0,4,7,10,14}},5}, {{{0,4,7,11,14}},5}, {{{0,3,7,10,14}},5}
}};
inline constexpr int motionProgressionDegrees[8][4]={{0,4,5,3},{0,5,3,4},{1,4,0,0},{0,3,4,0},{5,3,0,4},{0,3,5,4},{0,1,3,4},{5,1,4,0}};
struct MotionChordNotes {std::array<int,5> notes{};int count=0;};
inline MotionChordNotes motionBuildChord(int root,MotionChordSettings s) noexcept
{
    s.sanitize();root=std::clamp(root,0,127);
    // In progression mode four consecutive keys select the four harmonic degrees.
    // C/D/E/F are not required: any four consecutive chromatic keys form a group.
    // Each group repeats the four degrees, with octave selected by the trigger key.
    if(s.progression){
        constexpr int major[]{0,2,4,5,7,9,11},minor[]{0,2,3,5,7,8,10};
        constexpr int mt[]{0,1,1,0,0,1,2},nt[]{1,2,0,1,1,0,0};
        const int d=motionProgressionDegrees[s.progression-1][root%4];
        root=(root/12)*12+s.tonic+(s.minor?minor[d]:major[d]);
        s.type=s.minor?nt[d]:mt[d];
    }
    const auto& shape=motionChordLibrary[s.type];
    auto pitches=shape.intervals;const int n=shape.count;
    for(int i=0;i<std::min(s.inversion,n-1);++i){int lowest=pitches[0];std::rotate(pitches.begin(),pitches.begin()+1,pitches.begin()+n);while(lowest<=pitches[n-2])lowest+=12;pitches[n-1]=lowest;}
    if(s.voicing==1&&n>=3)pitches[n-2]-=12;
    if(s.voicing==2&&n>=3)pitches[1]+=12;
    if(s.voicing==3&&n>=3)pitches[n-3]-=12; // Drop 3
    if(s.voicing==4&&n>=3){pitches[0]-=12;pitches[n-1]+=12;} // Wide
    if(s.voicing==5&&n>=3){pitches[0]-=12;} // Low bass
    std::sort(pitches.begin(),pitches.begin()+n);
    MotionChordNotes out;
    for(int i=0;i<n;++i){int p=root+pitches[i];if(p>=0&&p<=127&&(out.count==0||out.notes[out.count-1]!=p))out.notes[out.count++]=p;}
    return out;
}
inline int motionVoiceCost(MotionChordNotes a,MotionChordNotes b) noexcept {
 int n=std::min(a.count,b.count),cost=24*std::abs(a.count-b.count);
 for(int i=0;i<n;++i)cost+=std::abs(a.notes[i]-b.notes[i]);return cost;
}
inline MotionChordNotes motionVoiceLead(MotionChordNotes previous,int root,MotionChordSettings s) noexcept {
 auto best=motionBuildChord(root,s);if(previous.count<=0||best.count<=0)return best;
 const auto target=best;int cost=motionVoiceCost(previous,best);if(cost==0)return best;
 std::array<int,12> targetClasses{};for(int j=0;j<target.count;++j)++targetClasses[target.notes[j]%12];
 for(int i=0;i<5;++i)for(int v=0;v<6;++v){
 auto candidate=s;candidate.inversion=i;candidate.voicing=v;auto chord=motionBuildChord(root,candidate);
 if(chord.count!=target.count)continue;
 std::array<int,12> x{};for(int j=0;j<chord.count;++j)++x[chord.notes[j]%12];
 if(x!=targetClasses)continue;int c=motionVoiceCost(previous,chord);if(c<cost){best=chord;cost=c;if(cost==0)return best;}
 }return best;
}

// Reference-counted overlapping outputs. Each input key remembers its original voicing.
// Repeated note-on of the same key shares its original mapping until all releases arrive.
class MotionChordEngine
{
    struct Key {MotionChordNotes chord;unsigned count=0;bool retained=false;};
    std::array<Key,2048> held{};
    std::array<unsigned,2048> refs{};
    std::array<bool,16> sustain{};
    std::array<MotionChordNotes,16> previous{};std::array<std::uint32_t,16> humanizeIndex{};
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
        if(k.count++==0){if(s.enabled){k.chord=s.voiceLeading?motionVoiceLead(previous[ch-1],root,s):motionBuildChord(root,s);previous[ch-1]=k.chord;}else {k.chord={};k.chord.notes[0]=root;k.chord.count=1;}
        for(int i=0;i<k.chord.count;++i){int n=k.chord.notes[i];if(refs[(ch-1)*128+n]++==0){const int v=s.enabled&&s.humanize?motionHumanize(0x4c494245u,humanizeIndex[ch-1]++,velocity,0,s.humanizeAmount).velocity:std::clamp(velocity,1,127);emit(ch,n,v,true);}}}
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
        for(int c=1;c<=16;++c)if(ch==0||ch==c){sustain[c-1]=false;previous[c-1]={};humanizeIndex[c-1]=0;for(int n=0;n<128;++n){int id=(c-1)*128+n;if(refs[id])emit(c,n,0,false);refs[id]=0;held[id]=Key{};}}
    }
    unsigned activeOutputs() const noexcept {unsigned n=0;for(auto r:refs)n+=r!=0;return n;}
};
