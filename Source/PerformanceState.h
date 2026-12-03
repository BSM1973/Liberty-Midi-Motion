#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cstdint>

// Four generic performance CCs. Internal musical destinations are future modules.
// Incoming MIDI is never consumed by this layer.
struct PerformanceState
{
    using Values = std::array<int,4>;
    static constexpr Values defaults{81,48,64,28};
    static constexpr Values outputCC{20,21,22,23};
    std::array<std::atomic<int>,4> values{}, routes{};
    std::atomic<int> learnTarget{-1};
    std::atomic<unsigned> learnSerial{0};
    std::atomic<bool> bypass{false};
    std::atomic<unsigned> dirty{0};
    PerformanceState() noexcept
    {
        for(int i=0;i<4;++i) { values[i].store(defaults[i]); routes[i].store(-1); }
    }
    static int route(int ch,int cc) noexcept
    { return ch>=1 && ch<=16 && cc>=0 && cc<=119 ? (ch-1)*128+cc : -1; }
    void set(int i,int v,bool send=true) noexcept
    {
        if(i<0||i>=4) return;
        v=std::clamp(v,0,127);
        if(values[i].exchange(v)!=v && send) dirty.fetch_or(1u<<i);
    }
    Values snapshot() const noexcept
    { return {values[0].load(),values[1].load(),values[2].load(),values[3].load()}; }
    void apply(const Values& v) noexcept { for(int i=0;i<4;++i) set(i,v[i]); }
    void observe(int ch,int cc,int v,int outputChannel) noexcept
    {
        if(bypass.load()) return;
        const auto key=route(ch,cc);
        if(key<0) return;
        const auto target=learnTarget.exchange(-1);
        if(target>=0 && target<4)
        {
            for(int i=0;i<4;++i) if(i!=target && routes[i].load()==key) routes[i].store(-1);
            routes[target].store(key);
            learnSerial.fetch_add(1);
        }
        for(int i=0;i<4;++i)
            if(routes[i].load()==key) set(i,v,!(ch==outputChannel && cc==outputCC[i]));
    }
    unsigned takeDirty() noexcept
    {
        const auto pending=dirty.exchange(0);
        return bypass.load()?0u:pending;
    }
    void setBypass(bool b) noexcept
    {
        const auto old=bypass.exchange(b);
        if(b) { learnTarget.store(-1); dirty.store(0); }
        else if(old) dirty.fetch_or(15u);
    }
};
