#pragma once
#include <algorithm>
// Plain C++ settings: no JUCE dependency in snapshots or foundation QA.
struct MotionOutputFeelSettings
{
    static constexpr int masks[]={0xfff,0xab5,0x5ad,0x295,0x4a9,0x6ad,0x6b5,0x9ad,0x4e9};
    static constexpr int sanitize(int w) noexcept
    {return w<0||w>0x3fff?0:std::clamp(w&15,0,11)|(std::clamp((w>>4)&15,0,8)<<4)|(std::clamp((w>>8)&63,0,32)<<8);}
    static constexpr int root(int w) noexcept{return w&15;}
    static constexpr int mode(int w) noexcept{return (w>>4)&15;}
    static constexpr int amount(int w) noexcept{return (w>>8)&63;}
    static bool allowed(int note,int word) noexcept
    {return (masks[mode(word)]&(1<<((note-root(word)+120)%12)))!=0;}
    static int quantize(int note,int word) noexcept
    {if(mode(word)==0||allowed(note,word))return note;for(int d=1;d<12;++d){if(note-d>=0&&allowed(note-d,word))return note-d;if(note+d<=127&&allowed(note+d,word))return note+d;}return note;}
};
