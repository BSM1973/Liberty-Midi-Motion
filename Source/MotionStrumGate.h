#pragma once
#include <algorithm>
#include <cmath>
inline int motionStrumGateMs(int choice) noexcept{constexpr int ms[]={90,180,360,720};return ms[std::clamp(choice,0,3)];}
inline int motionStrumGateSamples(int choice,double rate) noexcept {if(!std::isfinite(rate)||rate<1)rate=44100;return std::max(1,int(std::lround(std::min(rate,768000.0)*motionStrumGateMs(choice)/1000.0)));}
