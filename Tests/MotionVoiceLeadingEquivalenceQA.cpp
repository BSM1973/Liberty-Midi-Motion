#include "MotionChordEngine.h"
#include <iostream>
inline MotionChordNotes referenceVoiceLead(MotionChordNotes previous,int root,MotionChordSettings s) noexcept {
 auto best=motionBuildChord(root,s);if(previous.count<=0||best.count<=0)return best;
 auto target=best;int cost=motionVoiceCost(previous,best);
 for(int i=0;i<5;++i)for(int v=0;v<6;++v){
 auto candidate=s;candidate.inversion=i;candidate.voicing=v;auto chord=motionBuildChord(root,candidate);
 if(chord.count!=target.count)continue;
 std::array<int,12> x{},y{};for(int j=0;j<chord.count;++j){++x[chord.notes[j]%12];++y[target.notes[j]%12];}
 if(x!=y)continue;int c=motionVoiceCost(previous,chord);if(c<cost){best=chord;cost=c;}
 }return best;
}
int main(){unsigned cases=0;
 for(int type=0;type<16;++type)for(int inversion=0;inversion<5;++inversion)for(int voice=0;voice<6;++voice)for(int root=0;root<128;root+=3)for(int delta:{-12,-1,0,1,7,12}){
 MotionChordSettings s{true,type,inversion,voice};auto prev=motionBuildChord(std::clamp(root+delta,0,127),s);auto a=referenceVoiceLead(prev,root,s);auto b=motionVoiceLead(prev,root,s);
 if(a.notes!=b.notes||a.count!=b.count)return 1;++cases;
 }
 for(int prog=1;prog<=8;++prog)for(int tonic=0;tonic<12;++tonic)for(bool minor:{false,true})for(int root=0;root<128;root+=7){
 MotionChordSettings s{true,0,1,2,prog,tonic,minor};auto prev=motionBuildChord(std::max(0,root-5),s);auto a=referenceVoiceLead(prev,root,s);auto b=motionVoiceLead(prev,root,s);if(a.notes!=b.notes||a.count!=b.count)return 2;++cases;}
 std::cout<<cases<<" bit-identical reference comparisons\n";return 0;}
