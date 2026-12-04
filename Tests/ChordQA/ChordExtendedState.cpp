#include "MotionChordEngine.h"
#include <iostream>
int main(){int cases=0;for(unsigned x=0;x<(1u<<19);++x){auto s=MotionChordSettings::decode(x);if(s.progression>8||s.tonic>11||s.inversion>4||s.voicing>2)return 1;if(MotionChordSettings::decode(s.pack()).pack()!=s.pack())return 2;if(x<1024&&(s.progression||s.tonic||s.minor))return 3;++cases;}std::cout<<cases<<" encoded states checked\n";}
