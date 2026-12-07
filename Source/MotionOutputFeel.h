#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "MotionOutputFeelSettings.h"
#include <array>
#include <algorithm>
#include <cstdint>
// Output-stage pitch quantization and velocity humanization. The original source
// pitch stays associated with its output pitch until all matching releases arrive.
struct MotionOutputFeel : MotionOutputFeelSettings
{
    struct Held{int output=0;unsigned count=0;};
    struct Target{unsigned references=0,emitted=0;bool merge=false;};
    std::array<std::array<Held,128>,16> held{};
    std::array<std::array<Target,128>,16> targets{};
    unsigned merging=0;std::uint32_t random=0x9e3779b9u;
    juce::MidiBuffer scratch;
    void prepare(){held={};targets={};merging=0;random=0x9e3779b9u;scratch.ensureSize(65536);}
    void process(juce::MidiBuffer& midi,int word,bool bypass) noexcept
    {
        word=sanitize(word);if(bypass)word=0;
        const bool rewrite=mode(word)!=0||amount(word)!=0||merging!=0;
        if(rewrite)scratch.clear();
        for(auto event:midi)
        {
            auto msg=event.getMessage();const int ch=msg.getChannel()-1;bool send=true;
            if(ch>=0&&ch<16)
            {
                if(msg.isAllNotesOff()||msg.isAllSoundOff())
                {for(auto& t:targets[ch])if(t.merge)--merging;held[ch]={};targets[ch]={};}
                else if(msg.isNoteOn())
                {
                    const int n=msg.getNoteNumber();auto& h=held[ch][n];
                    if(!h.count)h.output=quantize(n,word);
                    auto& t=targets[ch][h.output];
                    if(mode(word)!=0&&!t.merge){t.merge=true;++merging;}
                    if(h.count<0xffffffffu&&t.references<0xffffffffu){++h.count;++t.references;if(t.merge&&t.emitted)send=false;else ++t.emitted;}
                    else send=false;
                    if(h.output!=n)msg.setNoteNumber(h.output);
                    const int a=amount(word);
                    if(a&&send){random^=random<<13;random^=random>>17;random^=random<<5;const int v=std::clamp(int(msg.getVelocity())+int(random%unsigned(2*a+1))-a,1,127);msg.setVelocity(v/127.0f);}
                }
                else if(msg.isNoteOff())
                {
                    const int n=msg.getNoteNumber();auto& h=held[ch][n];
                    if(h.count)
                    {
                        auto& t=targets[ch][h.output];
                        if(h.output!=n)msg.setNoteNumber(h.output);
                        --h.count;--t.references;
                        if(t.emitted&&t.references<t.emitted)--t.emitted;else send=false;
                        if(!t.references&&t.merge){t.merge=false;--merging;}
                    }
                }
                else if(msg.isAftertouch())
                {const int n=msg.getNoteNumber();const auto& h=held[ch][n];if(h.count&&h.output!=n)msg.setNoteNumber(h.output);}
            }
            if(rewrite&&send)scratch.addEvent(msg,event.samplePosition);
        }
        if(rewrite)midi.swapWith(scratch);
    }
};
