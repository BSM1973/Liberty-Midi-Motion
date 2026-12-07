$ErrorActionPreference = 'Stop'
$iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
if (!(Test-Path $iscc)) {
  choco install innosetup -y --no-progress
  if ($LASTEXITCODE -ne 0) { throw 'Inno Setup installation failed' }
}
& $iscc packaging/windows.iss
if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed' }
$exe = 'installers/Liberty-MIDI-Motion-Windows-x64-v0.5.102-QA.exe'
if (!(Test-Path $exe)) { throw 'EXE missing' }
$hash = (Get-FileHash $exe -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  Liberty-MIDI-Motion-Windows-x64-v0.5.102-QA.exe" | Set-Content -Encoding ascii installers/SHA256SUMS.txt
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path 'installers/Liberty-MIDI-Motion-Windows-x64-v0.5.102-QA.exe').Path
$p = Start-Process -FilePath $exe -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Install failed: $($p.ExitCode)" }
$bundle = Join-Path $env:CommonProgramFiles 'VST3\Liberty MIDI Motion.vst3'
$relative = 'Contents\x86_64-win\Liberty MIDI Motion.vst3'
$original = Join-Path 'build/LibertyMidiMotion_artefacts/Release/VST3/Liberty MIDI Motion.vst3' $relative
if ((Get-FileHash $original).Hash -ne (Get-FileHash (Join-Path $bundle $relative)).Hash) { throw 'Installed binary differs' }
$version = (Get-Item (Join-Path $bundle $relative)).VersionInfo.ProductVersion
if ($version -notmatch '^0\.5\.102(\.0)?$') { throw "Unexpected installed plugin product version: $version" }
$hostExe = (Get-Content build/archive-host-Release.txt -Raw).Trim()
& $hostExe $bundle
if ($LASTEXITCODE -ne 0) { throw 'Installed VST3 host test failed' }
$uninstaller = Get-ChildItem (Join-Path $env:ProgramData 'Liberty Music Software\Liberty MIDI Motion') -Filter 'unins*.exe' | Select-Object -First 1
if (!$uninstaller) { throw 'Uninstaller missing' }
$p = Start-Process -FilePath $uninstaller.FullName -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -PassThru -Wait
if ($p.ExitCode -ne 0 -or (Test-Path (Join-Path $bundle $relative))) { throw 'Uninstall failed' }
$expected = ((Get-Content installers/SHA256SUMS.txt -Raw).Trim() -split '\s+')[0]
if ((Get-FileHash $exe -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) { throw 'Installer SHA256 mismatch' }
