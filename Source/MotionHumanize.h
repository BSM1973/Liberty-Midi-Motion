#pragma once
#include <algorithm>
#include <cstdint>
struct MotionHumanizeResult { int offset=0,velocity=1; };
inline std::uint32_t motionHumanizeHash(std::uint32_t x) noexcept {x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
inline MotionHumanizeResult motionHumanize(std::uint32_t seed,std::uint32_t index,int velocity,int timeRange,int velocityRange) noexcept {
 timeRange=std::clamp(timeRange,0,1000000);velocityRange=std::clamp(velocityRange,0,126);
 auto x=motionHumanizeHash(seed^motionHumanizeHash(index));
 auto y=motionHumanizeHash(x^0x9e3779b9u);
 return {int(x%unsigned(2*timeRange+1))-timeRange,std::clamp(std::clamp(velocity,1,127)+int(y%unsigned(2*velocityRange+1))-velocityRange,1,127)};
}
