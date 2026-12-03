#include "MotionSeqEngine.h"
#include <iostream>
#include <memory>
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>

static std::uint32_t draw(std::uint32_t& s)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s;
}

int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    constexpr int steps=4096, block=6000, sr=48000;
    juce::String csv="probability,steps,accepted,expected_accepted,note_on,note_off,ratchet,observed_percent\n";
    for(int p=0;p<=100;++p)
    {
        auto engine=std::make_unique<MotionSeqEngine>();engine->prepare();
        MotionSeqSettings v;v.enabled=true;v.rate=2;
        const int ratchet=1+p%4,interval=block/ratchet;
        for(auto& step:v.steps){step.probability=p;step.ratchet=ratchet;step.gate=50;step.velocity=99;}
        juce::MidiBuffer midi;midi.ensureSize(65536);
        std::uint32_t oracle=0x86b9c15du;
        int accepted=0,expected=0,ons=0,offs=0;
        for(int g=0;g<steps;++g)
        {
            const bool pass=(draw(oracle)%100u)<(unsigned)p;
            if(pass)++expected;
            midi.clear();if(g==0)midi.addEvent(juce::MidiMessage::noteOn(8,60,(juce::uint8)100),0);
            engine->process(midi,block,sr,120,g*.25,v,false,false,4,0);
            int localOn=0,localOff=0;bool sounding=false;
            for(auto event:midi)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(m.getChannel()!=8||m.getNoteNumber()!=60)return 2;
                if(m.isNoteOn())
                {
                    if(sounding||event.samplePosition!=localOn*interval||m.getVelocity()!=99)return 3;
                    sounding=true;++localOn;++ons;
                }
                else
                {
                    if(!sounding||event.samplePosition!=localOff*interval+interval/2)return 4;
                    sounding=false;++localOff;++offs;
                }
            }
            const int count=pass?ratchet:0;
            if(sounding||localOn!=count||localOff!=count)
            {std::cerr<<"Probability oracle differs p="<<p<<" step="<<g<<" got "<<localOn<<" expected "<<count<<std::endl;return 5;}
            if(localOn)++accepted;
        }
        const double chance=p/100.0;
        if(std::abs(accepted-steps*chance)>5.0*std::sqrt(steps*chance*(1.0-chance))+2.0||accepted!=expected||ons!=offs)return 6;
        midi.clear();midi.addEvent(juce::MidiMessage::noteOff(8,60),0);
        engine->process(midi,block,sr,120,steps*.25,v,false,false,4,0);
        if(engine->retainedKeys.load()!=0)return 7;
        for(auto event:midi)if(event.getMessage().isNoteOnOrOff())return 8;
        csv+=juce::String(p)+","+juce::String(steps)+","+juce::String(accepted)+","+juce::String(expected)+","+juce::String(ons)+","+juce::String(offs)+","+juce::String(ratchet)+","+juce::String(100.0*accepted/steps,3)+"\n";
    }
    // Mixed probabilities and mute states, random direction, and swing.
    // The absolute note stream must be invariant under audio block partitioning.
    using Event=std::array<int,4>;
    std::vector<Event> reference;
    for(int buffer:{6000,127,512,32})
    {
        auto engine=std::make_unique<MotionSeqEngine>();engine->prepare();
        MotionSeqSettings v;v.enabled=true;v.rate=2;v.direction=3;v.swing=25;v.length=16;
        for(int i=0;i<16;++i){auto& x=v.steps[i];x.on=i%5!=0;x.pitch=i-8;x.velocity=64+i;x.probability=(i*17)%101;x.ratchet=1+i%4;x.gate=40;}
        juce::MidiBuffer midi;midi.ensureSize(65536);
        std::vector<Event> actual;constexpr int duration=256*block;
        int sounding=-1,ons=0,offs=0;
        for(int t=0;t<duration;t+=buffer)
        {
            const int size=std::min(buffer,duration-t);midi.clear();
            if(t==0)midi.addEvent(juce::MidiMessage::noteOn(3,60,(juce::uint8)100),0);
            engine->process(midi,size,sr,120,t/24000.0,v,false,false,4,0);
            for(auto event:midi)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(m.getChannel()!=3||event.samplePosition<0||event.samplePosition>=size)return 9;
                if(m.isNoteOn())
                {
                    const int index=m.getNoteNumber()-52;
                    if(sounding>=0||index<0||index>=16||!v.steps[index].on||v.steps[index].probability==0||m.getVelocity()!=v.steps[index].velocity)return 10;
                    sounding=m.getNoteNumber();++ons;
                }
                else{if(sounding!=m.getNoteNumber())return 11;sounding=-1;++offs;}
                actual.push_back({t+event.samplePosition,m.getNoteNumber(),m.isNoteOn()?1:0,m.getVelocity()});
            }
        }
        if(sounding>=0||ons!=offs||ons==0)return 12;
        midi.clear();midi.addEvent(juce::MidiMessage::noteOff(3,60),0);
        engine->process(midi,buffer,sr,120,64.0,v,false,false,4,0);
        if(engine->retainedKeys.load()!=0)return 13;
        if(buffer==6000)reference=actual;
        else if(reference!=actual){std::cerr<<"Block partition mismatch "<<buffer<<" ref "<<reference.size()<<" actual "<<actual.size()<<std::endl;return 14;}
        std::cout<<"Mixed probability buffer "<<buffer<<" paired MIDI events "<<actual.size()<<std::endl;
    }
    std::cout<<"Probability matrix: "<<101*steps<<" decisions, 101 probability values, 4 block partitions"<<std::endl;
    return juce::File(juce::String::fromUTF8(argv[1])).replaceWithText(csv)?0:15;
}
