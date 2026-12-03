#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
inline bool motionCheckChildren(const juce::Component& parent, juce::String& report)
{
    const auto area=parent.getLocalBounds();
    for(int i=0;i<parent.getNumChildComponents();++i)
    {
        const auto* a=parent.getChildComponent(i);
        if(!a->isVisible()) continue;
        const auto r=a->getBounds();
        if(r.isEmpty()||!area.contains(r))
        {report+="Out of bounds: "+juce::String(i)+" "+r.toString()+"\n";return false;}
        for(int j=0;j<i;++j)
        {
            const auto* other=parent.getChildComponent(j);
            if(other->isVisible() && r.intersects(other->getBounds()))
            {report+="Overlap: "+juce::String(i)+"/"+juce::String(j)+"\n";return false;}
        }
    }
    return true;
}

inline juce::Font motionButtonFont(const juce::TextButton& button)
{
    return juce::Font(juce::jlimit(10.0f,15.0f,button.getHeight()*.42f),juce::Font::bold);
}
inline bool motionCheckButtonText(const juce::Component& parent,juce::String& report)
{
    for(int i=0;i<parent.getNumChildComponents();++i)
    {
        const auto* c=parent.getChildComponent(i);
        if(!c->isVisible())continue;
        if(const auto* button=dynamic_cast<const juce::TextButton*>(c))
        {
            auto f=motionButtonFont(*button);
            f.setHeight(10.0f);
            if(button->getButtonText().containsChar(0xfffd)||f.getStringWidthFloat(button->getButtonText())>button->getWidth()-6)
            {report+="Button text does not fit at 10 px: "+button->getButtonText()+"\n";return false;}
        }
    }
    return true;
}

inline juce::Font motionComboFont(const juce::ComboBox& box)
{
    return juce::Font(juce::jlimit(10.0f,14.0f,box.getHeight()*.50f));
}
inline bool motionCheckComboText(const juce::ComboBox& box,juce::String& report)
{
    auto font=motionComboFont(box);font.setHeight(10.0f);
    if(box.getText().containsChar(0xfffd)||font.getStringWidthFloat(box.getText())>box.getWidth()-22)
    {report+="Combo text does not fit at 10 px: "+box.getText()+"\n";return false;}
    return true;
}

inline bool motionCheckComboOptions(const juce::ComboBox& box,juce::String& report,int limit=-1)
{
    auto font=motionComboFont(box);font.setHeight(10.0f);
    const int count=limit<0?box.getNumItems():juce::jmin(limit,box.getNumItems());
    for(int i=0;i<count;++i)
    {
        const auto text=box.getItemText(i);
        if(text.isEmpty()||text.containsChar(0xfffd)||font.getStringWidthFloat(text)>box.getWidth()-22)
        {report+="Selector option does not fit: "+text+"\n";return false;}
    }
    return true;
}
