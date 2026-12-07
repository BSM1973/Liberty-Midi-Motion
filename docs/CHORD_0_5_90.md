# Release archive qualification
Build v0.5.86, run full native regressions, verify macOS ad-hoc signatures and Windows extracted binary hashes, produce SHA256 manifests, load the actual extracted VST3 bundle in the native host QA. Avoid duplicate benchmark invocations and allow 90 minutes per platform. This is a QA archive, not a notarized build or installer.
