; Inno Setup script - installs Kitsmith.exe and the Kitsmith VST3 (drums).
; Built by CI:  ISCC.exe /DAppVersion=0.1.0 installer\Kitsmith.iss

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif

[Setup]
AppId={{7A41C2E9-8D3B-4E6F-9A15-2C7D8B4E6F31}
AppName=Kitsmith
AppVersion={#AppVersion}
AppPublisher=Kitsmith
AppPublisherURL=https://github.com/brown111723/kitsmith
DefaultDirName={autopf}\Kitsmith
DefaultGroupName=Kitsmith
OutputDir=..\dist
OutputBaseFilename=Kitsmith-{#AppVersion}-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\LICENSE
UninstallDisplayIcon={app}\Kitsmith.exe
SetupIconFile=..\Resources\Kitsmith.ico

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "vst3"; Description: "Install the VST3 plug-in (Common Files\VST3)"; GroupDescription: "Plug-in:"

[Files]
Source: "..\build\Kitsmith_artefacts\Release\Standalone\Kitsmith.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\Kitsmith_artefacts\Release\VST3\Kitsmith.vst3\*"; DestDir: "{commoncf64}\VST3\Kitsmith.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Tasks: vst3
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Dirs]
Name: "{userdocs}\Tracksmith\Kits"

[Icons]
Name: "{group}\Kitsmith"; Filename: "{app}\Kitsmith.exe"
Name: "{group}\Uninstall Kitsmith"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Kitsmith"; Filename: "{app}\Kitsmith.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Kitsmith.exe"; Description: "Launch Kitsmith"; Flags: nowait postinstall skipifsilent
