#include "MotionChordPresets.h"
#include <set>
#include <string>
#include <iostream>
int main(){std::set<std::string> names;std::set<unsigned> words;int checks=0;for(auto p:motionChordPresets){if(!names.insert(p.name).second||!words.insert(p.settings.pack()).second||MotionChordSettings::decode(p.settings.pack()).pack()!=p.settings.pack())return 1;for(int key=48;key<72;++key){auto c=motionBuildChord(key,p.settings);if(c.count<3)return 2;++checks;}}std::cout<<names.size()<<" presets, "<<checks<<" playable trigger checks\n";}
