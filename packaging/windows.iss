[Setup]
AppId=LibertyMusicSoftware.LibertyMidiMotion
AppName=Liberty MIDI Motion
AppVersion=0.5.101
AppPublisher=Liberty Music Software
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
UninstallFilesDir={commonappdata}\Liberty Music Software\Liberty MIDI Motion
OutputDir=..\installers
OutputBaseFilename=Liberty-MIDI-Motion-Windows-x64-v0.5.101-QA
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
[Files]
Source: "..\build\LibertyMidiMotion_artefacts\Release\VST3\Liberty MIDI Motion.vst3\*"; DestDir: "{app}\Liberty MIDI Motion.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
