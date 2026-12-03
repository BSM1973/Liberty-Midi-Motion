#include "MotionSeqEngine.h"
#include <iostream>
#include <memory>
#include <vector>
#include <tuple>
using Event=std::tuple<int,int,int,int>;
static std::vector<Event> render(int buffer,int direction,int swing,int ratchet,int probability)
{
    auto e=std::make_unique<MotionSeqEngine>();e->prepare();MotionSeqSettings s;s.enabled=true;s.direction=direction;s.swing=swing;s.length=12;
    for(int i=0;i<16;++i){auto& x=s.steps[i];x.on=true;x.pitch=i-6;x.velocity=80+i;x.gate=55;x.ratchet=ratchet;x.probability=probability;}
    std::vector<Event> out;juce::MidiBuffer m;m.ensureSize(65536);
    for(int t=0;t<96000;t+=buffer){
        int n=std::min(buffer,96000-t);m.clear();
        if(t==0)m.addEvent(juce::MidiMessage::noteOn(8,60,(juce::uint8)100),0);
        if(t<=90000&&t+n>90000)m.addEvent(juce::MidiMessage::noteOff(8,60),90000-t);
        e->process(m,n,48000,120,t/24000.0,s,false,false,4,0);
        for(auto ev:m){auto x=ev.getMessage();if(x.isNoteOnOrOff())out.emplace_back(t+ev.samplePosition,x.getChannel(),x.getNoteNumber(),x.isNoteOn()?x.getVelocity():0);}
    }
    return out;
}
int main(){
    int cases=0;
    for(int d:{0,1,2,3})for(int swing:{0,25})for(int ratchet:{1,2,4})for(int probability:{37,100}){
        auto expected=render(32,d,swing,ratchet,probability);
        if(expected.empty())return 1;
        for(int b:{64,127,128,256,512,1024}){
            auto actual=render(b,d,swing,ratchet,probability);
            if(actual!=expected){std::cerr<<"Partition mismatch buffer "<<b<<" direction "<<d<<" swing "<<swing<<" ratchet "<<ratchet<<" probability "<<probability<<" events "<<actual.size()<<"/"<<expected.size()<<std::endl;return 2;}++cases;
        }
    }
    std::cout<<"SEQ partition equivalence cases "<<cases<<std::endl;
}
