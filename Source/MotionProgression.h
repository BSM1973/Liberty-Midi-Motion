#pragma once
#include "MotionChordEngine.h"
struct MotionProgression {std::array<int,4> degree;};
inline constexpr std::array<MotionProgression,8> motionProgressions{{{{0,4,5,3}},{{0,5,3,4}},{{1,4,0,0}},{{0,3,4,0}},{{5,3,0,4}},{{0,3,5,4}},{{0,1,3,4}},{{5,1,4,0}}}};
inline MotionChordNotes motionProgressionChord(int root,bool minor,int pattern,int step) noexcept {
 constexpr int major[]{0,2,4,5,7,9,11}, naturalMinor[]{0,2,3,5,7,8,10};
 constexpr int majorTypes[]{0,1,1,0,0,1,2}, minorTypes[]{1,2,0,1,1,0,0};
 int d=motionProgressions[std::clamp(pattern,0,7)].degree[std::clamp(step,0,3)];
 return motionBuildChord(std::clamp(root,12,100)+(minor?naturalMinor[d]:major[d]),{true,minor?minorTypes[d]:majorTypes[d],0,0});
}
