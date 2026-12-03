#include "MotionSeqEngine.h"
#include <iostream>
#include <memory>
int main()
{
    int cases=0,events=0;
    for(int length:{4,8,12,16})for(int direction:{0,1,2,3})for(int probability:{0,100})for(int channel:{1,8,16})
    {
        auto unit=std::make_unique<MotionSeqEngine>();unit->prepare();MotionSeqSettings v;v.enabled=true;v.length=length;v.direction=direction;
        for(int i=0;i<16;++i){auto& x=v.steps[i];x.pitch=i-8;x.probability=probability;x.gate=50;x.ratchet=2;x.velocity=64+i;}
        juce::MidiBuffer ev;ev.ensureSize(65536);int sounding=-1,on=0,off=0,previous=-1;
        constexpr int blocks=32,buffer=6000;
        for(int g=0;g<blocks;++g)
        {
            ev.clear();if(g==0)ev.addEvent(juce::MidiMessage::noteOn(channel,60,(juce::uint8)100),0);
            unit->process(ev,buffer,48000,120,g*.25,v,false,false,4,0);
            int local=0;
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                if(m.getChannel()!=channel)return 1;
                if(m.isNoteOn())
                {
                    int i=m.getNoteNumber()-52;
                    if(sounding>=0||i<0||i>=length||m.getVelocity()!=64+i||event.samplePosition!=local*3000)return 2;
                    if(direction<3){int expected=g%length;if(direction==1)expected=length-1-expected;if(direction==2){const int cycle=2*length-2,phase=g%cycle;expected=phase<length?phase:cycle-phase;}if(i!=expected)return 3;}
                    if(local==1&&i!=previous)return 4;
                    sounding=m.getNoteNumber();previous=i;++on;++local;
                }
                else{if(sounding!=m.getNoteNumber()||event.samplePosition!=(local-1)*3000+1500)return 5;sounding=-1;++off;}
            }
            if(local!=(probability?2:0)||sounding>=0)return 6;
        }
        if(on!=(probability?64:0)||off!=on)return 7;
        ev.clear();ev.addEvent(juce::MidiMessage::noteOff(channel,60),0);unit->process(ev,buffer,48000,120,8,v,false,false,4,0);
        if(unit->retainedKeys.load()!=0)return 8;for(auto event:ev)if(event.getMessage().isNoteOn())return 9;
        ++cases;events+=on+off;
    }
    std::cout<<"SEQ direction probability cases "<<cases<<", paired MIDI events "<<events<<std::endl;return 0;
}
