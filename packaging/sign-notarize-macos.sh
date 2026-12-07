#!/bin/bash
# Run only on a trusted macOS machine with valid Developer ID identities and a notarytool keychain profile.
set -euo pipefail
: "${APPLE_APPLICATION_IDENTITY:?Developer ID Application identity required}"
: "${APPLE_INSTALLER_IDENTITY:?Developer ID Installer identity required}"
: "${APPLE_NOTARY_PROFILE:?notarytool keychain profile required}"
: "${RELEASE_VERSION:?validated product version required}"
root="$(mktemp -d)"
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/Library/Audio/Plug-Ins/"{VST3,Components} commercial
vst="$root/Library/Audio/Plug-Ins/VST3/Liberty MIDI Motion.vst3"
au="$root/Library/Audio/Plug-Ins/Components/Liberty MIDI Motion.component"
ditto "build/LibertyMidiMotion_artefacts/Release/VST3/Liberty MIDI Motion.vst3" "$vst"
ditto "build/LibertyMidiMotionNativeAU_artefacts/Release/AU/Liberty MIDI Motion.component" "$au"
for bundle in "$vst" "$au"; do
  codesign --force --options runtime --timestamp --sign "$APPLE_APPLICATION_IDENTITY" "$bundle"
  codesign --verify --deep --strict --verbose=2 "$bundle"
done
pkg="commercial/Liberty-MIDI-Motion-macOS-ARM64-${RELEASE_VERSION}.pkg"
pkgbuild --root "$root" --identifier com.libertymusicsoftware.midimotion --version "$RELEASE_VERSION" --install-location / --ownership recommended --sign "$APPLE_INSTALLER_IDENTITY" "$pkg"
xcrun notarytool submit "$pkg" --keychain-profile "$APPLE_NOTARY_PROFILE" --wait --output-format json > commercial/notary-result.json
/usr/bin/plutil -extract status raw -o - commercial/notary-result.json | grep -Fx Accepted
xcrun stapler staple "$pkg"
xcrun stapler validate "$pkg"
pkgutil --check-signature "$pkg"
spctl --assess --type install --verbose=2 "$pkg"
(cd commercial && shasum -a 256 "$(basename "$pkg")" > SHA256SUMS.txt && shasum -a 256 -c SHA256SUMS.txt)
