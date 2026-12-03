#include "MotionGlobalEngine.h"
#include <iostream>
#include <memory>
#include <vector>
int main()
{
    int cases=0;
    for(int buffer:{32,64,127,256,512,1024})for(int ch:{1,8,16})for(int transpose:{-24,0,24})
    {
        auto e=std::make_unique<MotionGlobalEngine>();e->prepare(buffer);
        const PerformanceState::Values values{transpose,150,100,25};
        constexpr int end=12000;const int note=60+transpose;
        juce::MidiBuffer midi;midi.ensureSize(65536);int on=0,off=0;
        for(int t=0;t<end;t+=buffer)
        {
            const int size=std::min(buffer,end-t);midi.clear();
            auto add=[&](int at,const juce::MidiMessage& msg){if(at>=t&&at<t+size)midi.addEvent(msg,at-t);};
            add(6000,juce::MidiMessage::noteOn(ch,60,(juce::uint8)100));
            add(6200,juce::MidiMessage::noteOff(ch,60));
            e->process(midi,size,48000,120,t/24000.0,values,false,16,false);
            for(auto event:midi)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                const int at=t+event.samplePosition;
                if(m.getChannel()!=ch||m.getNoteNumber()!=note)return 1;
                if(m.isNoteOn()){if(at!=7500||m.getVelocity()!=127||on||off)return 2;++on;}
                else {if(at!=7700||on!=1||off)return 3;++off;}
            }
        }
        if(on!=1||off!=1||e->allocatedVoices()!=0){std::cerr<<"Global mismatch "<<buffer<<" "<<ch<<" "<<transpose<<std::endl;return 4;}
        ++cases;
    }
    std::cout<<"Global swing / delayed note-off / transpose cases "<<cases<<std::endl;
}
