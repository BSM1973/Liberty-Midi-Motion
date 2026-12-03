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
    juce::MidiKeyboardState keys;
    std::atomic<int> channel{1}, pitch{8192}, modulation{0};
    std::atomic<bool> panicRequested{false}, pitchDirty{false}, modDirty{false};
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
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        for (const auto metadata : midi)
        {
            auto msg = metadata.getMessage();
            monitor.observe(msg.isNoteOn() ? msg.getNoteNumber() : -1,
                            msg.isNoteOn() ? msg.getVelocity() : 0);
        }
        const int samples = audio.getNumSamples();
        if (samples > 0)
        {
            keys.processNextMidiBuffer(midi, 0, samples, true);
            const auto ch = channel.load();
            if (pitchDirty.exchange(false))
                midi.addEvent(juce::MidiMessage::pitchWheel(ch, pitch.load()), 0);
            if (modDirty.exchange(false))
                midi.addEvent(juce::MidiMessage::controllerEvent(ch, 1, modulation.load()), 0);
            if (panicRequested.exchange(false))
            {
                for (int c = 1; c <= 16; ++c)
                {
                    midi.addEvent(juce::MidiMessage::allNotesOff(c), samples - 1);
                    midi.addEvent(juce::MidiMessage::allSoundOff(c), samples - 1);
                }
            }
        }
        for (const auto metadata : midi)
        {
            juce::ignoreUnused(metadata);
            monitor.forwarded();
        }
    }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock& b) override
    {
        juce::XmlElement state("MidiMotionState");
        state.setAttribute("language", french.load() ? "fr" : "en");
        state.setAttribute("channel", channel.load());
        copyXmlToBinary(state, b);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto state = getXmlFromBinary(data, size))
            if (state->hasTagName("MidiMotionState"))
            {
                french.store(state->getStringAttribute("language", "fr") != "en");
                channel.store(juce::jlimit(1, 16, state->getIntAttribute("channel", 1)));
                panicRequested.store(true);
            }
    }
};
class MotionEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MotionEditor(MotionProcessor& processor) : AudioProcessorEditor(processor), p(processor), keyboard(processor.keys, juce::MidiKeyboardComponent::horizontalKeyboard)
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
        keyboard.setAvailableRange(36, 96);
        keyboard.setMidiChannel(p.channel.load());
        keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour(0xff32c5d5));
        keyboard.setWantsKeyboardFocus(false);
        addAndMakeVisible(keyboard);
        auto wheel = [this](juce::Slider& slider, double max, double initial)
        {
            slider.setSliderStyle(juce::Slider::LinearVertical);
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange(0, max, 1); slider.setValue(initial, juce::dontSendNotification);
            slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff32c5d5));
            addAndMakeVisible(slider);
        };
        wheel(pitchWheel, 16383, 8192); wheel(modWheel, 127, 0);
        pitchWheel.onValueChange = [this] { p.pitch.store((int)pitchWheel.getValue()); p.pitchDirty.store(true); };
        pitchWheel.onDragEnd = [this] { pitchWheel.setValue(8192); };
        modWheel.onValueChange = [this] { p.modulation.store((int)modWheel.getValue()); p.modDirty.store(true); };
        for (int c=1;c<=16;++c) channelBox.addItem("CH " + juce::String(c),c);
        channelBox.setSelectedId(p.channel.load(),juce::dontSendNotification);
        channelBox.onChange = [this] {
            p.keys.reset(); p.panicRequested.store(true);
            p.channel.store(channelBox.getSelectedId()); keyboard.setMidiChannel(p.channel.load());
        };
        addAndMakeVisible(channelBox);
        panic.setColour(juce::TextButton::buttonColourId,juce::Colour(0xff42252d));
        panic.onClick = [this] { p.keys.reset(); p.panicRequested.store(true); };
        addAndMakeVisible(panic);
        for (auto& m : macros)
        {
            m.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            m.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            m.setEnabled(false); addAndMakeVisible(m);
        }
        learn.setEnabled(false); addAndMakeVisible(learn);
        refreshLanguage();
        tabs[0].setToggleState(true, juce::dontSendNotification);
        setResizable(true,true); setResizeLimits(850,530,1600,1000);
        setSize(1200,750); startTimerHz(12);
    }
    void resized() override
    {
        auto r=getLocalBounds().reduced(12);
        auto h=r.removeFromTop(65);
        language.setBounds(h.removeFromRight(100).reduced(4,17));
        learn.setBounds(h.removeFromRight(100).reduced(4,17));
        auto nav=r.removeFromTop(42); const int w=nav.getWidth()/7;
        for(auto& b:tabs) b.setBounds(nav.removeFromLeft(w).reduced(3));
        auto foot = footerBounds().reduced(9); foot.removeFromBottom(19);
        auto right = foot.removeFromRight(foot.getWidth()*15/100);
        channelBox.setBounds(right.removeFromTop(42).withTrimmedTop(15).reduced(3));
        panic.setBounds(right.reduced(3,5));
        auto macroArea = foot.removeFromRight(foot.getWidth()*23/85);
        macroArea.removeFromTop(16); macroArea.removeFromBottom(16);
        const int mw=macroArea.getWidth()/4;
        for(auto& m:macros) m.setBounds(macroArea.removeFromLeft(mw).reduced(2));
        auto wheels = foot.removeFromLeft(60); wheels.removeFromBottom(17);
        pitchWheel.setBounds(wheels.removeFromLeft(30).reduced(4,1));
        modWheel.setBounds(wheels.reduced(4,1));
        auto keyArea = foot.reduced(5,2);
        keyboard.setBounds(keyArea);
        keyboard.setKeyWidth((float)keyArea.getWidth()/36.0f);
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff0a1017));
        auto r=getLocalBounds().reduced(12);
        auto header=r.removeFromTop(60);
        panel(g,header); g.setColour(juce::Colour(0xffeffcfd)); g.setFont(24.0f);
        g.drawText("LIBERTY MIDI MOTION",header.reduced(15).removeFromLeft(header.getWidth()/2),juce::Justification::centredLeft);
        g.setFont(14.0f);
        auto info = header.reduced(10); info.removeFromRight(200);
        info.removeFromLeft(header.getWidth()/2);
        g.drawFittedText("IN " + juce::String((juce::int64)p.monitor.inputEvents.load()) +
                         "  OUT " + juce::String((juce::int64)p.monitor.outputEvents.load()),info,juce::Justification::centredRight,1);
        r.removeFromTop(55);
        auto footer=r.removeFromBottom(128); panel(g,footer);
        auto foot=footer.reduced(9);
        auto status=foot.removeFromBottom(19);
        g.setColour(juce::Colour(0xff69e4e8)); g.setFont(11.0f);
        g.drawFittedText("IN " + juce::String((juce::int64)p.monitor.inputEvents.load()) +
                         "   OUT " + juce::String((juce::int64)p.monitor.outputEvents.load()),
                         status.removeFromLeft(status.getWidth()/3),juce::Justification::centredLeft,1);
        g.drawFittedText("LIBERTY MUSIC SOFTWARE  |  v0.1.1",status,juce::Justification::centredRight,1);
        auto right = foot.removeFromRight(foot.getWidth()*15/100);
        g.drawFittedText(tr("CANAL MIDI","MIDI CHANNEL"),right.removeFromTop(15),juce::Justification::centred,1);
        auto macroArea=foot.removeFromRight(foot.getWidth()*23/85);
        g.setColour(juce::Colour(0xff81919f));
        g.drawFittedText(tr("MACROS (EN ATTENTE)","MACROS (PENDING)"),macroArea.removeFromTop(16),juce::Justification::centred,1);
        auto macroLabels=macroArea.removeFromBottom(16);
        const char* fr[]={u8"\u00c9NERGIE",u8"DENSIT\u00c9","LARGEUR","MORPH"};
        const char* en[]={"ENERGY","DENSITY","SPREAD","MORPH"};
        const int mw=macroLabels.getWidth()/4;
        for(int i=0;i<4;++i) g.drawFittedText(tr(fr[i],en[i]),macroLabels.removeFromLeft(mw),juce::Justification::centred,1);
        auto wheels=foot.removeFromLeft(60).removeFromBottom(17);
        g.drawFittedText("PITCH",wheels.removeFromLeft(30),juce::Justification::centred,1);
        g.drawFittedText("MOD",wheels,juce::Justification::centred,1);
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
        panic.setButtonText(tr("PANIQUE","PANIC"));
        learn.setButtonText("MIDI LEARN");
        language.setSelectedId(displayedFrench ? 1 : 2, juce::dontSendNotification);
        for (int i=0;i<7;++i) tabs[(size_t)i].setButtonText(tabName(i));
        repaint();
    }
    juce::Rectangle<int> footerBounds() const { return getLocalBounds().reduced(12).removeFromBottom(128); }
    void timerCallback() override
    {
        if (displayedFrench != p.french.load()) refreshLanguage();
        if (channelBox.getSelectedId() != p.channel.load())
        {
            channelBox.setSelectedId(p.channel.load(),juce::dontSendNotification);
            keyboard.setMidiChannel(p.channel.load());
        }
        repaint();
    }
    static void panel(juce::Graphics& g,juce::Rectangle<int> r){
        g.setColour(juce::Colour(0xff101821));g.fillRoundedRectangle(r.toFloat(),6);
        g.setColour(juce::Colour(0xff34414d));g.drawRoundedRectangle(r.toFloat().reduced(0.5f),6,1);
    }
    MotionProcessor& p; int active=0;
    std::array<juce::TextButton,7> tabs;
    juce::MidiKeyboardComponent keyboard;
    juce::Slider pitchWheel, modWheel;
    juce::ComboBox channelBox, language;
    juce::TextButton panic, learn;
    std::array<juce::Slider,4> macros;
    bool displayedFrench = true;
};
juce::AudioProcessorEditor* MotionProcessor::createEditor(){ return new MotionEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MotionProcessor();}
