; Velvet Audio – single-product installer, used by Velvet Hub (Inno Setup 6).
; Built by GitHub Actions:  ISCC /DProd=reverb /DPVer=1.0.0 Product.iss
; Every product writes HKLM\SOFTWARE\Velvet Audio\Products\<id>\Version so Velvet Hub can see it.

#ifndef Prod
  #define Prod "reverb"
#endif
#ifndef PVer
  #define PVer "1.0.0"
#endif

#if Prod == "reverb"
  #define PName "Velvet Reverb"
  #define Dir "VelvetReverb"
#elif Prod == "eq"
  #define PName "Velvet EQ"
  #define Dir "VelvetEQ"
#elif Prod == "halftime"
  #define PName "Velvet HalfTime"
  #define Dir "VelvetHalfTime"
#elif Prod == "sidechain"
  #define PName "Velvet Sidechain"
  #define Dir "VelvetSidechain"
#elif Prod == "delay"
  #define PName "Velvet Delay"
  #define Dir "VelvetDelay"
#elif Prod == "chorus"
  #define PName "Velvet Chorus"
  #define Dir "VelvetChorus"
#elif Prod == "sampler"
  #define PName "Velvet Sampler"
  #define Dir "VelvetSampler"
#elif Prod == "layer"
  #define PName "Velvet Layer"
  #define Dir "VelvetLayer"
#elif Prod == "piano"
  #define PName "Velvet Piano"
  #define Dir "VelvetPiano"
#elif Prod == "synth"
  #define PName "Velvet Synth"
  #define Dir "VelvetSynth"
#elif Prod == "drive"
  #define PName "Velvet Drive"
  #define Dir "VelvetDrive"
#elif Prod == "amp"
  #define PName "Velvet Amp"
  #define Dir "VelvetAmp"
#elif Prod == "vox"
  #define PName "Velvet Vox"
  #define Dir "VelvetVox"
#elif Prod == "tune"
  #define PName "Velvet Tune"
  #define Dir "VelvetTune"
#elif Prod == "rewind"
  #define PName "Velvet Rewind"
  #define Dir "VelvetRewind"
#elif Prod == "comp"
  #define PName "Velvet Comp"
  #define Dir "VelvetComp"
#elif Prod == "limit"
  #define PName "Velvet Limit"
  #define Dir "VelvetLimit"
#elif Prod == "lofi"
  #define PName "Velvet Lofi"
  #define Dir "VelvetLofi"
#elif Prod == "bass808"
  #define PName "Velvet 808"
  #define Dir "Velvet808"
#elif Prod == "ud"
  #define PName "Velvet Ud"
  #define Dir "VelvetUd"
#elif Prod == "drummer"
  #define PName "Velvet Drummer"
  #define Dir "VelvetDrummer"
  #define AppOnly
#elif Prod == "mixdoc"
  #define PName "Velvet Lens"
  #define Dir "VelvetLens"
  #define AppOnly
#elif Prod == "ampcaps"
  ; the optional capture pack for Velvet AmpRig: files only, GPL v3, never part of another installer
  #define PName "AmpRig Kayit Paketi"
  #define Dir "VelvetAmpCaptures"
  #define DataOnly
#else
  #error Unknown product
#endif

; DName = name people see (catalog.json, passed by the workflow). PName stays the file / bundle name,
; so installed paths, old projects and Velvet Hub detection do not change when a product is renamed.
#ifndef DName
  #define DName PName
#endif

