#include "MotionChordEngine.h"
#include <iostream>
int main(){
 int cases=0;
 for(int root=36;root<=72;++root)for(int t=0;t<16;++t)for(int inv=0;inv<5;++inv)for(int voice=0;voice<6;++voice){
 MotionChordSettings s{true,t,inv,voice};if(MotionChordSettings::decode(s.pack()).voicing!=voice)return 1;
 auto a=motionBuildChord(root,s),b=motionBuildChord(root,{true,t,inv,0});std::array<int,12> x{},y{};
 for(int i=0;i<a.count;++i)++x[a.notes[i]%12];for(int i=0;i<b.count;++i)++y[b.notes[i]%12];
 if(x!=y||a.count!=b.count)return 2;
 if(voice>=3){auto expected=b.notes;const int n=b.count;if(voice==3)expected[n-3]-=12;if(voice==4){expected[0]-=12;expected[n-1]+=12;}if(voice==5)expected[0]-=12;std::sort(expected.begin(),expected.begin()+n);for(int i=0;i<n;++i)if(a.notes[i]!=expected[i])return 3;}
 ++cases;
 }
 for(unsigned i=0;i<1u<<19;++i){auto s=MotionChordSettings::decode(i);if(s.voicing>2)return 4;}
 std::cout<<cases<<" advanced voicing cases and 524288 legacy words\n";
}
