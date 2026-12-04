#pragma once
#include "MotionChordEngine.h"
struct MotionChordPreset {const char* name;MotionChordSettings settings;};
inline constexpr std::array<MotionChordPreset,24> motionChordPresets{{
 {"Major Triad",{true,0,0,0}},{"Minor Triad",{true,1,0,0}},{"Diminished",{true,2,0,0}},{"Augmented",{true,3,0,0}},
 {"Suspended 2",{true,4,0,0}},{"Suspended 4",{true,5,0,0}},{"Dominant 7",{true,6,0,0}},{"Major 7",{true,7,0,0}},
 {"Minor 7",{true,8,0,0}},{"Half Diminished",{true,9,0,0}},{"Diminished 7",{true,10,0,0}},{"Major 6",{true,11,0,0}},
 {"Minor 6",{true,12,0,0}},{"Dominant 9",{true,13,0,0}},{"Major 9",{true,14,0,0}},{"Minor 9",{true,15,0,0}},
 {"Pop Progression",{true,0,0,0,1,0,false}},{"Minor Pop",{true,0,0,0,1,9,true}},
 {"Diatonic Jazz",{true,0,1,1,3,2,false}},{"Open Cadence",{true,0,0,2,4,5,false}},
 {"Minor Ballad",{true,0,1,0,5,4,true}},{"Soul Progression",{true,0,1,1,6,7,false}},
 {"Open Folk",{true,0,0,2,7,0,false}},{"Minor Cadence",{true,0,0,0,8,2,true}}
}};
