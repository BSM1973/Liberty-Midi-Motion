#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
struct MotionSyncSettings
{
    bool internal=false;
    int bpm100=12000,signature=44,division=16;
    static constexpr std::array<int,7> signatures{24,34,44,54,68,78,98};
    int numerator() const noexcept {return signature/10;}
    int denominator() const noexcept {return signature%10;}
    void sanitize() noexcept
    {
        bpm100=std::clamp(bpm100,2000,40000);
        if(std::find(signatures.begin(),signatures.end(),signature)==signatures.end())signature=44;
        if(division!=4&&division!=8&&division!=16&&division!=32)division=16;
    }
    bool operator==(const MotionSyncSettings& o) const noexcept
    {return internal==o.internal&&bpm100==o.bpm100&&signature==o.signature&&division==o.division;}
};
struct MotionTap
{
    double last=-1;std::array<double,4> intervals{};int count=0,next=0;
    int tap(double ms) noexcept
    {
        if(!std::isfinite(ms))return 0;
        const double delta=ms-last;const bool first=last<0;last=ms;
        if(first||delta<150||delta>3000){count=next=0;return 0;}
        intervals[next]=delta;next=(next+1)%4;count=std::min(count+1,4);
        double total=0;for(int i=0;i<count;++i)total+=intervals[i];
        return std::clamp((int)std::lround(6000000.0*count/total),2000,40000);
    }
};
struct MotionClock
{
    double freeQuarter=0,previousExpected=0;
    bool previousHost=false,previousPlaying=false,initialized=false,previousInternal=false,previousValidTempo=false;
    bool update(bool internal,bool hostTempo,bool hostPlaying,double hostQuarter,double bpm,double rate,int samples,double& quarter) noexcept
    {
        const bool valid=hostTempo&&hostPlaying&&std::isfinite(hostQuarter);
        const bool useHost=!internal&&valid;
        const double advance=samples*bpm/(60.0*rate);
        const bool seek=useHost&&previousHost&&std::abs(hostQuarter-previousExpected)>std::max(0.002,4.0*bpm/(60.0*rate));
        const bool transition=initialized&&(internal!=previousInternal||(!internal&&(hostPlaying!=previousPlaying||useHost!=previousHost||hostTempo!=previousValidTempo)));
        quarter=useHost?hostQuarter:freeQuarter;
        // Preserve free-running phase over tempo changes. Align to the last host position when available.
        freeQuarter=quarter+advance;
        previousExpected=quarter+advance;previousHost=useHost;previousPlaying=hostPlaying;
        previousInternal=internal;previousValidTempo=hostTempo;initialized=true;
        return seek||transition;
    }
};
