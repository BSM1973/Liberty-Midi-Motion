#include <juce_audio_utils/juce_audio_utils.h>
#include "MidiFoundation.h"
#include <array>
#include <atomic>
class MotionProcessor final : public juce::AudioProcessor
{
public:
    MotionProcessor() : AudioProcessor(BusesProperties()) {}
    MidiFoundation monitor;
    std::atomic<bool> french{true};
    const juce::String getName() const override { return "Liberty MIDI Motion"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override
    { return l.getMainInputChannelSet().isDisabled() && l.getMainOutputChannelSet().isDisabled(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer& midi) override
    {
        for (const auto metadata : midi)
        {
            auto msg = metadata.getMessage();
            monitor.observe(msg.isNoteOn() ? msg.getNoteNumber() : -1,
                            msg.isNoteOn() ? msg.getVelocity() : 0);
            monitor.forwarded();
        }
        // MIDI remains untouched, including event sample positions and note-offs.
    }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock& b) override
    {
        juce::XmlElement state("MidiMotionState");
        state.setAttribute("language", french.load() ? "fr" : "en");
        copyXmlToBinary(state, b);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto state = getXmlFromBinary(data, size))
            if (state->hasTagName("MidiMotionState"))
                french.store(state->getStringAttribute("language", "fr") != "en");
    }
};
class MotionEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MotionEditor(MotionProcessor& processor) : AudioProcessorEditor(processor), p(processor)
    {
        for (int i=0;i<7;++i)
        {
            auto& b = tabs[(size_t)i];
            b.setButtonText(tabName(i)); b.setClickingTogglesState(true);
            b.setRadioGroupId(100); b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff202c38));
            b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff14545e));
            b.onClick = [this,i]{ active=i; repaint(); }; addAndMakeVisible(b);
        }
        language.addItem(juce::String::fromUTF8(u8"Fran\u00e7ais"), 1);
        language.addItem("English", 2);
        language.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff202c38));
        language.setColour(juce::ComboBox::textColourId, juce::Colour(0xffeffcfd));
        language.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff14545e));
        language.onChange = [this] { p.french.store(language.getSelectedId() != 2); refreshLanguage(); };
        addAndMakeVisible(language);
        refreshLanguage();
        tabs[0].setToggleState(true, juce::dontSendNotification);
        setResizable(true,true); setResizeLimits(850,530,1600,1000);
        setSize(1200,750); startTimerHz(12);
    }
    void resized() override
    {
        auto r=getLocalBounds().reduced(12);
        auto h=r.removeFromTop(65);
        language.setBounds(h.removeFromRight(125).reduced(10,17));
        auto nav=r.removeFromTop(42); const int w=nav.getWidth()/7;
        for(auto& b:tabs) b.setBounds(nav.removeFromLeft(w).reduced(3));
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff0a1017));
        auto r=getLocalBounds().reduced(12);
        auto header=r.removeFromTop(60);
        panel(g,header); g.setColour(juce::Colour(0xffeffcfd)); g.setFont(24.0f);
        g.drawText("LIBERTY MIDI MOTION",header.reduced(15).removeFromLeft(header.getWidth()/2),juce::Justification::centredLeft);
        g.setFont(14.0f);
        auto info = header.reduced(15); info.removeFromRight(125);
        info.removeFromLeft(header.getWidth()/2);
        g.drawFittedText(tr(u8"ENTR\u00c9E / SORTIE MIDI", "MIDI IN / MIDI OUT") + " | v0.1.0",info,juce::Justification::centredRight,1);
        r.removeFromTop(55);
        auto footer=r.removeFromBottom(105); panel(g,footer);
        auto keys=footer.reduced(12).removeFromLeft(footer.getWidth()*2/3);
        const float kw=keys.getWidth()/35.0f;
        for(int i=0;i<35;++i){
            g.setColour(juce::Colour(0xffe0e5e9));
            g.fillRect(juce::Rectangle<float>(keys.getX()+kw*i, (float)keys.getY(),kw-1.0f,(float)keys.getHeight()));
        }
        for(int i=0;i<34;++i) if(i%7!=2 && i%7!=6){
            g.setColour(juce::Colour(0xff101821));
            g.fillRect(juce::Rectangle<float>(keys.getX()+kw*(i+0.7f),(float)keys.getY(),kw*0.55f,keys.getHeight()*0.62f));
        }
        g.setColour(juce::Colour(0xff69e4e8)); g.setFont(14.0f);
        g.drawText("LIBERTY MUSIC SOFTWARE",footer.reduced(12),juce::Justification::centredRight);
        r.removeFromBottom(8); panel(g,r); g.setFont(22.0f);
        g.setColour(juce::Colour(0xffeffcfd)); g.drawText(tabName(active),r.reduced(18).removeFromTop(34),juce::Justification::centredLeft);
        if(active==0){
            auto body=r.reduced(22); body.removeFromTop(48);
            auto display=body.removeFromTop(body.getHeight()*2/3);
            g.setColour(juce::Colour(0xff080e14)); g.fillRoundedRectangle(display.toFloat(),5);
            g.setColour(juce::Colour(0xff202c38));
            for(int i=1;i<32;++i){auto x=display.getX()+display.getWidth()*i/32;g.drawVerticalLine(x,(float)display.getY(),(float)display.getBottom());}
            for(int i=1;i<12;++i){auto y=display.getY()+display.getHeight()*i/12;g.drawHorizontalLine(y,(float)display.getX(),(float)display.getRight());}
            g.setColour(juce::Colour(0xff69e4e8)); g.setFont(16.0f);
            g.drawText(tr(u8"Suivi MIDI - \u00e9diteur piano roll en d\u00e9veloppement", "MIDI monitoring - piano roll editor not yet implemented"),display,juce::Justification::centred);
            g.drawText(tr(u8"ENTR\u00c9E MIDI : ", "MIDI IN: ")+juce::String((juce::int64)p.monitor.inputEvents.load())+tr("     SORTIE MIDI : ", "     MIDI OUT: ")+juce::String((juce::int64)p.monitor.outputEvents.load()),body.removeFromTop(40),juce::Justification::centredLeft);
            g.drawText(tr(u8"DERNI\u00c8RE NOTE : ", "LAST NOTE: ")+juce::String(p.monitor.lastNote.load())+tr(u8"     V\u00c9LOCIT\u00c9 : ", "     VELOCITY: ")+juce::String(p.monitor.lastVelocity.load()),body.removeFromTop(40),juce::Justification::centredLeft);
        } else {
            g.setFont(18.0f); g.drawText(tr(u8"Module en d\u00e9veloppement - transmission MIDI active", "Module under development - MIDI pass-through active"),r.reduced(24),juce::Justification::centred);
        }
    }
