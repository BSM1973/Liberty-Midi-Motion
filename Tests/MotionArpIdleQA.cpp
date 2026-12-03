#include "MotionArpEngine.h"
#include <iostream>
#include <memory>
int main()
{
    int cases=0;
    for(int buffer:{32,64,127,512})for(int rate:{4,5,9})for(int swing:{0,25})
    {
        auto e=std::make_unique<MotionArpEngine>();e->prepare();MotionArpSettings a{true,rate,1,0,50};a.swing=swing;
        juce::MidiBuffer m;m.ensureSize(65536);constexpr int wait=48000;
        for(int t=0;t<wait;t+=buffer)
        {
            int n=std::min(buffer,wait-t);m.clear();e->process(m,n,48000,120,t/24000.0,a,false,false,MotionArpPattern::factory(0),4,0);
            for(auto x:m)if(x.getMessage().isNoteOnOrOff())return 1;
            if(e->heldKeys.load()!=0)return 2;
        }
        m.clear();m.addEvent(juce::MidiMessage::noteOn(2,62,(juce::uint8)100),0);
        e->process(m,buffer,48000,120,2.0,a,false,false,MotionArpPattern::factory(0),4,0);
        int on=0;for(auto x:m)if(x.getMessage().isNoteOn()){if(x.samplePosition!=0||x.getMessage().getNoteNumber()!=62)return 3;++on;}
        if(on!=1||e->heldKeys.load()!=1)return 4;
        m.clear();m.addEvent(juce::MidiMessage::allSoundOff(2),0);e->process(m,buffer,48000,120,2.0+buffer/24000.0,a,false,false,MotionArpPattern::factory(0),4,0);
        if(e->heldKeys.load()!=0)return 5;for(auto x:m)if(x.getMessage().isNoteOn())return 6;++cases;
    }
    std::cout<<"Idle/wake/panic cases "<<cases<<std::endl;
}
