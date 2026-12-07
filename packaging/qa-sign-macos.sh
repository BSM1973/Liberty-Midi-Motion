set -euo pipefail
for bundle in "build/LibertyMidiMotion_artefacts/Release/VST3/Liberty MIDI Motion.vst3" "build/LibertyMidiMotionNativeAU_artefacts/Release/AU/Liberty MIDI Motion.component"; do
  test -d "$bundle"
  /usr/bin/codesign --force --deep --sign - "$bundle"
  /usr/bin/codesign --verify --deep --strict "$bundle"
done
