#include "MotionChordEngine.h"
#include <iostream>
int main(){
 int expected[16][5]={{0,4,7},{0,3,7},{0,3,6},{0,4,8},{0,2,7},{0,5,7},{0,4,7,10},{0,4,7,11},{0,3,7,10},{0,3,6,10},{0,3,6,9},{0,4,7,9},{0,3,7,9},{0,4,7,10,14},{0,4,7,11,14},{0,3,7,10,14}};
 int cases=0;
 for(int root=12;root<=84;++root)for(int t=0;t<16;++t)for(int i=0;i<5;++i)for(int v=0;v<3;++v){
  auto c=motionBuildChord(root,{true,t,i,v});int n=t<6?3:t<13?4:5;
  if(c.count!=n)return 1;
  std::array<int,12> actual{},ref{};
  for(int j=0;j<n;++j){++actual[(c.notes[j]-root+120)%12];++ref[expected[t][j]%12];}
  if(actual!=ref)return 2;
  if(i==0&&v==0)for(int j=0;j<n;++j)if(c.notes[j]!=root+expected[t][j])return 3;
  ++cases;
 }
 std::cout<<"Chord interval and pitch class cases "<<cases<<std::endl;
}
