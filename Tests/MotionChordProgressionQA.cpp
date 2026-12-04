#include "MotionChordEngine.h"
#include <iostream>
int main(){
 int cases=0;
 constexpr int major[]{0,2,4,5,7,9,11},minor[]{0,2,3,5,7,8,10};
 for(int key=0;key<12;++key)for(bool m:{false,true})for(int pr=1;pr<=8;++pr)for(int step=0;step<4;++step)for(int inv=0;inv<3;++inv){
 MotionChordSettings s{true,0,inv,0,pr,key,m};if(MotionChordSettings::decode(s.pack()).pack()!=s.pack())return 1;
 auto c=motionBuildChord(48+step,s);if(c.count!=3)return 2;
 const int degree=motionProgressionDegrees[pr-1][step];std::array<bool,12> expected{},actual{};
 for(int j:{0,2,4})expected[(key+(m?minor[(degree+j)%7]:major[(degree+j)%7]))%12]=true;
 for(int i=0;i<c.count;++i)actual[c.notes[i]%12]=true;
 if(expected!=actual)return 3;++cases;
 }
 std::cout<<cases<<" progression voicings validated\n";
}
