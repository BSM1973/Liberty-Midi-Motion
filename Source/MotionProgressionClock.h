#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
// Stateless musical-grid scheduler: half-open sample blocks, no accumulated drift.
// Origin is a supplied host quarter-note position; duration is quarter notes per chord.
template<class Emit> void motionProgressionBoundaries(int samples,double quarter,double perSample,double origin,double duration,Emit emit)
{
 if(samples<=0||!std::isfinite(quarter)||!std::isfinite(origin)||!std::isfinite(perSample)||!std::isfinite(duration)||perSample<=0||duration<=0)return;
 constexpr double eps=1e-8;
 const double first=(quarter-origin)/duration;
 if(!std::isfinite(first)||std::abs(first)>1e12)return;
 auto index=static_cast<std::int64_t>(std::floor(first))-1;
 // Calculate sample positions from absolute grid rather than block-local phase.
 while(true){
  const double raw=(origin+double(index)*duration-quarter)/perSample;
  if(raw>=samples-eps)break;
  if(raw>=-1.0+eps){const int pos=int(std::ceil(raw-eps));if(pos>=0&&pos<samples)emit(pos,int((index%4+4)%4));}
  ++index;
 }
}
