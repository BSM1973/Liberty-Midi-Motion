#include "MotionProgression.h"
#include <iostream>
int main(){int cases=0;for(int root=12;root<=100;++root)for(bool minor:{false,true})for(int p=0;p<8;++p)for(int s=0;s<4;++s){auto c=motionProgressionChord(root,minor,p,s);if(c.count!=3)return 1;for(int i=0;i<3;++i){int pitch=(c.notes[i]-root)%12;unsigned mask=minor?0x5ad:0xab5;if(!(mask&(1u<<pitch)))return 2;}++cases;}std::cout<<cases<<" diatonic chords\n";}
