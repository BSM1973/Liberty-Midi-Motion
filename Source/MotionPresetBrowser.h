#pragma once
#include "MotionSnapshot.h"
#include "MotionGeometry.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <vector>

inline void motionWriteSeq(juce::XmlElement& x,const MotionSeqSettings& seq)
{
    auto* node=x.createNewChildElement("StepSequencer");node->setAttribute("settings",(int)seq.pack());node->setAttribute("feel",(int)seq.feelPack());node->setAttribute("name",juce::String::fromUTF8(seq.name.data()));
    for(int i=0;i<16;++i)node->setAttribute("s"+juce::String(i),(int)seq.steps[i].pack());
}
inline MotionSeqSettings motionReadSeq(const juce::XmlElement& x)
{
    MotionSeqSettings seq;if(auto* node=x.getChildByName("StepSequencer")){seq.read((unsigned)node->getIntAttribute("settings",(int)seq.pack()));seq.readFeel((unsigned)node->getIntAttribute("feel",(int)seq.feelPack()));node->getStringAttribute("name").substring(0,12).copyToUTF8(seq.name.data(),seq.name.size());for(int i=0;i<16;++i)seq.steps[i]=MotionSeqStep::decode((unsigned)node->getIntAttribute("s"+juce::String(i),(int)seq.steps[i].pack()));}seq.sanitize();return seq;
}
inline void motionWriteSeqBank(juce::XmlElement& x,const MotionSeqBank& bank)
{
    auto* node=x.createNewChildElement("SeqBank");
    for(int i=0;i<16;++i){auto* slot=node->createNewChildElement("Slot");slot->setAttribute("id",i);motionWriteSeq(*slot,bank[i]);}
}
inline MotionSeqBank motionReadSeqBank(const juce::XmlElement& x,const MotionSeqSettings& seq)
{
    auto bank=motionDefaultSeqBank();
    if(auto* node=x.getChildByName("SeqBank"))for(auto* child=node->getFirstChildElement();child;child=child->getNextElement())
    {const int i=child->getIntAttribute("id",-1);if(child->hasTagName("Slot")&&i>=0&&i<16)bank[i]=motionSeqStored(motionReadSeq(*child),i);}
    bank[seq.slot]=motionSeqStored(seq,seq.slot);return bank;
}
inline void motionWriteArpBank(juce::XmlElement& x,const MotionArpBank& bank)
{
    auto* node=x.createNewChildElement("ArpBank");
    for(int i=0;i<16;++i)
    {
        auto* p=node->createNewChildElement("Pattern");p->setAttribute("slot",i);p->setAttribute("length",bank[i].length);
        for(int j=0;j<4;++j)p->setAttribute("w"+juce::String(j),juce::String((juce::int64)bank[i].words[j]));
        p->setAttribute("name",juce::String::fromUTF8(bank[i].name.data()));
        for(int j=0;j<32;++j)if(bank[i].details[j])p->setAttribute("d"+juce::String(j),(int)bank[i].details[j]);
    }
}
inline MotionArpBank motionReadArpBank(const juce::XmlElement& x)
{
    auto bank=motionDefaultArpBank();
    if(auto* node=x.getChildByName("ArpBank"))for(auto* p=node->getFirstChildElement();p;p=p->getNextElement())
    {
        if(!p->hasTagName("Pattern"))continue;
        const int i=p->getIntAttribute("slot",-1);if(i<0||i>=16)continue;
        auto& dst=bank[i];dst.length=p->getIntAttribute("length",16);
        for(int j=0;j<4;++j){const auto v=p->getStringAttribute("w"+juce::String(j),juce::String((juce::int64)dst.words[j])).getLargeIntValue();if(v>=0&&v<=4294967295LL)dst.words[j]=(std::uint32_t)v;}
        p->getStringAttribute("name").substring(0,12).copyToUTF8(dst.name.data(),dst.name.size());
        for(int j=0;j<32;++j){const int v=p->getIntAttribute("d"+juce::String(j),0);dst.details[j]=v>0&&v<8388608?(std::uint32_t)v:0;}
        dst.sanitize();
    }
    return bank;
}
class MotionPresetBrowser final : public juce::Component, private juce::ListBoxModel
{
    struct Entry { juce::String id,name,category; MotionSnapshot state; bool user=false; };
public:
    std::function<MotionSnapshot()> capture;
    std::function<void(int)> load;
    std::function<void()> catalogChanged;
    std::function<void(int)> saved;
    int count() const {return (int)entries.size();}
    juce::String presetName(int i) const {return i>=0&&i<count()?entries[(size_t)i].name:juce::String();}
    juce::String presetId(int i) const {return i>=0&&i<count()?entries[(size_t)i].id:juce::String();}
    MotionSnapshot presetState(int i) const {return i>=0&&i<count()?entries[(size_t)i].state:MotionSnapshot{};}
    void focusSaveName(){if(name.isShowing())name.grabKeyboardFocus();}
    bool qualifySaveAction(juce::String& report)
    {
        if(isolatedDirectory==juce::File()){report+="Isolated storage required";return false;}
        const int before=count();
        name.setText(juce::String::fromUTF8(u8"Pr\u00e9r\u00e9glage QA \u00e9tendu - nom utilisateur long avec accents et caract\u00e8res"),false);
        save.onClick();
        if(count()!=before+1||!selected()||!selected()->name.startsWith(juce::String::fromUTF8(u8"Pr\u00e9r\u00e9glage QA")))
        {report+="Header save / accented user name";return false;}
        return true;
    }
    bool isFavorite(int i) const {return i>=0&&i<count()&&favorites.contains(entries[(size_t)i].id);}
    bool toggleFavorite(int i)
    {
        if(i<0||i>=count())return false;
        const auto id=entries[(size_t)i].id;
        // Reload the persisted list before toggling to avoid stale state in another editor.
        favorites.clear();favorites.addLines(directory().getChildFile("favorites.txt").loadFileAsString());
        const auto previous=favorites;
        if(favorites.contains(id))favorites.removeString(id);else favorites.add(id);
        const bool ok=writeFavorites();
        if(!ok){favorites=previous;status.setText(tr("Erreur favoris","Favorites write failed"),juce::dontSendNotification);}
        refresh();return ok;
    }
    bool qualifyStorage(juce::String& report)
    {
        if(isolatedDirectory==juce::File()){report+="Test directory required";return false;}
        open();
        const int initial=count();
        // Verify the actual factory catalog before testing user storage.
        if(initial!=100){report+="Factory preset count";return false;}
        for(int i=0;i<initial;++i)for(int j=0;j<i;++j)
            if(presetId(i)==presetId(j)||presetName(i)==presetName(j)||presetState(i)==presetState(j)){report+="Duplicate factory preset";return false;}

        MotionSnapshot sample;sample.outputFeel=3|(2<<4)|(12<<8);sample.values={20,40,60,80};sample.channel=5;sample.routes={20,-1,74,-1};sample.globals={-7,120,65,20};sample.globalRoutes={-1,199,-1,-1};sample.sync={true,13550,68,8};sample.maps[0]=PerformanceState::makeMap(2,32,96);sample.matrix[0]=PerformanceState::makeRoute(0,7,111,1);sample.matrix[3]=PerformanceState::makeRoute(0,90,12,2);sample.arp={true,7,3,2,55};sample.arp.swing=25;sample.arp.velocity=137;sample.arp.repeat=3;sample.arp.probability=83;sample.arp.accent=42;sample.arp.pattern=11;sample.arpBank[11].length=24;sample.arpBank[11].setStep(7,5);sample.arpBank[11].setDetail(7,37,142,65);juce::String::fromUTF8(u8"\u00c9lan").copyToUTF8(sample.arpBank[11].name.data(),sample.arpBank[11].name.size());
        capture=[sample]{return sample;};
        name.setText("QA isolated preset",false);saveUser();
        if(count()!=initial+1){report+="User save";return false;}
        search.setText("QA isolated preset",false);refresh();
        if(visible.size()!=1||!selected()||selected()->state!=sample){report+="Search / reload";return false;}
        favorite.onClick();
        filter.setSelectedId(2,juce::dontSendNotification);refresh();
        if(visible.size()!=1){report+="Favorite filter";return false;}
        const auto id=selected()->id;
        open();
        if(!favorites.contains(id)||visible.size()!=1){report+="Favorite persistence";return false;}
        bool loaded=false;
        load=[&](int i){loaded=presetState(i)==sample;};
        loadSelection();load={};
        if(!loaded){report+="Browser load";return false;}
        const int index=(int)(selected()-entries.data());
        if(!toggleFavorite(index)||isFavorite(index)){report+="Header favorite removal";return false;}
        if(!toggleFavorite(index)||!isFavorite(index)){report+="Header favorite restore";return false;}
        search.setText("nonexistent QA entry",false);refresh();
        if(!visible.empty()||loadButton.isEnabled()){report+="Empty result";return false;}
        // Old user preset without outputFeel must load with the new processing disabled.
        juce::XmlElement legacy("MotionPreset");legacy.setAttribute("name","QA legacy preset");legacy.setAttribute("channel",7);legacy.setAttribute("v0",83);legacy.setAttribute("r0",74);
        auto legacyFile=directory().getChildFile("qa-legacy.motionpreset");
        if(!legacy.writeTo(legacyFile)){report+="Legacy preset fixture write";return false;}
        open();bool legacyFound=false;
        for(int i=0;i<count();++i)if(presetId(i)=="qa-legacy"){auto old=presetState(i);legacyFound=old.outputFeel==0&&old.channel==7&&old.values[0]==83&&old.routes[0]==74;break;}
        if(!legacyFound){report+="Legacy preset migration";return false;}
        if(!legacyFile.deleteFile()){report+="Legacy fixture cleanup";return false;}
        open();return true;
    }
    bool qualify(juce::String& report) const {return motionCheckChildren(*this,report)&&motionCheckButtonText(*this,report)&&motionCheckComboText(filter,report)&&motionCheckComboOptions(filter,report)&&detail.getHeight()>=64;}
    std::function<void()> close;
    explicit MotionPresetBrowser(juce::File testDirectory=juce::File()) : isolatedDirectory(std::move(testDirectory))
    {
        entries={{"factory1","Init","Init",{}},{"factory2","Neon Cascade","Arpeggios",{{90,40,75,24}}},
                 {"factory3","Glass Steps","Bass Sequences",{{72,86,42,55}}},
                 {"factory4","Wide Motion","Performance",{{100,56,112,80}}}};
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=1; s.arp.gate=35; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory5","Ascending Pulse","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=1; s.arp.octaves=2; s.arp.gate=39; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory6","Descending Pulse","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=2; s.arp.octaves=3; s.arp.gate=43; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory7","Pendulum Keys","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=5; s.arp.mode=4; s.arp.octaves=1; s.arp.gate=47; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory8","Random Sparks","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=2; s.arp.gate=51; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory9","Octave Ladder","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=7; s.arp.mode=5; s.arp.octaves=3; s.arp.gate=55; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory10","Triplet Flight","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=6; s.arp.octaves=1; s.arp.gate=59; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory11","Chord Stabs","Arpeggios",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=2; s.arp.mode=8; s.arp.octaves=2; s.arp.gate=63; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory12","Slow Orbit","Arpeggios",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(4); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=0; s.seq.direction=0; s.sanitize(); entries.push_back({"factory13","Sub Drive","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(5); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=8; s.seq.direction=0; s.sanitize(); entries.push_back({"factory14","Acid Steps","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(6); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=16; s.seq.direction=0; s.sanitize(); entries.push_back({"factory15","Broken Bass","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(7); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=24; s.seq.direction=0; s.sanitize(); entries.push_back({"factory16","Octave Bass","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(8); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=32; s.seq.direction=0; s.sanitize(); entries.push_back({"factory17","Syncopated Low","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(9); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=12; s.seq.direction=0; s.sanitize(); entries.push_back({"factory18","Rolling Sub","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(10); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=20; s.seq.direction=0; s.sanitize(); entries.push_back({"factory19","Minor Runner","Bass Sequences",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(11); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=28; s.seq.direction=0; s.sanitize(); entries.push_back({"factory20","Bass Ratchets","Bass Sequences",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,1,0,false}; s.sanitize(); entries.push_back({"factory21","Major Lift","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,2,1,true}; s.sanitize(); entries.push_back({"factory22","Minor Drift","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,3,2,false}; s.sanitize(); entries.push_back({"factory23","Jazz Walk","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,4,3,true}; s.sanitize(); entries.push_back({"factory24","Open Cadence","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,5,4,false}; s.sanitize(); entries.push_back({"factory25","Soul Changes","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,6,5,true}; s.sanitize(); entries.push_back({"factory26","Folk Motion","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,7,6,false}; s.sanitize(); entries.push_back({"factory27","Minor Resolve","Chord Progressions",s}); }
        { MotionSnapshot s; s.chord={true,0,0,0,8,0,true}; s.sanitize(); entries.push_back({"factory28","Pop Cycle","Chord Progressions",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=1; s.arp.gate=44; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory29","Slow Horizon","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=1; s.arp.octaves=2; s.arp.gate=48; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory30","Tension Rise","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=2; s.arp.octaves=3; s.arp.gate=52; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory31","Wide Suspense","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=5; s.arp.mode=4; s.arp.octaves=1; s.arp.gate=56; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory32","Dark Pulse","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=2; s.arp.gate=60; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory33","Epic Steps","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=7; s.arp.mode=5; s.arp.octaves=3; s.arp.gate=64; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory34","Distant Signal","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=6; s.arp.octaves=1; s.arp.gate=68; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory35","Trailer Drive","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=2; s.arp.mode=8; s.arp.octaves=2; s.arp.gate=72; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory36","Final Scene","Cinematic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=2; s.arp.gate=47; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory37","Digital Pulse","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=1; s.arp.octaves=3; s.arp.gate=51; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory38","Circuit Steps","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=2; s.arp.octaves=1; s.arp.gate=55; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory39","Electro Swing","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=5; s.arp.mode=4; s.arp.octaves=2; s.arp.gate=59; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory40","Bit Cascade","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=3; s.arp.gate=63; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory41","Neon Grid","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=7; s.arp.mode=5; s.arp.octaves=1; s.arp.gate=67; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory42","Machine Groove","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=6; s.arp.octaves=2; s.arp.gate=71; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory43","Voltage Run","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=2; s.arp.mode=8; s.arp.octaves=3; s.arp.gate=75; s.arp.swing=0; s.arp.probability=100; s.sanitize(); entries.push_back({"factory44","Electric Orbit","Electronic",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=3; s.arp.gate=85; s.arp.swing=0; s.arp.probability=85; s.sanitize(); entries.push_back({"factory45","Soft Clouds","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=1; s.arp.octaves=1; s.arp.gate=86; s.arp.swing=0; s.arp.probability=86; s.sanitize(); entries.push_back({"factory46","Floating Keys","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=2; s.arp.octaves=2; s.arp.gate=87; s.arp.swing=0; s.arp.probability=87; s.sanitize(); entries.push_back({"factory47","Long Echo","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=5; s.arp.mode=4; s.arp.octaves=3; s.arp.gate=88; s.arp.swing=0; s.arp.probability=88; s.sanitize(); entries.push_back({"factory48","Quiet Stars","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=1; s.arp.gate=89; s.arp.swing=0; s.arp.probability=89; s.sanitize(); entries.push_back({"factory49","Slow Bloom","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=7; s.arp.mode=5; s.arp.octaves=2; s.arp.gate=90; s.arp.swing=0; s.arp.probability=90; s.sanitize(); entries.push_back({"factory50","Airy Motion","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=6; s.arp.octaves=3; s.arp.gate=91; s.arp.swing=0; s.arp.probability=91; s.sanitize(); entries.push_back({"factory51","Dream Drift","Ambient",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=2; s.arp.mode=8; s.arp.octaves=1; s.arp.gate=92; s.arp.swing=0; s.arp.probability=92; s.sanitize(); entries.push_back({"factory52","Deep Space","Ambient",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(4); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=0; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory53","Warehouse","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(5); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=8; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory54","Peak Time","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(6); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=16; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory55","Hypnotic Loop","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(7); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=24; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory56","Hard Pulse","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(8); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=32; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory57","Dub Steps","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(9); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=12; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory58","Minimal Drive","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(10); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=20; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory59","Industrial","Techno",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(11); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=28; s.seq.direction=0; s.seq.gateScale=65; s.sanitize(); entries.push_back({"factory60","After Hours","Techno",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=2; s.arp.gate=56; s.arp.swing=20; s.arp.probability=100; s.sanitize(); entries.push_back({"factory61","Classic Jack","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=1; s.arp.octaves=3; s.arp.gate=60; s.arp.swing=23; s.arp.probability=100; s.sanitize(); entries.push_back({"factory62","Deep Groove","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=2; s.arp.octaves=1; s.arp.gate=64; s.arp.swing=26; s.arp.probability=100; s.sanitize(); entries.push_back({"factory63","Garage Shuffle","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=5; s.arp.mode=4; s.arp.octaves=2; s.arp.gate=68; s.arp.swing=29; s.arp.probability=100; s.sanitize(); entries.push_back({"factory64","Disco Steps","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=4; s.arp.mode=0; s.arp.octaves=3; s.arp.gate=72; s.arp.swing=32; s.arp.probability=100; s.sanitize(); entries.push_back({"factory65","Piano Pulse","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=7; s.arp.mode=5; s.arp.octaves=1; s.arp.gate=76; s.arp.swing=35; s.arp.probability=100; s.sanitize(); entries.push_back({"factory66","French Touch","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=3; s.arp.mode=6; s.arp.octaves=2; s.arp.gate=80; s.arp.swing=38; s.arp.probability=100; s.sanitize(); entries.push_back({"factory67","Late Night","House",s}); }
        { MotionSnapshot s; s.arp.enabled=true; s.arp.rate=2; s.arp.mode=8; s.arp.octaves=3; s.arp.gate=84; s.arp.swing=41; s.arp.probability=100; s.sanitize(); entries.push_back({"factory68","Soulful Jack","House",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(10); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=0; s.seq.direction=0; s.sanitize(); entries.push_back({"factory69","Boom Bap","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(11); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=8; s.seq.direction=0; s.sanitize(); entries.push_back({"factory70","Trap Rolls","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(12); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=16; s.seq.direction=0; s.sanitize(); entries.push_back({"factory71","Lo Fi Keys","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(13); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=24; s.seq.direction=0; s.sanitize(); entries.push_back({"factory72","Lazy Pocket","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(14); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=32; s.seq.direction=0; s.sanitize(); entries.push_back({"factory73","West Coast","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(15); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=12; s.seq.direction=0; s.sanitize(); entries.push_back({"factory74","Drill Steps","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(1); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=20; s.seq.direction=0; s.sanitize(); entries.push_back({"factory75","Half Time","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(2); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=28; s.seq.direction=0; s.sanitize(); entries.push_back({"factory76","Dusty Groove","Hip-Hop",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(13); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=0; s.seq.direction=0; s.sanitize(); entries.push_back({"factory77","Odd Orbit","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(14); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=8; s.seq.direction=1; s.sanitize(); entries.push_back({"factory78","Broken Clock","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(15); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=16; s.seq.direction=2; s.sanitize(); entries.push_back({"factory79","Reverse Steps","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(1); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=24; s.seq.direction=3; s.sanitize(); entries.push_back({"factory80","Random Walk","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(2); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=32; s.seq.direction=0; s.sanitize(); entries.push_back({"factory81","Fractured Pulse","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(3); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=12; s.seq.direction=1; s.sanitize(); entries.push_back({"factory82","Glitch Rolls","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(4); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=20; s.seq.direction=2; s.sanitize(); entries.push_back({"factory83","Unstable Grid","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(5); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=28; s.seq.direction=3; s.sanitize(); entries.push_back({"factory84","Asymmetric","Experimental",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(1); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=0; s.seq.direction=0; s.sanitize(); entries.push_back({"factory85","Seed Garden","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(2); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=8; s.seq.direction=0; s.sanitize(); entries.push_back({"factory86","Evolving Steps","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(3); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=16; s.seq.direction=0; s.sanitize(); entries.push_back({"factory87","Chance Motion","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(4); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=24; s.seq.direction=0; s.sanitize(); entries.push_back({"factory88","Pattern Bloom","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(5); s.seq.enabled=true; s.seq.rate=0; s.seq.swing=32; s.seq.direction=0; s.sanitize(); entries.push_back({"factory89","Modular Drift","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(6); s.seq.enabled=true; s.seq.rate=1; s.seq.swing=12; s.seq.direction=0; s.sanitize(); entries.push_back({"factory90","Infinite Loop","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(7); s.seq.enabled=true; s.seq.rate=2; s.seq.swing=20; s.seq.direction=0; s.sanitize(); entries.push_back({"factory91","Branching Paths","Generative",s}); }
        { MotionSnapshot s; s.seq=motionFactorySeq(8); s.seq.enabled=true; s.seq.rate=3; s.seq.swing=28; s.seq.direction=0; s.sanitize(); entries.push_back({"factory92","Probability Keys","Generative",s}); }
        { MotionSnapshot s; s.globals={-12,100,90,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory93","Tight Keys","Performance",s}); }
        { MotionSnapshot s; s.globals={0,70,100,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory94","Soft Touch","Performance",s}); }
        { MotionSnapshot s; s.globals={0,130,100,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory95","Wide Dynamics","Performance",s}); }
        { MotionSnapshot s; s.globals={12,100,100,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory96","Octave Lift","Performance",s}); }
        { MotionSnapshot s; s.globals={-12,90,90,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory97","Low Register","Performance",s}); }
        { MotionSnapshot s; s.globals={0,100,25,0}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory98","Short Stabs","Performance",s}); }
        { MotionSnapshot s; s.globals={0,100,85,30}; s.outputFeel=0; s.sanitize(); entries.push_back({"factory99","Swing Touch","Performance",s}); }
        { MotionSnapshot s; s.globals={0,85,95,8}; s.outputFeel=3072; s.sanitize(); entries.push_back({"factory100","Human Keys","Performance",s}); }
        categories.setModel(&categoryModel);
        categories.setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff080e14));
        categories.selectRow(0);
        filter.addItem("All",1);filter.addItem("Favorites",2);filter.addItem("User",3);
        filter.setSelectedId(1,juce::dontSendNotification);
        filter.onChange=[this]{refresh();};
        search.onTextChange=[this]{refresh();};
        list.setModel(this); list.setRowHeight(26);
        list.setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff080e14));
        detail.setJustificationType(juce::Justification::topLeft);detail.setInterceptsMouseClicks(false,false);
        detail.setColour(juce::Label::textColourId,juce::Colour(0xffeffcfd));
        loadButton.onClick=[this]{loadSelection();};
        favorite.onClick=[this]{
            if(auto* e=selected())toggleFavorite((int)(e-entries.data()));
        };
        save.onClick=[this]{saveUser();};
        closeButton.onClick=[this]{if(close) close();};
        for(auto* c:std::array<juce::Component*,11>{&categories,&filter,&search,&list,&detail,&loadButton,&favorite,&name,&save,&closeButton,&status})
            addAndMakeVisible(*c);
        setLanguage(true);
    }
    ~MotionPresetBrowser() override {list.setModel(nullptr);categories.setModel(nullptr);}
    void open()
    {
        list.deselectAllRows();
        visible.clear();
        entries.erase(std::remove_if(entries.begin(),entries.end(),[](const Entry& e){return e.user;}),entries.end());
        auto dir=directory();
        for(const auto& file:dir.findChildFiles(juce::File::findFiles,false,"*.motionpreset"))
        {
            auto xml=juce::XmlDocument::parse(file);
            if(!xml||!xml->hasTagName("MotionPreset")) continue;
            Entry e; e.id=file.getFileNameWithoutExtension(); e.name=xml->getStringAttribute("name").substring(0,80);
            if(e.name.isEmpty()) continue;
            e.category="User";e.user=true;
            for(int i=0;i<4;++i)
            {
                e.state.values[i]=xml->getIntAttribute("v"+juce::String(i),PerformanceState::defaults[i]);
                e.state.routes[i]=xml->getIntAttribute("r"+juce::String(i),-1);
                e.state.globals[i]=xml->getIntAttribute("g"+juce::String(i),PerformanceState::globalDefaults[i]);
                e.state.globalRoutes[i]=xml->getIntAttribute("gr"+juce::String(i),-1);
                e.state.maps[i]=xml->getIntAttribute("map"+juce::String(i),PerformanceState::defaultMap);
                e.state.matrix[i]=xml->getIntAttribute("matrix"+juce::String(i),0);
            }
            e.state.channel=xml->getIntAttribute("channel",1);e.state.bypass=xml->getBoolAttribute("bypass");
            e.state.sync.internal=xml->getBoolAttribute("internal",false);e.state.sync.bpm100=xml->getIntAttribute("bpm100",12000);e.state.sync.signature=xml->getIntAttribute("signature",44);e.state.sync.division=xml->getIntAttribute("division",16);
            e.state.arp=MotionArpSettings::decode(xml->getIntAttribute("arp",MotionArpSettings{}.pack()),xml->getIntAttribute("arpDynamics",MotionArpSettings{}.dynamicsPack()));
            e.state.outputFeel=MotionOutputFeelSettings::sanitize(xml->getIntAttribute("outputFeel",0));e.state.arpBank=motionReadArpBank(*xml);e.state.seq=motionReadSeq(*xml);e.state.seqBank=motionReadSeqBank(*xml,e.state.seq);e.state.chord=MotionChordSettings::decode((unsigned)xml->getIntAttribute("chord",0));e.state.chord.humanizeAmount=std::clamp(xml->getIntAttribute("chordHumanizeAmount",8),0,32);e.state.chord.strumGateChoice=std::clamp(xml->getIntAttribute("strumGateChoice",1),0,3);
            e.state.sanitize();entries.push_back(e);
        }
        favorites.clear();
        favorites.addLines(dir.getChildFile("favorites.txt").loadFileAsString());
        status.setText({},juce::dontSendNotification);refresh();if(catalogChanged)catalogChanged();
    }
    void setLanguage(bool fr)
    {
        french=fr;
        categories.repaint();
        const int chosen=juce::jmax(1,filter.getSelectedId());
        filter.clear(juce::dontSendNotification);
        filter.addItem(tr("Tous","All"),1);filter.addItem(tr("Favoris","Favorites"),2);filter.addItem(tr("Utilisateur","User"),3);
        filter.setSelectedId(chosen,juce::dontSendNotification);
        search.setTextToShowWhenEmpty(tr("Rechercher un preset","Search presets"),juce::Colours::grey);
        name.setTextToShowWhenEmpty(tr("Nom du preset","Preset name"),juce::Colours::grey);
        loadButton.setButtonText(tr("CHARGER","LOAD"));save.setButtonText(tr("ENREGISTRER","SAVE"));
        loadButton.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff14545e));
        save.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff202c38));
        closeButton.setButtonText("X");refresh();
    }
    void resized() override
    {
        const bool compact=getHeight()<310;
        auto r=getLocalBounds().reduced(compact?6:10);
        auto top=r.removeFromTop(compact?27:34);closeButton.setBounds(top.removeFromRight(32).reduced(2));
        filter.setBounds(top.removeFromRight(top.getWidth()/5).reduced(2));
        search.setBounds(top.removeFromRight(top.getWidth()*3/4).reduced(2));
        r.removeFromTop(4);
        auto bottom=r.removeFromBottom(compact?27:34);save.setBounds(bottom.removeFromRight(110).reduced(2));
        name.setBounds(bottom.removeFromRight(bottom.getWidth()/2).reduced(2)); status.setBounds(bottom.reduced(2));
        auto left=r.removeFromLeft(r.getWidth()*20/100).reduced(3);
        left.removeFromTop(20);categories.setBounds(left);
        categories.setRowHeight(juce::jlimit(15,38,left.getHeight()/15));
        auto right=r.removeFromRight(r.getWidth()*33/100).reduced(3);
        auto buttons=right.removeFromBottom(compact?26:32);
        favorite.setBounds(buttons.removeFromRight(75).reduced(2));loadButton.setBounds(buttons.reduced(2));
        right.removeFromTop(20);detail.setBounds(right.reduced(5));
        r=r.reduced(3);r.removeFromTop(20);list.setBounds(r);list.setRowHeight(juce::jlimit(22,38,getHeight()/18));
    }
    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colour(0xff101821));g.fillRoundedRectangle(getLocalBounds().toFloat(),6);
        g.setColour(juce::Colour(0xff716345));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),6,1);
        for(auto r:{categories.getBounds(),list.getBounds(),detail.getBounds()}){g.setColour(juce::Colour(0xff34414d));g.drawRoundedRectangle(r.toFloat().expanded(1),4,1);}
        g.setColour(juce::Colour(0xffb7a16e));g.setFont(13.0f);
        g.drawFittedText(tr("PRESETS","PRESET BROWSER"),getLocalBounds().reduced(12).removeFromTop(30).removeFromLeft(getWidth()/5),juce::Justification::centredLeft,1);
        auto labelArea=categories.getBounds().translated(0,-20).withHeight(20);
        g.drawFittedText(tr(u8"CAT\u00c9GORIES","CATEGORIES"),labelArea,juce::Justification::centredLeft,1);
        auto heading=list.getBounds().translated(0,-20).withHeight(20);
        auto num=heading.removeFromLeft(40);g.drawFittedText(juce::String::fromUTF8(u8"N\u00b0"),num,juce::Justification::centred,1);
        auto n=heading.removeFromLeft(heading.getWidth()*62/100);
        g.drawFittedText(tr("NOM","NAME"),n.reduced(6,0),juce::Justification::centredLeft,1);
        g.drawFittedText(tr(u8"CAT\u00c9GORIE","CATEGORY"),heading,juce::Justification::centredLeft,1);
        if(visible.empty())
        {
            // The list paints its own background; the empty-state count is in the heading.
            g.setColour(juce::Colour(0xff81919f));
            g.drawFittedText("0",heading.removeFromRight(18),juce::Justification::centredRight,1);
        }
        auto area=detail.getBounds();
        g.drawFittedText(tr(u8"D\u00c9TAILS DU PRESET","PRESET DETAILS"),area.translated(0,-20).withHeight(20),juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xff080e14));g.fillRoundedRectangle(area.toFloat(),5);
        auto* e=selected();
        if(e)
        {
            const bool small=area.getHeight()<155;
            area=area.reduced(small?3:8);
            g.setColour(juce::Colour(0xffeffcfd));g.setFont(small?13.0f:19.0f);
            g.drawFittedText(e->name,area.removeFromTop(small?15:25),juce::Justification::centredLeft,1);
            g.setColour(juce::Colour(0xffb7a16e));g.setFont(small?10.0f:12.0f);
            g.drawFittedText(categoryLabel(e->category),area.removeFromTop(small?12:17),juce::Justification::centredLeft,1);
            const int rowHeight=juce::jlimit(1,30,area.getHeight()/5);
            for(int i=0;i<4;++i)
            {
                auto row=area.removeFromTop(rowHeight).reduced(0,small?0:2);
                g.setColour(juce::Colour(0xffeffcfd));g.setFont(small?10.0f:11.0f);
                g.drawFittedText("CC "+juce::String(20+i),row.removeFromLeft(40),juce::Justification::centredLeft,1);
                g.drawFittedText(juce::String(e->state.values[i]),row.removeFromRight(27),juce::Justification::centredRight,1);
                auto bar=row.reduced(3,juce::jmax(1,row.getHeight()/4));
                g.setColour(juce::Colour(0xff202c38));g.fillRoundedRectangle(bar.toFloat(),2);
                g.setColour(juce::Colour(0xff32c5d5));g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*e->state.values[i]/127).toFloat(),2);
            }
            g.setColour(juce::Colour(0xffb7a16e));g.drawFittedText("CH "+juce::String(e->state.channel)+(e->state.bypass?" | BYPASS":""),area.removeFromTop(rowHeight),juce::Justification::centredLeft,1);
        }
    }
private:
    juce::String tr(const char* fr,const char* en) const {return juce::String::fromUTF8(french?fr:en);}
    juce::File directory() const
    {
        if(isolatedDirectory!=juce::File())return isolatedDirectory;
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Liberty Music Software").getChildFile("MIDI Motion").getChildFile("Presets");
    }
    bool writeFavorites()
    {
        auto dir=directory();
        return dir.createDirectory().wasOk() && dir.getChildFile("favorites.txt").replaceWithText(favorites.joinIntoString("\n"));
    }
    void saveUser()
    {
        const auto label=name.getText().trim().substring(0,80);
        if(label.isEmpty()||!capture){status.setText(tr("Nom requis","Name required"),juce::dontSendNotification);return;}
        auto dir=directory();auto id=juce::Uuid().toString();
        auto state=capture();state.sanitize();
        juce::XmlElement x("MotionPreset");x.setAttribute("name",label);x.setAttribute("outputFeel",state.outputFeel);x.setAttribute("channel",state.channel);x.setAttribute("bypass",state.bypass);x.setAttribute("internal",state.sync.internal);x.setAttribute("bpm100",state.sync.bpm100);x.setAttribute("signature",state.sync.signature);x.setAttribute("division",state.sync.division);x.setAttribute("arp",state.arp.pack());x.setAttribute("arpDynamics",state.arp.dynamicsPack());motionWriteArpBank(x,state.arpBank);motionWriteSeq(x,state.seq);motionWriteSeqBank(x,state.seqBank);x.setAttribute("chord",(int)state.chord.pack());x.setAttribute("chordHumanizeAmount",state.chord.humanizeAmount);x.setAttribute("strumGateChoice",state.chord.strumGateChoice);
        for(int i=0;i<4;++i){x.setAttribute("v"+juce::String(i),state.values[i]);x.setAttribute("r"+juce::String(i),state.routes[i]);x.setAttribute("g"+juce::String(i),state.globals[i]);x.setAttribute("gr"+juce::String(i),state.globalRoutes[i]);x.setAttribute("map"+juce::String(i),state.maps[i]);x.setAttribute("matrix"+juce::String(i),state.matrix[i]);}
        if(!dir.createDirectory().wasOk()||!dir.getChildFile(id+".motionpreset").replaceWithText(x.toString()))
        {status.setText(tr("Erreur de sauvegarde","Save failed"),juce::dontSendNotification);return;}
        name.clear();open();categories.selectRow(14);filter.setSelectedId(1,juce::dontSendNotification);search.clear();refresh();
        for(int i=0;i<(int)visible.size();++i)if(entries[(size_t)visible[(size_t)i]].id==id){list.selectRow(i);if(saved)saved(visible[(size_t)i]);break;}
        status.setText(tr(u8"Enregistr\u00e9","Saved"),juce::dontSendNotification);
    }
    Entry* selected(){const auto row=list.getSelectedRow();if(row<0||row>=(int)visible.size())return nullptr;const auto i=visible[(size_t)row];return i>=0&&i<(int)entries.size()?&entries[(size_t)i]:nullptr;}
    void refresh()
    {
        auto* before=selected();auto id=before?before->id:juce::String();
        visible.clear();int row=-1;
        const auto c=categories.getSelectedRow();auto f=filter.getSelectedId();
        auto q=search.getText().trim();
        for(int i=0;i<(int)entries.size();++i)
        {
            const auto& e=entries[(size_t)i];
            if(c>0&&c<15&&e.category!=categoryKey(c))continue;
            if(f==2&&!favorites.contains(e.id))continue;
            if(f==3&&!e.user)continue;
            if(q.isNotEmpty()&&!e.name.containsIgnoreCase(q)&&!e.category.containsIgnoreCase(q)&&!categoryLabel(e.category).containsIgnoreCase(q))continue;
            if(e.id==id) row=(int)visible.size();
            visible.push_back(i);
        }
        list.updateContent();list.deselectAllRows();
        if(!visible.empty()) list.selectRow(row<0?0:row);
        updateDetails();list.repaint();categories.repaint();
    }
    int getNumRows() override {return (int)visible.size();}
    void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override
    {
        if(row<0||row>=(int)visible.size())return;
        const auto& e=entries[(size_t)visible[(size_t)row]];
        g.fillAll(juce::Colour(selectedRow?0xff14545e:row%2?0xff101821:0xff080e14));
        if(selectedRow){g.setColour(juce::Colour(0xff32c5d5));g.drawRoundedRectangle(1.0f,1.0f,w-2.0f,h-2.0f,3,1);}
        g.setColour(juce::Colour(favorites.contains(e.id)?0xffb7a16e:0xff81919f));g.setFont(12.0f);
        g.drawFittedText((favorites.contains(e.id)?juce::String::fromUTF8(u8"\u2605 "):"  ")+juce::String(visible[(size_t)row]+1).paddedLeft('0',2),2,0,36,h,juce::Justification::centred,1);
        const int nameWidth=(w-40)*62/100;
        g.setColour(juce::Colour(0xffeffcfd));g.setFont(juce::jlimit(12.0f,16.0f,h*.48f));
        g.drawFittedText(e.name,43,0,nameWidth-4,h,juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xffaebdc9));g.setFont(juce::jlimit(11.0f,14.0f,h*.42f));
        g.drawFittedText(categoryLabel(e.category),40+nameWidth,0,w-45-nameWidth,h,juce::Justification::centredLeft,1);
    }
    juce::String getTooltipForRow(int row) override {return row>=0&&row<(int)visible.size()?entries[(size_t)visible[(size_t)row]].name:juce::String();}
    void selectedRowsChanged(int) override {updateDetails();}
    void listBoxItemDoubleClicked(int,const juce::MouseEvent&) override {loadSelection();}
    void updateDetails()
    {
        auto* e=selected();loadButton.setEnabled(e!=nullptr);favorite.setEnabled(e!=nullptr);
        favorite.setButtonText(e&&favorites.contains(e->id)?tr("Retirer","Remove"):tr("Favori","Favorite"));
        favorite.setToggleState(e&&favorites.contains(e->id),juce::dontSendNotification);
        juce::String v;
        if(e){v=e->name+"\n"+categoryLabel(e->category)+"\n\n"+tr("Macros MIDI","MIDI macros")+"\n";
            for(int i=0;i<4;++i)v+="CC "+juce::String(20+i)+" : "+juce::String(e->state.values[i])+"\n";
            v+="\nCH "+juce::String(e->state.channel);}
        detail.setText({},juce::dontSendNotification);detail.setTooltip(e?e->name:juce::String());repaint();
    }
    void loadSelection(){if(auto* e=selected())if(load)load((int)(e-entries.data()));}
    static const char* categoryKey(int i)
    {
        static constexpr const char* keys[]={"","Init","Arpeggios","Bass Sequences","Chord Progressions","Cinematic","Electronic","Ambient","Techno","House","Hip-Hop","Experimental","Generative","Performance","User"};
        return keys[juce::jlimit(0,14,i)];
    }
    juce::String categoryLabel(const juce::String& key) const
    {
        static constexpr const char* fr[]={"Toutes","Init",u8"Arp\u00e8ges",u8"S\u00e9quences de basse","Progressions d'accords",u8"Cin\u00e9matique",u8"\u00c9lectronique","Ambient","Techno","House","Hip-Hop",u8"Exp\u00e9rimental",u8"G\u00e9n\u00e9ratif","Performance","Utilisateur"};
        for(int i=0;i<15;++i)if(key==categoryKey(i))return tr(fr[i],i==0?"All":categoryKey(i));
        return key;
    }
    struct Categories : juce::ListBoxModel
    {
        MotionPresetBrowser& owner;
        explicit Categories(MotionPresetBrowser& o):owner(o){}
        int getNumRows() override {return 15;}
        void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override
        {
            if(row<0||row>=15)return;
            const auto key=juce::String(categoryKey(row));
            int n=0;for(const auto& e:owner.entries)if(row==0||e.category==key)++n;
            g.fillAll(juce::Colour(selectedRow?0xff14545e:0xff080e14));
            if(selectedRow){g.setColour(juce::Colour(0xff32c5d5));g.fillRect(0,0,2,h);}
            g.setFont(juce::jlimit(10.0f,15.0f,h*.58f));g.setColour(juce::Colour(0xffeffcfd));
            g.drawFittedText(owner.categoryLabel(key),5,0,w-32,h,juce::Justification::centredLeft,1);
            g.setColour(juce::Colour(0xff81919f));
            g.drawFittedText(juce::String(n),w-27,0,22,h,juce::Justification::centredRight,1);
        }
        void selectedRowsChanged(int) override {owner.refresh();}
    };
    juce::File isolatedDirectory;
    bool french=true;
    std::vector<Entry> entries;
    std::vector<int> visible;
    juce::StringArray favorites;
    juce::ComboBox filter;
    Categories categoryModel{*this};
    juce::ListBox categories;
    juce::TextEditor search,name;
    juce::ListBox list;
    juce::Label detail,status;
    juce::TextButton loadButton,favorite,save,closeButton;
};
