#include "MotionHumanize.h"
#include <iostream>
int main(){unsigned cases=0;bool varied=false;
for(unsigned seed=0;seed<32;++seed)for(unsigned i=0;i<128;++i)for(int v:{0,1,64,127,128})for(int t:{0,1,128,1000000})for(int a:{0,1,64,126}){
 auto x=motionHumanize(seed,i,v,t,a),y=motionHumanize(seed,i,v,t,a);
 if(x.offset!=y.offset||x.velocity!=y.velocity||x.offset < -t||x.offset>t||x.velocity<1||x.velocity>127)return 1;
 if(a==0&&x.velocity!=std::clamp(v,1,127))return 2;
 if(t==0&&x.offset!=0)return 3;
 if(t&&x.offset!=0)varied=true;++cases;
}if(!varied)return 4;std::cout<<cases<<" deterministic humanization cases\n";return 0;}
