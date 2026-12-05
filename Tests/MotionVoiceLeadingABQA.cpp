#include "MotionChordEngine.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <algorithm>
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
struct Case{MotionChordNotes prev;int root;MotionChordSettings s;};
int main(){
 using Clock=std::chrono::steady_clock;
 std::vector<Case> cases;
 for(int type=0;type<16;++type)for(int root=36;root<=84;++root)for(int delta:{-7,-1,0,1,7}){MotionChordSettings s{true,type,1,1};cases.push_back({motionBuildChord(root+delta,s),root,s});}
 for(auto c:cases){auto a=referenceVoiceLead(c.prev,c.root,c.s),b=motionVoiceLead(c.prev,c.root,c.s);if(a.count!=b.count||a.notes!=b.notes)return 1;}
 std::vector<long long> baseline,optimized;volatile unsigned long long sink=0;
 auto run=[&](bool opt){unsigned long long checksum=0;auto begin=Clock::now();for(int rep=0;rep<12;++rep)for(const auto& c:cases){auto r=opt?motionVoiceLead(c.prev,c.root,c.s):referenceVoiceLead(c.prev,c.root,c.s);for(int i=0;i<r.count;++i)checksum+=unsigned(r.notes[i]+1);}auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();sink=checksum;return std::make_pair(ns,checksum);};
 run(false);run(true);
 for(int i=0;i<9;++i){auto a=run(i%2!=0),b=run(i%2==0);if(a.second!=b.second||!a.second)return 2;if(i%2){optimized.push_back(a.first);baseline.push_back(b.first);}else{baseline.push_back(a.first);optimized.push_back(b.first);}}
 std::sort(baseline.begin(),baseline.end());std::sort(optimized.begin(),optimized.end());std::cout<<"cases_per_round,reference_median_ns,optimized_median_ns,ratio\n"<<cases.size()*12<<","<<baseline[4]<<","<<optimized[4]<<","<<double(baseline[4])/double(std::max(1LL,optimized[4]))<<"\n";return sink?0:3;}
