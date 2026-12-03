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
    static constexpr Values globalDefaults{0,100,100,0},globalMin{-24,1,5,0},globalMax{24,200,100,50};
    std::array<std::atomic<int>,4> globalValues{},globalRoutes{};
    std::array<std::atomic<int>,4> values{}, routes{};
    // Each map is published atomically: destination (0=CC only), normalized endpoints.
    static constexpr int defaultMap=127<<10;
    static constexpr int makeMap(int d,int lo,int hi) noexcept
    {return std::clamp(d,0,4)|(std::clamp(lo,0,127)<<3)|(std::clamp(hi,0,127)<<10);}
    static constexpr int destination(int m) noexcept {return m&7;}
    static constexpr int minimum(int m) noexcept {return (m>>3)&127;}
    static constexpr int maximum(int m) noexcept {return (m>>10)&127;}
    static constexpr int sanitizeMap(int m) noexcept {return m<0||m>131071||destination(m)>4?defaultMap:makeMap(destination(m),minimum(m),maximum(m));}
    std::array<std::atomic<int>,4> maps{};
    void setMap(int i,int m) noexcept
    {
        if(i<0||i>=4)return;
        m=sanitizeMap(m);
        const int d=destination(m);
        if(d>0)for(int j=0;j<4;++j)if(j!=i&&destination(maps[j].load())==d)maps[j].store(defaultMap);
        maps[i].store(m);
    }
    int owner(int target) const noexcept
    {for(int i=0;i<4;++i)if(destination(maps[i].load())==target+1)return i;return -1;}
    Values mappingSnapshot() const noexcept {return {maps[0].load(),maps[1].load(),maps[2].load(),maps[3].load()};}
    void applyMaps(const Values& v) noexcept {for(int i=0;i<4;++i)maps[i].store(defaultMap);for(int i=0;i<4;++i)setMap(i,v[i]);}
    Values effectiveGlobals() const noexcept
    {
        auto result=globals();
        for(int i=0;i<4;++i)
        {
            const int m=maps[i].load(),d=destination(m)-1;
            if(d<0||d>=4)continue;
            const int v=values[i].load(),lo=minimum(m),hi=maximum(m);
            const int normalized=(lo*(127-v)+hi*v+63)/127;
            result[d]=globalMin[d]+(normalized*(globalMax[d]-globalMin[d])+63)/127;
        }
        return result;
    }
    std::atomic<int> learnTarget{-1};
    std::atomic<unsigned> learnSerial{0};
    std::atomic<bool> bypass{false};
    std::atomic<unsigned> dirty{0};
    PerformanceState() noexcept
    {
        for(int i=0;i<4;++i) { values[i].store(defaults[i]); routes[i].store(-1);globalValues[i].store(globalDefaults[i]);globalRoutes[i].store(-1);maps[i].store(defaultMap); }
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
    void setGlobal(int i,int v) noexcept {if(i>=0&&i<4)globalValues[i].store(std::clamp(v,globalMin[i],globalMax[i]));}
    Values globals() const noexcept {return {globalValues[0].load(),globalValues[1].load(),globalValues[2].load(),globalValues[3].load()};}
    std::atomic<int>& routeFor(int i) noexcept {return i<4?routes[i]:globalRoutes[i-4];}
    void observe(int ch,int cc,int v,int outputChannel) noexcept
    {
        if(bypass.load()) return;
        const auto key=route(ch,cc);
        if(key<0) return;
        const auto target=learnTarget.exchange(-1);
        if(target>=0 && target<8)
        {
            for(int i=0;i<8;++i) if(i!=target && routeFor(i).load()==key) routeFor(i).store(-1);
            routeFor(target).store(key);
            learnSerial.fetch_add(1);
        }
        for(int i=0;i<4;++i)
            if(routes[i].load()==key) set(i,v,!(ch==outputChannel && cc==outputCC[i]));
        for(int i=0;i<4;++i)if(globalRoutes[i].load()==key)setGlobal(i,globalMin[i]+(std::clamp(v,0,127)*(globalMax[i]-globalMin[i])+63)/127);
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
