#include "../Source/Plugin.cpp"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <vector>
int main(){juce::ScopedJuceInitialiser_GUI gui;using Clock=std::chrono::steady_clock;
 std::cout<<"sample_rate,block,mode,p50_us,p95_us,p99_us,max_us,budget_us,over_budget,events\n";
 for(int sr:{44100,48000,96000,192000})for(int block:{32,64,128,256,512})for(int mode=0;mode<4;++mode){
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(sr,block);p->setSync({true,12000,44,16});
 MotionChordSettings c{true,14,1,1};c.humanize=(mode&1)!=0;c.voiceLeading=(mode&2)!=0;p->setChord(c);
 juce::AudioBuffer<float> audio(1,block);juce::MidiBuffer m;m.ensureSize(65536);
 p->processBlock(audio,m);std::vector<double> timings;timings.reserve(512);int events=0,over=0;double budget=1e6*block/sr;
 for(int k=0;k<512;++k){m.clear();int root=36+(k/2)%48,ch=1+(k/2)%16;
 if(k%2==0)m.addEvent(juce::MidiMessage::noteOn(ch,root,(juce::uint8)100),block/2);
 else m.addEvent(juce::MidiMessage::noteOff(ch,root),block/2);
 auto a=Clock::now();p->processBlock(audio,m);double us=std::chrono::duration<double,std::micro>(Clock::now()-a).count();timings.push_back(us);if(us>budget)++over;
 for(auto e:m){if(e.samplePosition<0||e.samplePosition>=block)return 1;auto msg=e.getMessage();if(msg.isNoteOnOrOff())++events;}
 }
 if(!events||p->chordEngine.activeOutputs())return 2;
 std::sort(timings.begin(),timings.end());
 std::cout<<sr<<","<<block<<","<<mode<<","<<timings[256]<<","<<timings[486]<<","<<timings[506]<<","<<timings.back()<<","<<budget<<","<<over<<","<<events<<"\n";
 }return 0;}
