#pragma once
#include "PerformanceState.h"
#include "MotionSync.h"
#include "MotionArpSettings.h"
#include "MotionSeqSettings.h"
#include "MotionChordEngine.h"
#include "MotionOutputFeelSettings.h"
// Presets intentionally represent only parameters implemented at this stage.
struct MotionSnapshot
{
    PerformanceState::Values values=PerformanceState::defaults;
    PerformanceState::Values routes{-1,-1,-1,-1};
    int channel=1;int outputFeel=0;
    bool bypass=false;
    MotionSyncSettings sync;
    MotionArpSettings arp;
    MotionSeqSettings seq;
    MotionChordSettings chord;
    MotionSeqBank seqBank=motionDefaultSeqBank();
    MotionArpBank arpBank=motionDefaultArpBank();
    PerformanceState::Matrix matrix=PerformanceState::emptyMatrix;
    PerformanceState::Values maps{PerformanceState::defaultMap,PerformanceState::defaultMap,PerformanceState::defaultMap,PerformanceState::defaultMap};
    PerformanceState::Values globals=PerformanceState::globalDefaults,globalRoutes{-1,-1,-1,-1};
    bool operator==(const MotionSnapshot& o) const noexcept
    { return outputFeel==o.outputFeel && values==o.values && routes==o.routes && channel==o.channel && bypass==o.bypass && globals==o.globals && globalRoutes==o.globalRoutes && sync==o.sync && maps==o.maps && matrix==o.matrix && arp==o.arp && arpBank==o.arpBank && seq==o.seq && seqBank==o.seqBank && chord.pack()==o.chord.pack() && chord.humanizeAmount==o.chord.humanizeAmount && chord.strumGateChoice==o.chord.strumGateChoice; }
    bool operator!=(const MotionSnapshot& o) const noexcept {return !(*this==o);}
    void sanitize() noexcept
    {
        outputFeel=MotionOutputFeelSettings::sanitize(outputFeel);channel=std::clamp(channel,1,16);sync.sanitize();arp.sanitize();seq.sanitize();chord.sanitize();for(int i=0;i<16;++i)seqBank[i]=motionSeqStored(seqBank[i],i);seqBank[seq.slot]=motionSeqStored(seq,seq.slot);for(auto& pattern:arpBank)pattern.sanitize();
        for(int i=0;i<4;++i){maps[i]=PerformanceState::sanitizeMap(maps[i]);const int d=PerformanceState::destination(maps[i]);if(d>0)for(int j=0;j<i;++j)if(PerformanceState::destination(maps[j])==d)maps[j]=PerformanceState::defaultMap;}
        for(int d=0;d<4;++d){matrix[d]=PerformanceState::sanitizeRoute(matrix[d]);if(matrix[d])for(int i=0;i<4;++i)if(PerformanceState::destination(maps[i])==d+1)maps[i]=PerformanceState::defaultMap;}
        for(int i=0;i<4;++i)
        {
            values[i]=std::clamp(values[i],0,127);
            auto& r=routes[i];
            if(r<0||r>=2048||r%128>119) r=-1;
            for(int j=0;j<i;++j) if(r>=0&&routes[j]==r) r=-1;
        }
        for(int i=0;i<4;++i){globals[i]=std::clamp(globals[i],PerformanceState::globalMin[i],PerformanceState::globalMax[i]);auto& r=globalRoutes[i];if(r<0||r>=2048||r%128>119)r=-1;for(int j=0;j<4;++j)if(r>=0&&routes[j]==r)r=-1;for(int j=0;j<i;++j)if(r>=0&&globalRoutes[j]==r)r=-1;}
    }
};