private:
    juce::String tr(const char* fr, const char* en) const
    { return juce::String::fromUTF8(p.french.load() ? fr : en); }
    juce::String tabName(int i) const
    {
        static constexpr const char* fr[] = {"ACCUEIL", u8"ARP\u00c9GIATEUR", u8"S\u00c9QUENCEUR", "ACCORDS", "GAMMES", "HUMANISATION", "MODULATION MIDI"};
        static constexpr const char* en[] = {"MAIN","ARPEGGIATOR","STEP SEQUENCER","CHORD ENGINE","SCALE ENGINE","HUMANIZER","MIDI MODULATION"};
        return tr(fr[i], en[i]);
    }
    void refreshLanguage()
    {
        displayedFrench = p.french.load();
        language.setSelectedId(displayedFrench ? 1 : 2, juce::dontSendNotification);
        for (int i=0;i<7;++i) tabs[(size_t)i].setButtonText(tabName(i));
        repaint();
    }
    void timerCallback() override { if (displayedFrench != p.french.load()) refreshLanguage(); repaint(); }
    static void panel(juce::Graphics& g,juce::Rectangle<int> r){
        g.setColour(juce::Colour(0xff101821));g.fillRoundedRectangle(r.toFloat(),6);
        g.setColour(juce::Colour(0xff34414d));g.drawRoundedRectangle(r.toFloat().reduced(0.5f),6,1);
    }
    MotionProcessor& p; int active=0;
    std::array<juce::TextButton,7> tabs;
    juce::ComboBox language;
    bool displayedFrench = true;
};
juce::AudioProcessorEditor* MotionProcessor::createEditor(){ return new MotionEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MotionProcessor();}
