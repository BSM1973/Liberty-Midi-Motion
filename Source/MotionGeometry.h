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
