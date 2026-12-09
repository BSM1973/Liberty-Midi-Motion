#!/bin/bash
set -euo pipefail
: "${RELEASE_VERSION:?Validated binary version required}"
: "${APPLE_APPLICATION_IDENTITY:?Developer ID Application required}"
: "${APPLE_INSTALLER_IDENTITY:?Developer ID Installer required}"
: "${APPLE_NOTARY_PROFILE:?Notary profile required}"
[[ $# == 2 ]] || { echo "Usage: bash $0 VST3.zip AU.zip" >&2; exit 2; }
vstzip="$1"
auzip="$2"
vstdir="build/LibertyMidiMotion_artefacts/Release/VST3"
audir="build/LibertyMidiMotionNativeAU_artefacts/Release/AU"
[[ ! -e "$vstdir" && ! -e "$audir" ]] || { echo "Clean packaging checkout required" >&2; exit 1; }
mkdir -p "$vstdir" "$audir"
ditto -x -k "$vstzip" "$vstdir"
ditto -x -k "$auzip" "$audir"
for bundle in "$vstdir/Liberty MIDI Motion.vst3" "$audir/Liberty MIDI Motion.component"; do
  test -d "$bundle"
  version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle/Contents/Info.plist")
  [[ "$version" == "$RELEASE_VERSION" ]] || { echo "Version mismatch: $version" >&2; exit 1; }
  codesign --verify --deep --strict "$bundle"
done
bash packaging/sign-notarize-macos.sh
