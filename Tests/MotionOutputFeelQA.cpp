#include "../Source/Plugin.cpp"
#include <iostream>
int main()
{
 juce::ScopedJuceInitialiser_GUI gui;MotionOutputFeel e;e.prepare();juce::MidiBuffer m;int count=0;
 for(int mode=1;mode<=8;++mode)for(int root=0;root<12;++root)for(int note=0;note<128;++note)
 {
  int w=root|(mode<<4)|(16<<8);m.clear();m.addEvent(juce::MidiMessage::noteOn(1,note,(juce::uint8)80),7);e.process(m,w,false);
  auto msg=(*m.begin()).getMessage();const int target=MotionOutputFeel::quantize(note,w);if(!msg.isNoteOn()||msg.getNoteNumber()!=target||!MotionOutputFeel::allowed(target,w)||msg.getVelocity()<64||msg.getVelocity()>96)return 1;
  m.clear();m.addEvent(juce::MidiMessage::noteOff(1,note),11);e.process(m,0,true);if((*m.begin()).getMessage().getNoteNumber()!=target||!(*m.begin()).getMessage().isNoteOff())return 2;
  ++count;
 }
 // Independent musical oracle: compare actual scale membership against interval lists.
 const int expected[9][12]={{0,1,2,3,4,5,6,7,8,9,10,11},{0,2,4,5,7,9,11,-1,-1,-1,-1,-1},{0,2,3,5,7,8,10,-1,-1,-1,-1,-1},{0,2,4,7,9,-1,-1,-1,-1,-1,-1,-1},{0,3,5,7,10,-1,-1,-1,-1,-1,-1,-1},{0,2,3,5,7,9,10,-1,-1,-1,-1,-1},{0,2,4,5,7,9,10,-1,-1,-1,-1,-1},{0,2,3,5,7,8,11,-1,-1,-1,-1,-1},{0,3,5,6,7,10,-1,-1,-1,-1,-1,-1}};
 for(int mode=0;mode<9;++mode)for(int root=0;root<12;++root)for(int note=0;note<128;++note){bool allowed=false;for(int interval:expected[mode])if(interval>=0&&interval==(note-root+120)%12)allowed=true;if(MotionOutputFeel::allowed(note,root|(mode<<4))!=allowed)return 12;}
 // Two distinct sources converge on C: one onset and one final release, even across bypass changes.
 for(int ch=1;ch<=16;++ch)
 {
  e.prepare();m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);m.addEvent(juce::MidiMessage::noteOn(ch,61,(juce::uint8)100),1);e.process(m,16,false);
  if(m.getNumEvents()!=1||(*m.begin()).getMessage().getNoteNumber()!=60)return 6;
  m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),2);e.process(m,0,true);if(!m.isEmpty())return 7;
  m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,61),3);e.process(m,0,true);if(m.getNumEvents()!=1||(*m.begin()).getMessage().getNoteNumber()!=60)return 8;
  // Disabled scale is transparent to repeated note-on/off events.
  m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)100),0);m.addEvent(juce::MidiMessage::noteOn(ch,60,(juce::uint8)90),1);e.process(m,0,false);if(m.getNumEvents()!=2)return 9;
  m.clear();m.addEvent(juce::MidiMessage::noteOff(ch,60),0);m.addEvent(juce::MidiMessage::noteOff(ch,60),1);e.process(m,0,false);if(m.getNumEvents()!=2)return 10;
  m.clear();m.addEvent(juce::MidiMessage::noteOn(ch,61,(juce::uint8)100),0);e.process(m,16,false);m.clear();m.addEvent(juce::MidiMessage::allNotesOff(ch),0);e.process(m,0,true);if(e.merging!=0||m.getNumEvents()!=1)return 11;
 }
 auto p=std::make_unique<MotionProcessor>();p->prepareToPlay(48000,64);p->outputFeelWord.store(1<<4);
 juce::AudioBuffer<float> a(1,64);m.clear();m.addEvent(juce::MidiMessage::noteOn(1,61,(juce::uint8)100),5);p->processBlock(a,m);bool on=false;for(auto event:m)on|=event.getMessage().isNoteOn()&&event.getMessage().getNoteNumber()==60&&event.samplePosition==5;if(!on)return 3;
 p->outputFeelWord.store(0);m.clear();m.addEvent(juce::MidiMessage::noteOff(1,61),6);p->processBlock(a,m);bool off=false;for(auto event:m)off|=event.getMessage().isNoteOff()&&event.getMessage().getNoteNumber()==60;if(!off)return 4;
 p->outputFeelWord.store(3|(2<<4)|(12<<8));juce::MemoryBlock state;p->getStateInformation(state);p->outputFeelWord.store(0);p->setStateInformation(state.getData(),int(state.getSize()));if(p->outputFeelWord.load()!=(3|(2<<4)|(12<<8)))return 5;
 std::cout<<count<<" scale and velocity cases, held release and project roundtrip\n";return 0;
}
