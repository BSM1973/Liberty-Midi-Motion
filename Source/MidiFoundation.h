#pragma once
#include <atomic>
#include <cstdint>
struct MidiFoundation
{
    std::atomic<std::uint32_t> inputEvents{0}, outputEvents{0};
    std::atomic<int> lastNote{-1}, lastVelocity{0};
    void observe(int note, int velocity) noexcept
    {
        inputEvents.fetch_add(1, std::memory_order_relaxed);
        if (note >= 0 && note <= 127)
        {
            lastNote.store(note, std::memory_order_relaxed);
            lastVelocity.store(velocity, std::memory_order_relaxed);
        }
    }
    void forwarded() noexcept { outputEvents.fetch_add(1, std::memory_order_relaxed); }
};
