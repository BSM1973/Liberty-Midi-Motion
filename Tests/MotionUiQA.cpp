#include "../Source/Plugin.cpp"
#include <iostream>
int main(int argc,char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc!=2)return 1;
    auto dir=juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[1]));
    if(!dir.createDirectory().wasOk())return 2;
    MotionProcessor processor;
    MotionEditor editor(processor);
    const int widths[]={900,1200,1500,1800,1280,850};
    const int heights[]={562,750,937,1125,720,530};
    const char* labels[]={"75","100","125","150","13inch-model","minimum"};
    int total=0;
    for(int i=0;i<6;++i)for(bool fr:{true,false})for(bool lib:{false,true})
    {
        juce::String report;
        const auto name=juce::String(labels[i])+"-"+(fr?"fr":"en")+"-"+(lib?"presets":"main");
        if(!editor.qualifyUI(widths[i],heights[i],fr,lib,report))
        {std::cerr<<name.toStdString()<<": "<<report.toStdString();return 3;}
        auto image=editor.createComponentSnapshot(editor.getLocalBounds());
        juce::FileOutputStream stream(dir.getChildFile(name+".png"));
        if(!stream.openedOk())return 4;
        juce::PNGImageFormat png;
        if(!png.writeImageToStream(image,stream))return 5;
        ++total;
    }
    std::cout<<"Native child geometry checks and PNG captures: "<<total<<"\n";
    return total==24?0:6;
}
