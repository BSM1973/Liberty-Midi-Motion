#include "MotionArpEngine.h"
#include <iostream>
#include <memory>
#include <array>
int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    juce::String csv="sample_rate,buffer,blocks,note_on,note_off,peak_us,over_budget,active_notes\n";
    for(int sr:{44100,48000,88200,96000,192000})for(int buffer:{32,64,127,128,256,512,1024})
    {
        auto unit=std::make_unique<MotionArpEngine>();unit->prepare();
        MotionArpSettings a{true,4,1,6,50};a.repeat=4;
        const double perSample=120.0/(60.0*sr);
        std::array<bool,2048> sounding{};int active=0,ons=0,offs=0,blocks=0,late=0;double peak=0;
        juce::MidiBuffer ev;ev.ensureSize(65536);
        for(int t=0;t<sr;t+=buffer)
        {
            const int size=std::min(buffer,sr-t);ev.clear();
            if(t==0)for(int ch=1;ch<=16;++ch)for(int n=36;n<68;++n)ev.addEvent(juce::MidiMessage::noteOn(ch,n,(juce::uint8)100),0);
            const auto begin=juce::Time::getMillisecondCounterHiRes();
            unit->process(ev,size,sr,120,t*perSample,a,false,false,MotionArpPattern::factory(0),4,0);
            const auto us=1000.0*(juce::Time::getMillisecondCounterHiRes()-begin);peak=std::max(peak,us);++blocks;if(us>size*1000000.0/sr)++late;
            for(auto event:ev)
            {
                const auto m=event.getMessage();if(!m.isNoteOnOrOff())continue;
                const int ch=m.getChannel(),n=m.getNoteNumber(),id=(ch-1)*128+n;
                if(ch<1||ch>16||n<36||n>=68||event.samplePosition<0||event.samplePosition>=size)return 2;
                if(m.isNoteOn()){if(sounding[id])return 3;sounding[id]=true;++active;++ons;}
                else{if(!sounding[id])return 4;sounding[id]=false;--active;++offs;}
            }
        }
        if(ons!=16384||offs!=ons||active||unit->heldKeys.load()!=512)
        {std::cerr<<"ARP load "<<sr<<" "<<buffer<<" on "<<ons<<" off "<<offs<<" active "<<active<<" held "<<unit->heldKeys.load()<<std::endl;return 5;}
        ev.clear();for(int ch=1;ch<=16;++ch)ev.addEvent(juce::MidiMessage::allSoundOff(ch),0);
        unit->process(ev,buffer,sr,120,2.0,a,false,false,MotionArpPattern::factory(0),4,0);
        if(unit->heldKeys.load()!=0)return 6;
        for(auto event:ev)if(event.getMessage().isNoteOn())return 7;
        csv+=juce::String(sr)+","+juce::String(buffer)+","+juce::String(blocks)+","+juce::String(ons)+","+juce::String(offs)+","+juce::String(peak,3)+","+juce::String(late)+","+juce::String(active)+"\n";
        std::cout<<"ARP load "<<sr<<" "<<buffer<<" "<<ons<<"/"<<offs<<" peak "<<peak<<"us, deadline misses "<<late<<std::endl;
    }
    return juce::File(juce::String::fromUTF8(argv[1])).replaceWithText(csv)?0:8;
}
