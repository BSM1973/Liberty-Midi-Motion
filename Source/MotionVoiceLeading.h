#pragma once
#include "MotionChordEngine.h"
#include <cstdlib>
inline int motionVoiceCost(MotionChordNotes a,MotionChordNotes b) noexcept {
 int n=std::min(a.count,b.count),cost=24*std::abs(a.count-b.count);
 for(int i=0;i<n;++i)cost+=std::abs(a.notes[i]-b.notes[i]);return cost;
}
inline MotionChordNotes motionVoiceLead(MotionChordNotes previous,int root,MotionChordSettings s) noexcept {
 auto best=motionBuildChord(root,s);if(previous.count<=0||best.count<=0)return best;
 auto target=best;int cost=motionVoiceCost(previous,best);
 for(int i=0;i<5;++i)for(int v=0;v<6;++v){
 auto candidate=s;candidate.inversion=i;candidate.voicing=v;auto chord=motionBuildChord(root,candidate);
 if(chord.count!=target.count)continue;
 std::array<int,12> x{},y{};for(int j=0;j<chord.count;++j){++x[chord.notes[j]%12];++y[target.notes[j]%12];}
 if(x!=y)continue;int c=motionVoiceCost(previous,chord);if(c<cost){best=chord;cost=c;}
 }return best;
}
