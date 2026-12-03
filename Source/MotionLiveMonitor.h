#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <algorithm>
#include <cmath>

// Bounded single-writer / multi-reader telemetry. Atomic payload and ticket
// validation avoid data races and torn observations while the ring wraps.
struct MotionNoteTrace
{
    static constexpr unsigned capacity=512;
    struct Event { unsigned tick=0; int note=0,velocity=0,channel=1; bool on=false; };
    struct Slot {std::atomic<unsigned> version{0},tick{0},data{0};};
    std::array<Slot,capacity> slots{};
    std::atomic<unsigned> count{0};
    std::atomic<int> lastNote{-1},lastVelocity{0},lastChannel{0};
    void push(unsigned tick,int note,int velocity,int channel,bool on) noexcept
    {
        if(note<0||note>127||channel<1||channel>16)return;
        const unsigned n=count.load(std::memory_order_relaxed);
        auto& slot=slots[n%capacity];
        slot.version.store(n*2u+1u,std::memory_order_seq_cst);
        slot.tick.store(tick,std::memory_order_seq_cst);
        slot.data.store((unsigned)note|((unsigned)std::clamp(velocity,0,127)<<7)|((unsigned)(channel-1)<<14)|(on?1u<<18:0),std::memory_order_seq_cst);
        slot.version.store(n*2u+2u,std::memory_order_seq_cst);
        count.store(n+1u,std::memory_order_release);
        if(on){lastNote.store(note);lastVelocity.store(velocity);lastChannel.store(channel);}
    }
    bool read(unsigned n,Event& e) const noexcept
    {
        const auto& slot=slots[n%capacity];const auto expected=n*2u+2u;
        if(slot.version.load(std::memory_order_seq_cst)!=expected)return false;
        const auto t=slot.tick.load(std::memory_order_seq_cst),d=slot.data.load(std::memory_order_seq_cst);
        if(slot.version.load(std::memory_order_seq_cst)!=expected)return false;
        e={t,(int)(d&127u),(int)((d>>7)&127u),(int)((d>>14)&15u)+1,(d&(1u<<18))!=0};
        return true;
    }
};
struct MotionTransport
{
    std::atomic<int> bpm100{0},numerator{0},denominator{0},playing{0};
    std::atomic<bool> available{false};
    std::atomic<unsigned> elapsedMs{0};
    std::atomic<int> bar{-1},beat{-1},tick{-1};
};
