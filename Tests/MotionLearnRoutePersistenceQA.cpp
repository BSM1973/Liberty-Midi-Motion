#include "MotionLearnRoutePersistence.h"
#include <iostream>
#include <algorithm>
int main(){unsigned cases=0;for(int p=0;p<6;++p)for(int route=0;route<2048;++route)for(int other=0;other<6;++other){MotionLearnRoutes r;r.fill(-1);r[p]=route;r[other]=route;auto expected=motionSanitizeLearnRoutes(r);if(motionUnpackLearnRoutes(motionPackLearnRoutes(r))!=expected)return 1;if(route%128>=120){for(int n:expected)if(n!=-1)return 2;}else if(expected[std::max(p,other)]!=route)return 3;++cases;}if(motionUnpackLearnRoutes({0,0})!=MotionLearnRoutes{-1,-1,-1,-1,-1,-1})return 4;std::cout<<cases<<" route roundtrip cases\n";}
