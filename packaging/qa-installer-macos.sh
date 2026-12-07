set -euo pipefail
mkdir -p installers pkg-root/Library/Audio/Plug-Ins/{VST3,Components}
ditto "build/LibertyMidiMotion_artefacts/Release/VST3/Liberty MIDI Motion.vst3" "pkg-root/Library/Audio/Plug-Ins/VST3/Liberty MIDI Motion.vst3"
ditto "build/LibertyMidiMotionNativeAU_artefacts/Release/AU/Liberty MIDI Motion.component" "pkg-root/Library/Audio/Plug-Ins/Components/Liberty MIDI Motion.component"
pkgbuild --root pkg-root --identifier com.libertymusicsoftware.midimotion --version 0.5.102 --install-location / --ownership recommended installers/Liberty-MIDI-Motion-macOS-ARM64-v0.5.102-QA.pkg
(cd installers && shasum -a 256 *.pkg > SHA256SUMS.txt && shasum -a 256 -c SHA256SUMS.txt)
clang++ -std=c++17 -arch arm64 -mmacosx-version-min=13.0 Tests/MotionNativeAUHostQA.cpp -framework AudioToolbox -framework AudioUnit -framework CoreFoundation -framework CoreMIDI -o build/MotionNativeAUHostQA
set -euo pipefail
au="/Library/Audio/Plug-Ins/Components/Liberty MIDI Motion.component"
vst="/Library/Audio/Plug-Ins/VST3/Liberty MIDI Motion.vst3"
sudo rm -rf "$au" "$vst"
sudo installer -pkg installers/Liberty-MIDI-Motion-macOS-ARM64-v0.5.102-QA.pkg -target /
pkgutil --pkg-info com.libertymusicsoftware.midimotion
test "$(pkgutil --pkg-info com.libertymusicsoftware.midimotion | awk '/^version:/{print $2}')" = "0.5.102"
for bundle in "$au" "$vst"; do
  test -d "$bundle"
  test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle/Contents/Info.plist")" = "0.5.102"
  executable=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$bundle/Contents/Info.plist")
  test "$(/usr/bin/lipo -archs "$bundle/Contents/MacOS/$executable")" = "arm64"
done
cmp "build/LibertyMidiMotionNativeAU_artefacts/Release/AU/Liberty MIDI Motion.component/Contents/MacOS/Liberty MIDI Motion" "$au/Contents/MacOS/Liberty MIDI Motion"
cmp "build/LibertyMidiMotion_artefacts/Release/VST3/Liberty MIDI Motion.vst3/Contents/MacOS/Liberty MIDI Motion" "$vst/Contents/MacOS/Liberty MIDI Motion"
codesign --verify --deep --strict "$au"
codesign --verify --deep --strict "$vst"
"$(cat build/archive-host-Release.txt)" "$vst"
killall AudioComponentRegistrar 2>/dev/null || true
for attempt in {1..12}; do
  if auval -v aumi Lmmo Lbms > build/motion-ui-qa/au-installed-pkg.txt 2>&1 && grep -F 'AU VALIDATION SUCCEEDED' build/motion-ui-qa/au-installed-pkg.txt; then
    build/MotionNativeAUHostQA | tee build/motion-ui-qa/au-installed-native-host.txt
    (cd installers && shasum -a 256 -c SHA256SUMS.txt)
    exit 0
  fi
  sleep 5
done
cat build/motion-ui-qa/au-installed-pkg.txt
exit 1
