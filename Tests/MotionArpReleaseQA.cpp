#include "MotionArpEngine.h"
#include <iostream>
#include <memory>
int main()
{
    int cases=0;
    for(int channel:{1,8,16})for(bool pedal:{false,true})for(int octaves:{1,2})for(int buffer:{32,127,512})
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,octaves,6,40};a.repeat=4;
        juce::MidiBuffer ev;ev.ensureSize(65536);
        int ons=0,offs=0;std::array<bool,128> sounding{};
        constexpr int end=12000;
        for(int t=0;t<end;t+=buffer)
        {
            const int size=std::min(buffer,end-t);ev.clear();
            auto add=[&](int at,const juce::MidiMessage& m){if(at>=t&&at<t+size)ev.addEvent(m,at-t);};
            if(pedal)add(0,juce::MidiMessage::controllerEvent(channel,64,127));
            add(0,juce::MidiMessage::noteOn(channel,60,(juce::uint8)100));
            add(0,juce::MidiMessage::noteOn(channel,64,(juce::uint8)100));
            add(1000,juce::MidiMessage::noteOff(channel,60));
            if(pedal)add(4000,juce::MidiMessage::controllerEvent(channel,64,0));
            unit->process(ev,size,48000,120,t/24000.0,a,false,false,MotionArpPattern::factory(0),4,0);
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                int at=t+event.samplePosition,n=m.getNoteNumber();
                if(m.getChannel()!=channel||event.samplePosition<0||event.samplePosition>=size)return 1;
                if(m.isNoteOn())
                {
                    if(sounding[n]||((n==60||n==72)&&at>=(pedal?4000:1000)))
                    {std::cerr<<"Stale ratchet "<<channel<<" "<<pedal<<" "<<octaves<<" "<<buffer<<" note "<<n<<" sample "<<at<<std::endl;return 2;}
                    sounding[n]=true;++ons;
                }
                else{if(!sounding[n])return 3;sounding[n]=false;++offs;}
            }
        }
        const int expected=pedal?11:9;
        if(ons!=expected||offs!=ons||unit->heldKeys.load()!=1){std::cerr<<"Ratchet counts "<<ons<<"/"<<offs<<" expected "<<expected<<std::endl;return 4;}
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(channel,64),0);unit->process(ev,buffer,48000,120,.5,a,false,false,MotionArpPattern::factory(0),4,0);
        if(unit->heldKeys.load()!=0)return 5;for(auto event:ev)if(event.getMessage().isNoteOn())return 6;
        ++cases;
    }
    std::cout<<"Ratchet source release scenarios "<<cases<<std::endl;return 0;
}
