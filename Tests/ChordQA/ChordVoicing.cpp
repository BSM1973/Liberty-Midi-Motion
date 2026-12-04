#include "MotionChordEngine.h"
#include <iostream>
int main(){int cases=0;for(int root=24;root<=84;++root)for(int t=0;t<16;++t)for(int i=0;i<5;++i){auto ref=motionBuildChord(root,{true,t,i,0});for(int v=1;v<3;++v){auto c=motionBuildChord(root,{true,t,i,v});std::array<int,12>a{},b{};for(int j=0;j<c.count;++j)++a[c.notes[j]%12];for(int j=0;j<ref.count;++j)++b[ref.notes[j]%12];if(a!=b||c.count!=ref.count)return 1;++cases;}}std::cout<<cases<<" voicing pitch class checks\n";}
