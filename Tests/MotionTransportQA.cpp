#include "MotionArpEngine.h"
#include "MotionSeqEngine.h"
#include "MotionSync.h"
#include <iostream>
#include <memory>
int main()
{
    int cases=0;
    for(int buffer:{32,64,127,256,512})for(int channel:{1,8,16})for(bool arpMode:{false,true})
    {
        auto arp=std::make_unique<MotionArpEngine>();auto seq=std::make_unique<MotionSeqEngine>();arp->prepare();seq->prepare();
        MotionArpSettings a{arpMode,4,1,0,100};MotionSeqSettings b;b.enabled=!arpMode;for(auto& x:b.steps)x.gate=100;
        MotionClock clock;double q=0;juce::MidiBuffer ev;ev.ensureSize(65536);
        auto process=[&](double ppq,bool playing,bool resetExpected)
        {
            const bool reset=clock.update(false,true,playing,ppq,120,48000,buffer,q);
            if(reset!=resetExpected)return false;
            arp->process(ev,buffer,48000,120,q,a,false,reset,MotionArpPattern::factory(0),4,0);
            seq->process(ev,buffer,48000,120,q,b,false,reset,4,0);
            return true;
        };
        ev.addEvent(juce::MidiMessage::noteOn(channel,60,(juce::uint8)100),0);
        if(!process(0,true,false))return 1;
        int on=0;for(auto e:ev)if(e.getMessage().isNoteOn())++on;if(on!=1)return 2;
        ev.clear();if(!process(buffer/24000.0,true,false))return 3;
        ev.clear();if(!process(16,true,true))return 4;
        bool cleanup=false;for(auto e:ev){const auto m=e.getMessage();if(m.isNoteOn())return 5;if(m.getChannel()==channel&&(m.isNoteOff()||m.isAllSoundOff()))cleanup=true;}
        if(!cleanup||arp->heldKeys.load()||seq->retainedKeys.load())return 6;
        ev.clear();ev.addEvent(juce::MidiMessage::noteOn(channel,65,(juce::uint8)100),0);if(!process(0,true,true))return 7;
        on=0;for(auto e:ev)if(e.getMessage().isNoteOn()&&e.getMessage().getNoteNumber()==65)++on;if(on!=1)return 8;
        ev.clear();if(!process(0,false,true))return 9;
        for(auto e:ev)if(e.getMessage().isNoteOn())return 10;
        if(arp->heldKeys.load()||seq->retainedKeys.load())return 11;
        ev.clear();if(!process(4,true,true))return 12;
        for(auto e:ev)if(e.getMessage().isNoteOn())return 13;
        ++cases;
    }
    std::cout<<"Transport seek/loop/stop/restart cases "<<cases<<std::endl;
}
