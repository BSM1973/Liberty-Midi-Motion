#pragma once
#include "MotionSnapshot.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <vector>

class MotionPresetBrowser final : public juce::Component, private juce::ListBoxModel
{
    struct Entry { juce::String id,name,category; MotionSnapshot state; bool user=false; };
public:
    std::function<MotionSnapshot()> capture;
    std::function<void(const MotionSnapshot&)> load;
    std::function<void()> close;
    MotionPresetBrowser()
    {
        entries={{"factory1","Init","Init",{}},{"factory2","Neon Cascade","Arpeggios",{{90,40,75,24}}},
                 {"factory3","Glass Steps","Sequences",{{72,86,42,55}}},
                 {"factory4","Wide Motion","Performance",{{100,56,112,80}}}};
        category.addItem("All",1); category.addItem("Init",2);category.addItem("Arpeggios",3);
        category.addItem("Sequences",4);category.addItem("Performance",5);category.addItem("User",6);
        category.setSelectedId(1,juce::dontSendNotification);
        category.onChange=[this]{refresh();};
        filter.addItem("All",1);filter.addItem("Favorites",2);filter.addItem("User",3);
        filter.setSelectedId(1,juce::dontSendNotification);
        filter.onChange=[this]{refresh();};
        search.onTextChange=[this]{refresh();};
        list.setModel(this); list.setRowHeight(26);
        list.setColour(juce::ListBox::backgroundColourId,juce::Colour(0xff080e14));
        detail.setJustificationType(juce::Justification::topLeft);
        detail.setColour(juce::Label::textColourId,juce::Colour(0xffeffcfd));
        loadButton.onClick=[this]{loadSelection();};
        favorite.onClick=[this]{
            if(auto* e=selected()){
                if(favorites.contains(e->id)) favorites.removeString(e->id); else favorites.add(e->id);
                if(!writeFavorites()) status.setText(tr("Erreur favoris","Favorites write failed"),juce::dontSendNotification);
                refresh();
            }
        };
        save.onClick=[this]{saveUser();};
        closeButton.onClick=[this]{if(close) close();};
        for(auto* c:std::array<juce::Component*,11>{&category,&filter,&search,&list,&detail,&loadButton,&favorite,&name,&save,&closeButton,&status})
            addAndMakeVisible(*c);
        setLanguage(true);
    }
    ~MotionPresetBrowser() override {list.setModel(nullptr);}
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
            }
            e.state.channel=xml->getIntAttribute("channel",1);e.state.bypass=xml->getBoolAttribute("bypass");
            e.state.sanitize();entries.push_back(e);
        }
        favorites.clear();
        favorites.addLines(dir.getChildFile("favorites.txt").loadFileAsString());
        status.setText({},juce::dontSendNotification);refresh();
    }
    void setLanguage(bool fr)
    {
        french=fr;
        category.changeItemText(1,tr(u8"Toutes les cat\u00e9gories","All categories"));
        category.changeItemText(3,tr(u8"Arp\u00e8ges","Arpeggios"));
        category.changeItemText(4,tr(u8"S\u00e9quences","Sequences"));
        category.changeItemText(6,tr("Utilisateur","User"));
        filter.changeItemText(1,tr("Tous","All"));filter.changeItemText(2,tr("Favoris","Favorites"));
        filter.changeItemText(3,tr("Utilisateur","User"));
        search.setTextToShowWhenEmpty(tr("Rechercher un preset","Search presets"),juce::Colours::grey);
        name.setTextToShowWhenEmpty(tr("Nom du preset","Preset name"),juce::Colours::grey);
        loadButton.setButtonText(tr("CHARGER","LOAD"));save.setButtonText(tr("ENREGISTRER","SAVE"));
        closeButton.setButtonText("X");refresh();
    }
    void resized() override
    {
        auto r=getLocalBounds().reduced(10);
        auto top=r.removeFromTop(34);closeButton.setBounds(top.removeFromRight(32).reduced(2));
        filter.setBounds(top.removeFromRight(top.getWidth()/3).reduced(2));
        search.setBounds(top.removeFromRight(top.getWidth()*2/3).reduced(2));
        r.removeFromTop(4);
        auto bottom=r.removeFromBottom(34);save.setBounds(bottom.removeFromRight(110).reduced(2));
        name.setBounds(bottom.removeFromRight(bottom.getWidth()/2).reduced(2)); status.setBounds(bottom.reduced(2));
        auto left=r.removeFromLeft(r.getWidth()*20/100).reduced(3);
        category.setBounds(left.removeFromTop(30));
        auto right=r.removeFromRight(r.getWidth()*33/100).reduced(3);
        auto buttons=right.removeFromBottom(32);
        favorite.setBounds(buttons.removeFromRight(75).reduced(2));loadButton.setBounds(buttons.reduced(2));
        detail.setBounds(right.reduced(5));
        list.setBounds(r.reduced(3));
    }
    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colour(0xff101821));g.fillRoundedRectangle(getLocalBounds().toFloat(),6);
        g.setColour(juce::Colour(0xff34414d));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(.5f),6,1);
        g.setColour(juce::Colour(0xffb7a16e));g.setFont(13.0f);
        g.drawFittedText(tr("PRESETS","PRESET BROWSER"),getLocalBounds().reduced(12).removeFromTop(30).removeFromLeft(getWidth()/5),juce::Justification::centredLeft,1);
    }
