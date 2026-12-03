#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <vector>

// Bounded single-writer / multi-reader telemetry. Atomic payload and ticket
// validation avoid data races and torn observations while the ring wraps.
struct MotionNoteTrace
{
    static constexpr unsigned capacity=512;
    struct Event { unsigned tick=0; int note=0,velocity=0,channel=1; bool on=false,reset=false; };
    struct Slot {std::atomic<unsigned> version{0},tick{0},data{0};};
    std::array<Slot,capacity> slots{};
    std::atomic<unsigned> count{0};
    std::atomic<int> lastNote{-1},lastVelocity{0},lastChannel{0};
    void push(unsigned tick,int note,int velocity,int channel,bool on,bool reset=false) noexcept
    {
        if(note<0||note>127||channel<1||channel>16)return;
        const unsigned n=count.load(std::memory_order_relaxed);
        auto& slot=slots[n%capacity];
        slot.version.store(n*2u+1u,std::memory_order_seq_cst);
        slot.tick.store(tick,std::memory_order_seq_cst);
        slot.data.store((unsigned)note|((unsigned)std::clamp(velocity,0,127)<<7)|((unsigned)(channel-1)<<14)|(on?1u<<18:0)|(reset?1u<<19:0),std::memory_order_seq_cst);
        slot.version.store(n*2u+2u,std::memory_order_seq_cst);
        count.store(n+1u,std::memory_order_release);
        if(on){lastNote.store(note,std::memory_order_relaxed);lastVelocity.store(velocity,std::memory_order_relaxed);lastChannel.store(channel,std::memory_order_relaxed);}
    }
    bool read(unsigned n,Event& e) const noexcept
    {
        const auto& slot=slots[n%capacity];const auto expected=n*2u+2u;
        if(slot.version.load(std::memory_order_seq_cst)!=expected)return false;
        const auto t=slot.tick.load(std::memory_order_seq_cst),d=slot.data.load(std::memory_order_seq_cst);
        if(slot.version.load(std::memory_order_seq_cst)!=expected)return false;
        e={t,(int)(d&127u),(int)((d>>7)&127u),(int)((d>>14)&15u)+1,(d&(1u<<18))!=0,(d&(1u<<19))!=0};
        return true;
    }
};
struct MotionTransport
{
    std::atomic<int> bpm100{0},numerator{0},denominator{0},playing{0};
    std::atomic<bool> available{false};
    std::atomic<unsigned> elapsedMs{0};
    std::atomic<int> bar{-1},beat{-1},tick{-1},barPhaseMs{-1};
};

struct MotionNoteSpan
{
    MotionNoteTrace::Event start;
    unsigned end=0;
    bool held=true;
};
// GUI-only: FIFO matching for repeated channel/pitch, bounded by ring capacity.
// Events before the ring's retained history cannot be reconstructed.
inline std::vector<MotionNoteSpan> motionCollectSpans(const MotionNoteTrace& trace,unsigned now,unsigned window)
{
    std::vector<MotionNoteSpan> spans;
    spans.reserve(MotionNoteTrace::capacity);
    const auto count=trace.count.load(std::memory_order_acquire);
    const auto first=count>MotionNoteTrace::capacity?count-MotionNoteTrace::capacity:0;
    for(unsigned i=first;i<count;++i)
    {
        MotionNoteTrace::Event e;
        if(!trace.read(i,e)||now-e.tick>0x7fffffffu)continue;
        if(e.reset)
        {
            for(auto& n:spans)if(n.held&&n.start.channel==e.channel){n.end=e.tick;n.held=false;}
        }
        else if(e.on)spans.push_back({e,now,true});
        else
        {
            for(auto& n:spans)
                if(n.held&&n.start.note==e.note&&n.start.channel==e.channel)
                {n.end=e.tick;n.held=false;break;}
        }
    }
    spans.erase(std::remove_if(spans.begin(),spans.end(),[&](const MotionNoteSpan& n){return now-n.end>window;}),spans.end());
    return spans;
}
struct MotionGrid
{
    double quarterMs=500,barMs=2000,windowMs=8000,phaseMs=0;
    bool hostTempo=false,hostPhase=false;
    static MotionGrid make(int bpm100,int n,int d,int bars,int phase) noexcept
    {
        MotionGrid g;
        g.hostTempo=bpm100>0&&n>0&&n<=64&&d>0&&d<=64;
        if(g.hostTempo){g.quarterMs=6000000.0/bpm100;g.barMs=g.quarterMs*4*n/d;}
        g.windowMs=g.barMs*std::clamp(bars,1,8);
        g.hostPhase=g.hostTempo&&phase>=0;
        if(g.hostPhase)g.phaseMs=std::fmod((double)phase,g.barMs);
        return g;
    }
};
