param(
 [Parameter(Mandatory=$true)][string]$ArtifactDirectory,
 [Parameter(Mandatory=$true)][string]$Version
)
$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw 'Invalid version' }
$bundle = Join-Path $ArtifactDirectory 'Liberty MIDI Motion.vst3'
$relative = 'Contents\x86_64-win\Liberty MIDI Motion.vst3'
$binary = Join-Path $bundle $relative
if (!(Test-Path $binary -PathType Leaf)) { throw 'Validated VST3 binary missing' }
$actual = (Get-Item $binary).VersionInfo.ProductVersion
if ($actual -notmatch ('^' + [regex]::Escape($Version) + '(\.0)?$')) { throw "Version mismatch: $actual" }
$target = 'build/LibertyMidiMotion_artefacts/Release/VST3'
if (Test-Path (Join-Path $target 'Liberty MIDI Motion.vst3')) { throw 'Use a clean packaging checkout' }
New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item $bundle $target -Recurse
$iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
if (!(Test-Path $iscc)) { throw 'Inno Setup 6 required' }
$template = Get-Content packaging/windows.iss -Raw
$template = $template -replace '(?m)^AppVersion=.*$', "AppVersion=$Version"
$template = $template -replace '(?m)^OutputBaseFilename=.*$', "OutputBaseFilename=Liberty-MIDI-Motion-Windows-x64-v$Version"
$script = 'packaging/windows-validated.generated.iss'
try {
 Set-Content -Path $script -Value $template -Encoding utf8
 & $iscc $script
 if ($LASTEXITCODE -ne 0) { throw 'Installer compilation failed' }
 $exe = "installers/Liberty-MIDI-Motion-Windows-x64-v$Version.exe"
 if (!(Test-Path $exe)) { throw 'Installer missing' }
 $hash = (Get-FileHash $exe -Algorithm SHA256).Hash.ToLowerInvariant()
 "$hash  $(Split-Path $exe -Leaf)" | Set-Content -Encoding ascii installers/SHA256SUMS.txt
} finally { Remove-Item $script -ErrorAction SilentlyContinue }