[Setup]
AppId=VelvetAudio.{#Prod}
AppName={#DName}
AppVersion={#PVer}
AppVerName={#DName} {#PVer}
AppPublisher=Velvet Audio
DefaultDirName={autopf}\Velvet Audio
DisableDirPage=yes
DefaultGroupName=Velvet Audio
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=yes
UsePreviousAppDir=no
UninstallFilesDir={app}\Uninstall\{#Prod}
OutputDir=..\dist
OutputBaseFilename={#Dir}-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName={#DName}
CloseApplications=yes
#ifdef DataOnly
LicenseFile=..\{#Dir}\COPYING.txt
#else
LicenseFile=license.txt
#endif

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
#ifdef DataOnly
; the folder AmpRig up to 2.1.0 installed the same files into: same places, same names, same projects
Source: "..\{#Dir}\*"; DestDir: "{commonappdata}\Velvet Audio\Velvet Amp\Captures"; Flags: recursesubdirs ignoreversion
#else
#ifdef AppOnly
Source: "..\build\{#Dir}\{#Dir}_artefacts\Release\{#PName}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\{#Dir}\KURULUM.md"; DestDir: "{app}"; DestName: "{#PName} - Kurulum.txt"; Flags: ignoreversion
#else
Source: "..\build\{#Dir}\{#Dir}_artefacts\Release\VST3\{#PName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#PName}.vst3"; Flags: recursesubdirs ignoreversion
#endif
#if Prod == "piano"
Source: "..\VelvetPiano\PianoData\*"; DestDir: "{commonappdata}\Velvet Audio\Velvet Piano"; Flags: recursesubdirs ignoreversion
#endif
#if Prod == "amp"
Source: "..\build\VelvetAmp\VelvetAmp_artefacts\Release\Standalone\Velvet Amp.exe"; DestDir: "{app}"; Flags: ignoreversion
; (captures an earlier AmpRig installed stay where they are: Setup only removes what [InstallDelete] names)
Source: "..\VelvetAmp\KURULUM.md"; DestDir: "{app}"; DestName: "Velvet Amp - Kurulum.txt"; Flags: ignoreversion
#endif
Source: "license.txt"; DestDir: "{app}"; DestName: "Velvet Audio - Lisans.txt"; Flags: ignoreversion
; notices of the parts the program is built from; one copy per product, so removing one product leaves the others' copies
Source: "LICENCES.txt"; DestDir: "{app}\Lisanslar"; DestName: "{#PName}.txt"; Flags: ignoreversion
#endif

#if Prod == "amp"
[InstallDelete]
; replaced by Lisanslar\Velvet Amp.txt
Type: files; Name: "{app}\Velvet Amp - Third Party Notices.txt"
#endif

#if Prod == "amp" || Prod == "drummer" || Prod == "mixdoc"
[Icons]
Name: "{group}\{#DName}"; Filename: "{app}\{#PName}.exe"
Name: "{autodesktop}\{#DName}"; Filename: "{app}\{#PName}.exe"
#if DName != PName
[InstallDelete]
; shortcuts with the old name
Type: files; Name: "{group}\{#PName}.lnk"
Type: files; Name: "{autodesktop}\{#PName}.lnk"
#endif
[InstallDelete]
; names used for one day (Dec 2026) before the final names
Type: files; Name: "{group}\Velvet Tokmak.lnk"
Type: files; Name: "{autodesktop}\Velvet Tokmak.lnk"
Type: files; Name: "{group}\Velvet Citadel.lnk"
Type: files; Name: "{autodesktop}\Velvet Citadel.lnk"
#endif

[Registry]
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\{#Prod}"; ValueType: string; ValueName: "Version"; ValueData: "{#PVer}"; Flags: uninsdeletekey

#if Prod == "mixdoc"
[InstallDelete]
; the tool was called "Velvet Mix Doktoru" before 1.1.0
Type: files; Name: "{app}\Velvet Mix Doktoru.exe"
Type: files; Name: "{app}\Velvet Mix Doktoru - Kurulum.txt"
Type: files; Name: "{group}\Velvet Mix Doktoru.lnk"
Type: files; Name: "{autodesktop}\Velvet Mix Doktoru.lnk"
#endif

[UninstallDelete]
#if !defined(AppOnly) && !defined(DataOnly)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#PName}.vst3"
#endif
#if Prod == "piano"
Type: filesandordirs; Name: "{commonappdata}\Velvet Audio\Velvet Piano"
#endif
#if Prod == "amp"
Type: filesandordirs; Name: "{commonappdata}\Velvet Audio\Velvet Amp"
#endif

#if Prod == "amp"
[Code]
// The capture pack is an add-on: when AmpRig goes, its pack goes with it (and leaves no dead entry in Windows' app list).
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Cmd: String;
  Code: Integer;
begin
  if CurUninstallStep = usUninstall then
    if RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\VelvetAudio.ampcaps_is1', 'UninstallString', Cmd) then
      Exec(RemoveQuotes(Cmd), '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code);
end;
#endif
