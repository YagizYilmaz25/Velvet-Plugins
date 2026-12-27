; Velvet Hub – the launcher people download first (Inno Setup 6).
; Built by GitHub Actions:  ISCC /DPVer=1.0.0 VelvetHub.iss

#ifndef PVer
  #define PVer "1.0.0"
#endif

[Setup]
AppId=VelvetAudio.hub
AppName=Velvet Hub
AppVersion={#PVer}
AppVerName=Velvet Hub {#PVer}
AppPublisher=Velvet Audio
DefaultDirName={autopf}\Velvet Audio\Velvet Hub
DisableDirPage=yes
DefaultGroupName=Velvet Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Velvet-Hub-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=Velvet Hub
UninstallDisplayIcon={app}\Velvet Hub.exe
CloseApplications=yes
LicenseFile=license.txt

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Masaüstü kısayolu / Desktop shortcut"

[Files]
Source: "..\build\VelvetHub\VelvetHub_artefacts\Release\Velvet Hub.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "license.txt"; DestDir: "{app}"; DestName: "Velvet Audio - Lisans.txt"; Flags: ignoreversion
Source: "LICENCES.txt"; DestDir: "{app}"; DestName: "Velvet Audio - Lisanslar.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\Velvet Hub"; Filename: "{app}\Velvet Hub.exe"
Name: "{autodesktop}\Velvet Hub"; Filename: "{app}\Velvet Hub.exe"; Tasks: desktopicon

[Registry]
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\hub"; ValueType: string; ValueName: "Version"; ValueData: "{#PVer}"; Flags: uninsdeletekey

[Run]
Filename: "{app}\Velvet Hub.exe"; Description: "Velvet Hub'ı aç / Launch Velvet Hub"; Flags: nowait postinstall
