#pragma once
#include <array>
#include <cstdint>
// Two independent groups of three routes. Encode six assignable parameters;
// validation rejects reserved CCs and resolves duplicate assignments last-wins.
using MotionLearnRoutes=std::array<int,6>;
inline MotionLearnRoutes motionSanitizeLearnRoutes(MotionLearnRoutes a) noexcept {
 for(int i=0;i<6;++i){if(a[i]<0||a[i]>=2048||a[i]%128>=120){a[i]=-1;continue;}for(int j=0;j<i;++j)if(a[j]==a[i])a[j]=-1;}return a;
}
inline std::array<std::uint64_t,2> motionPackLearnRoutes(MotionLearnRoutes a) noexcept{
 a=motionSanitizeLearnRoutes(a);std::array<std::uint64_t,2> result{};
 for(int i=0;i<6;++i)result[i/3]|=std::uint64_t(a[i]+1)<<(12*(i%3));return result;
}
inline MotionLearnRoutes motionUnpackLearnRoutes(std::array<std::uint64_t,2> a) noexcept{
 MotionLearnRoutes result{};for(int i=0;i<6;++i)result[i]=int((a[i/3]>>(12*(i%3)))&4095)-1;return motionSanitizeLearnRoutes(result);
}
