; Velvet Plugins – Windows installer (Inno Setup 6)
; Built automatically by .github/workflows/build.yml after the VST3 plugins are compiled.

#define AppName "Velvet Plugins"
#define AppVersion "1.2.0"
#define Publisher "Velvet Audio"

[Setup]
AppId={{6F1C2B8E-5D7A-4C1B-9E3F-0A7D2C4B9E11}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#Publisher}
DefaultDirName={autopf}\Velvet Audio
DisableDirPage=yes
DefaultGroupName=Velvet Audio
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=Velvet Plugins Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName={#AppName}
LicenseFile=license.txt

[Languages]
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full";   Description: "Hepsi / Everything"
Name: "custom"; Description: "Seçerek / Custom"; Flags: iscustom

[Components]
Name: "reverb";    Description: "Velvet Reverb";    Types: full custom
Name: "eq";        Description: "Velvet EQ";        Types: full custom
Name: "halftime";  Description: "Velvet HalfTime";  Types: full custom
Name: "sidechain"; Description: "Velvet Sidechain"; Types: full custom
Name: "delay";     Description: "Velvet Delay";     Types: full custom
Name: "chorus";    Description: "Velvet Chorus";    Types: full custom
Name: "sampler";   Description: "Velvet Sampler";   Types: full custom
Name: "layer";     Description: "Velvet Layer";     Types: full custom
Name: "drive";     Description: "Velvet Drive";     Types: full custom
Name: "piano";     Description: "Velvet Piano (+ 60 MB piano samples)"; Types: full custom

[Files]
; Each .vst3 is a folder bundle; copy it whole into the standard VST3 location.
Source: "..\build\VelvetReverb\VelvetReverb_artefacts\Release\VST3\Velvet Reverb.vst3\*";       DestDir: "{commoncf64}\VST3\Velvet Reverb.vst3";    Components: reverb;    Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetEQ\VelvetEQ_artefacts\Release\VST3\Velvet EQ.vst3\*";                   DestDir: "{commoncf64}\VST3\Velvet EQ.vst3";        Components: eq;        Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetHalfTime\VelvetHalfTime_artefacts\Release\VST3\Velvet HalfTime.vst3\*"; DestDir: "{commoncf64}\VST3\Velvet HalfTime.vst3";  Components: halftime;  Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetSidechain\VelvetSidechain_artefacts\Release\VST3\Velvet Sidechain.vst3\*"; DestDir: "{commoncf64}\VST3\Velvet Sidechain.vst3"; Components: sidechain; Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetDelay\VelvetDelay_artefacts\Release\VST3\Velvet Delay.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Delay.vst3";     Components: delay;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetChorus\VelvetChorus_artefacts\Release\VST3\Velvet Chorus.vst3\*";       DestDir: "{commoncf64}\VST3\Velvet Chorus.vst3";    Components: chorus;    Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetSampler\VelvetSampler_artefacts\Release\VST3\Velvet Sampler.vst3\*";    DestDir: "{commoncf64}\VST3\Velvet Sampler.vst3";   Components: sampler;   Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetLayer\VelvetLayer_artefacts\Release\VST3\Velvet Layer.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Layer.vst3";     Components: layer;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetPiano\VelvetPiano_artefacts\Release\VST3\Velvet Piano.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Piano.vst3";     Components: piano;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetDrive\VelvetDrive_artefacts\Release\VST3\Velvet Drive.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Drive.vst3";     Components: drive;     Flags: recursesubdirs ignoreversion
; piano sample library (read by the plugin from C:\ProgramData\Velvet Audio\Velvet Piano)
Source: "..\VelvetPiano\PianoData\*"; DestDir: "{commonappdata}\Velvet Audio\Velvet Piano"; Components: piano; Flags: recursesubdirs ignoreversion
Source: "license.txt"; DestDir: "{app}"; Flags: ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet HalfTime.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Sidechain.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Delay.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Chorus.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Sampler.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Layer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Piano.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Drive.vst3"
Type: filesandordirs; Name: "{commonappdata}\Velvet Audio\Velvet Piano"

[Messages]
turkish.FinishedLabel=Kurulum tamamlandı. FL Studio'da Options > Manage plugins > Find installed plugins ile eklentileri tarat.
english.FinishedLabel=Setup is complete. In FL Studio use Options > Manage plugins > Find installed plugins.
