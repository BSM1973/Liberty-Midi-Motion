#pragma once
#include "PerformanceState.h"
#include "MotionSync.h"
// Presets intentionally represent only parameters implemented at this stage.
struct MotionSnapshot
{
    PerformanceState::Values values=PerformanceState::defaults;
    PerformanceState::Values routes{-1,-1,-1,-1};
    int channel=1;
    bool bypass=false;
    MotionSyncSettings sync;
    PerformanceState::Values globals=PerformanceState::globalDefaults,globalRoutes{-1,-1,-1,-1};
    bool operator==(const MotionSnapshot& o) const noexcept
    { return values==o.values && routes==o.routes && channel==o.channel && bypass==o.bypass && globals==o.globals && globalRoutes==o.globalRoutes && sync==o.sync; }
    bool operator!=(const MotionSnapshot& o) const noexcept {return !(*this==o);}
    void sanitize() noexcept
    {
        channel=std::clamp(channel,1,16);sync.sanitize();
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
