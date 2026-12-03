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
    using Matrix=std::array<int,4>;
    static constexpr Matrix emptyMatrix{0,0,0,0};
    std::array<std::atomic<int>,4> matrix{};
    static constexpr int makeRoute(int owner,int lo,int hi,int curve) noexcept
    {return owner<0||owner>3?0:(owner+1)|(std::clamp(lo,0,127)<<3)|(std::clamp(hi,0,127)<<10)|(std::clamp(curve,0,2)<<17);}
    static constexpr int source(int r) noexcept{return (r&7)-1;}
    static constexpr int curve(int r) noexcept{return (r>>17)&3;}
    static constexpr int sanitizeRoute(int r) noexcept
    {return r<0||r>=393216||source(r)<0||source(r)>3||curve(r)>2?0:makeRoute(source(r),minimum(r),maximum(r),curve(r));}
    int routeAt(int d) const noexcept
    {
        if(d<0||d>=4)return 0;
        const int r=matrix[d].load();if(r)return r;
        for(int i=0;i<4;++i){const int m=maps[i].load();if(destination(m)==d+1)return makeRoute(i,minimum(m),maximum(m),0);}
        return 0;
    }
    void setDestination(int i,int d,int lo,int hi,int shape) noexcept
    {
        if(i<0||i>=4||d<0||d>=4)return;
        for(int j=0;j<4;++j)if(destination(maps[j].load())==d+1)maps[j].store(defaultMap);
        matrix[d].store(makeRoute(i,lo,hi,shape));
    }
    void removeDestination(int i,int d) noexcept
    {
        if(d<0||d>=4||source(routeAt(d))!=i)return;
        for(int j=0;j<4;++j)if(destination(maps[j].load())==d+1)maps[j].store(defaultMap);
        matrix[d].store(0);
    }
    Matrix matrixSnapshot() const noexcept {return {matrix[0].load(),matrix[1].load(),matrix[2].load(),matrix[3].load()};}
    void applyMatrix(const Matrix& v) noexcept {for(int d=0;d<4;++d)matrix[d].store(sanitizeRoute(v[d]));}
    static int shaped(int value,int shape) noexcept
    {
        value=std::clamp(value,0,127);
        if(shape==1)return (value*value+63)/127;
        if(shape==2)return 127-((127-value)*(127-value)+63)/127;
        return value;
    }
    void setMap(int i,int m) noexcept
    {
        if(i<0||i>=4)return;
        m=sanitizeMap(m);
        for(int j=0;j<4;++j)if(source(matrix[j].load())==i)matrix[j].store(0);
        const int d=destination(m);
        if(d>0)matrix[d-1].store(0);
        if(d>0)for(int j=0;j<4;++j)if(j!=i&&destination(maps[j].load())==d)maps[j].store(defaultMap);
        maps[i].store(m);
    }
    int owner(int target) const noexcept
    {return source(routeAt(target));}
    Values mappingSnapshot() const noexcept {return {maps[0].load(),maps[1].load(),maps[2].load(),maps[3].load()};}
    void applyMaps(const Values& v) noexcept {for(int i=0;i<4;++i){maps[i].store(defaultMap);matrix[i].store(0);}for(int i=0;i<4;++i)setMap(i,v[i]);}
    Values effectiveGlobals() const noexcept
    {
        auto result=globals();
        for(int d=0;d<4;++d)
        {
            const int m=routeAt(d),i=source(m);
            if(i<0||i>=4)continue;
            const int v=shaped(values[i].load(),curve(m)),lo=minimum(m),hi=maximum(m);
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
