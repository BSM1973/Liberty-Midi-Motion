#include "MotionArpEngine.h"
#include <iostream>
#include <memory>
#include <cstring>
int main(int argc,char** argv)
{
    if(argc!=2||!MotionArpEngine::fastAppendAvailable()){std::cerr<<"Pinned JUCE fast append path unavailable\n";return 1;}
    juce::String csv="sample_rate,buffer,blocks,events,baseline_mean_us,candidate_mean_us,baseline_peak_us,candidate_peak_us,baseline_late,candidate_late,output_equal\n";
    for(int sr:{44100,48000,88200,96000,192000})for(int buffer:{32,64,127,128,256,512,1024})
    {
        auto baseline=std::make_unique<MotionArpEngine>(false),candidate=std::make_unique<MotionArpEngine>(true);
        baseline->prepare();candidate->prepare();
        MotionArpSettings a{true,4,1,6,50};a.repeat=4;
        juce::MidiBuffer input,x,y;input.ensureSize(65536);x.ensureSize(65536);y.ensureSize(65536);
        double total[2]{},peak[2]{};int late[2]{},blocks=0,events=0,ons=0,offs=0;
        for(int t=0;t<sr;t+=buffer)
        {
            const int size=std::min(buffer,sr-t);input.clear();
            if(t==0)for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)input.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
            x.clear();y.clear();x.addEvents(input,0,size,0);y.addEvents(input,0,size,0);
            auto run=[&](int side,MotionArpEngine& unit,juce::MidiBuffer& data)
            {
                const auto begin=juce::Time::getMillisecondCounterHiRes();
                unit.process(data,size,sr,120,t*120.0/(60.0*sr),a,false,false,MotionArpPattern::factory(0),4,0);
                const double us=1000.0*(juce::Time::getMillisecondCounterHiRes()-begin);
                total[side]+=us;peak[side]=std::max(peak[side],us);if(us>size*1000000.0/sr)++late[side];
            };
            // Alternate ordering to reduce systematic first/second run bias.
            if(blocks%2){run(1,*candidate,y);run(0,*baseline,x);}else{run(0,*baseline,x);run(1,*candidate,y);}
            if(x.data.size()!=y.data.size()||(x.data.size()>0&&std::memcmp(x.data.begin(),y.data.begin(),(size_t)x.data.size())!=0))
            {std::cerr<<"A/B differs "<<sr<<" "<<buffer<<" block "<<t<<std::endl;return 2;}
            for(auto ev:y){++events;auto m=ev.getMessage();if(m.isNoteOn())++ons;if(m.isNoteOff())++offs;}++blocks;
        }
        if(ons!=16384||offs!=ons||baseline->heldKeys.load()!=512||candidate->heldKeys.load()!=512)return 3;
        csv+=juce::String(sr)+","+juce::String(buffer)+","+juce::String(blocks)+","+juce::String(events)+","+juce::String(total[0]/blocks,3)+","+juce::String(total[1]/blocks,3)+","+juce::String(peak[0],3)+","+juce::String(peak[1],3)+","+juce::String(late[0])+","+juce::String(late[1])+",1\n";
        std::cout<<"ARP A/B "<<sr<<" "<<buffer<<" mean "<<total[0]/blocks<<" -> "<<total[1]/blocks<<" us peak "<<peak[0]<<" -> "<<peak[1]<<" us late "<<late[0]<<" -> "<<late[1]<<std::endl;
    }
    // Mixed message stream: variable length SysEx, same-sample controller, note,
    // sustain, transport discontinuity, disable and re-enable, exact ordering.
    auto baseline=std::make_unique<MotionArpEngine>(false),candidate=std::make_unique<MotionArpEngine>(true);
    baseline->prepare();candidate->prepare();MotionArpSettings a{true,4,2,6,75};a.repeat=4;
    juce::MidiBuffer x,y;const juce::uint8 payload[]{1,2,3,4,5,6};
    for(int t=0;t<64;++t)
    {
        x.clear();y.clear();
        if(t==0){x.addEvent(juce::MidiMessage::noteOn(2,60,(juce::uint8)100),0);x.addEvent(juce::MidiMessage::noteOn(2,67,(juce::uint8)90),0);}
        x.addEvent(juce::MidiMessage::createSysExMessage(payload,6),17);x.addEvent(juce::MidiMessage::controllerEvent(2,74,t),17);
        if(t==4)x.addEvent(juce::MidiMessage::controllerEvent(2,64,127),0);
        if(t==8)x.addEvent(juce::MidiMessage::noteOff(2,60),32);
        if(t==12)x.addEvent(juce::MidiMessage::controllerEvent(2,64,0),0);
        if(t==20)x.addEvent(juce::MidiMessage::allNotesOff(2),0);
        if(t==25)x.addEvent(juce::MidiMessage::noteOn(3,62,(juce::uint8)90),4);
        y.addEvents(x,0,256,0);
        const bool bypass=t>=30&&t<40,reset=t==24;
        baseline->process(x,256,48000,120,t*256/24000.0,a,bypass,reset,MotionArpPattern::factory(0),4,0);
        candidate->process(y,256,48000,120,t*256/24000.0,a,bypass,reset,MotionArpPattern::factory(0),4,0);
        if(x.data.size()!=y.data.size()||(x.data.size()>0&&std::memcmp(x.data.begin(),y.data.begin(),(size_t)x.data.size())!=0))return 4;
    }
    return juce::File(juce::String::fromUTF8(argv[1])).replaceWithText(csv)?0:5;
}