private:
    juce::String tr(const char* fr,const char* en) const {return juce::String::fromUTF8(french?fr:en);}
    static juce::File directory()
    {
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
        juce::XmlElement x("MotionPreset");x.setAttribute("name",label);x.setAttribute("channel",state.channel);x.setAttribute("bypass",state.bypass);
        for(int i=0;i<4;++i){x.setAttribute("v"+juce::String(i),state.values[i]);x.setAttribute("r"+juce::String(i),state.routes[i]);}
        if(!dir.createDirectory().wasOk()||!dir.getChildFile(id+".motionpreset").replaceWithText(x.toString()))
        {status.setText(tr("Erreur de sauvegarde","Save failed"),juce::dontSendNotification);return;}
        name.clear();open();category.setSelectedId(6,juce::dontSendNotification);filter.setSelectedId(1,juce::dontSendNotification);search.clear();refresh();
        status.setText(tr(u8"Enregistr\u00e9","Saved"),juce::dontSendNotification);
    }
    Entry* selected(){const auto row=list.getSelectedRow();if(row<0||row>=(int)visible.size())return nullptr;const auto i=visible[(size_t)row];return i>=0&&i<(int)entries.size()?&entries[(size_t)i]:nullptr;}
    void refresh()
    {
        auto* before=selected();auto id=before?before->id:juce::String();
        visible.clear();int row=-1;
        const char* cats[]={"","Init","Arpeggios","Sequences","Performance","User"};
        auto c=category.getSelectedId();auto f=filter.getSelectedId();
        auto q=search.getText().trim();
        for(int i=0;i<(int)entries.size();++i)
        {
            const auto& e=entries[(size_t)i];
            if(c>1&&c<=6&&e.category!=cats[c-1])continue;
            if(f==2&&!favorites.contains(e.id))continue;
            if(f==3&&!e.user)continue;
            if(q.isNotEmpty()&&!e.name.containsIgnoreCase(q)&&!e.category.containsIgnoreCase(q))continue;
            if(e.id==id) row=(int)visible.size();
            visible.push_back(i);
        }
        list.updateContent();list.deselectAllRows();
        if(!visible.empty()) list.selectRow(row<0?0:row);
        updateDetails();list.repaint();
    }
    int getNumRows() override {return (int)visible.size();}
    void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override
    {
        if(row<0||row>=(int)visible.size())return;
        const auto& e=entries[(size_t)visible[(size_t)row]];
        g.fillAll(juce::Colour(selectedRow?0xff14545e:row%2?0xff101821:0xff080e14));
        g.setColour(juce::Colour(0xffeffcfd));g.setFont(13.0f);
        g.drawFittedText((favorites.contains(e.id)?juce::String::fromUTF8(u8"\u2605 "):"  ")+e.name,8,0,w*65/100-8,h,juce::Justification::centredLeft,1);
        g.setColour(juce::Colour(0xff81919f));
        g.drawFittedText(e.category,w*65/100,0,w*35/100-5,h,juce::Justification::centredLeft,1);
    }
    void selectedRowsChanged(int) override {updateDetails();}
    void listBoxItemDoubleClicked(int,const juce::MouseEvent&) override {loadSelection();}
    void updateDetails()
    {
        auto* e=selected();loadButton.setEnabled(e!=nullptr);favorite.setEnabled(e!=nullptr);
        favorite.setButtonText(e&&favorites.contains(e->id)?tr("Retirer","Remove"):tr("Favori","Favorite"));
        juce::String v;
        if(e){v=e->name+"\n"+e->category+"\n\n"+tr("Macros MIDI","MIDI macros")+"\n";
            for(int i=0;i<4;++i)v+="CC "+juce::String(20+i)+" : "+juce::String(e->state.values[i])+"\n";
            v+="\nCH "+juce::String(e->state.channel);}
        detail.setText(v,juce::dontSendNotification);
    }
    void loadSelection(){if(auto* e=selected())if(load)load(e->state);}
    bool french=true;
    std::vector<Entry> entries;
    std::vector<int> visible;
    juce::StringArray favorites;
    juce::ComboBox category,filter;
    juce::TextEditor search,name;
    juce::ListBox list;
    juce::Label detail,status;
    juce::TextButton loadButton,favorite,save,closeButton;
};
