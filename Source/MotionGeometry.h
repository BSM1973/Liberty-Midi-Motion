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

inline bool motionHasVisibleContent(const juce::Image& image)
{
    if(!image.isValid()||image.getWidth()<8||image.getHeight()<8)return false;
    const auto background=image.getPixelAt(0,0);
    int opaque=0,different=0;
    for(int y=0;y<image.getHeight();y+=2)
        for(int x=0;x<image.getWidth();x+=2)
        {
            const auto c=image.getPixelAt(x,y);
            if(c.getAlpha()>=250)
            {
                ++opaque;
                if(std::abs((int)c.getRed()-(int)background.getRed())+
                   std::abs((int)c.getGreen()-(int)background.getGreen())+
                   std::abs((int)c.getBlue()-(int)background.getBlue())>30)++different;
            }
        }
    return opaque>=image.getWidth()*image.getHeight()/8&&different>=16;
}
inline bool motionMenuHasText(const juce::Image& image,int rows)
{
    if(!motionHasVisibleContent(image)||rows<=0||image.getHeight()<rows*30+8)return false;
    for(int row=0;row<rows;++row)
    {
        int light=0;
        for(int y=4+row*30+4;y<4+(row+1)*30-4;++y)
            for(int x=20;x<image.getWidth()-12;++x)
            {
                const auto c=image.getPixelAt(x,y);
                if(c.getAlpha()>=250&&c.getRed()>90&&c.getGreen()>90&&c.getBlue()>90)++light;
            }
        if(light<12)return false;
    }
    return true;
}
