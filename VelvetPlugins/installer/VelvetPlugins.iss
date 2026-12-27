; Velvet Plugins – Windows installer (Inno Setup 6)
; Built automatically by .github/workflows/build.yml after the VST3 plugins are compiled.

#define AppName "Velvet Audio - All Plugins (offline)"
#define AppVersion "1.3.2"
#define Publisher "Velvet Audio"
; per-product versions (passed by the workflow from versions.json) so Velvet Hub recognises this install
#ifndef V_reverb
  #define V_reverb "1.0.0"
#endif
#ifndef V_eq
  #define V_eq "1.0.0"
#endif
#ifndef V_halftime
  #define V_halftime "1.0.0"
#endif
#ifndef V_sidechain
  #define V_sidechain "1.0.0"
#endif
#ifndef V_delay
  #define V_delay "1.0.0"
#endif
#ifndef V_chorus
  #define V_chorus "1.0.0"
#endif
#ifndef V_sampler
  #define V_sampler "1.0.0"
#endif
#ifndef V_layer
  #define V_layer "1.0.0"
#endif
#ifndef V_piano
  #define V_piano "1.0.0"
#endif
#ifndef V_synth
  #define V_synth "1.0.0"
#endif
#ifndef V_drive
  #define V_drive "1.0.0"
#endif
#ifndef V_amp
  #define V_amp "1.0.0"
#endif
#ifndef V_drummer
  #define V_drummer "1.0.0"
#endif
#ifndef V_vox
  #define V_vox "1.0.0"
#endif
#ifndef V_rewind
  #define V_rewind "1.0.0"
#endif
#ifndef V_comp
  #define V_comp "1.0.0"
#endif
#ifndef V_limit
  #define V_limit "1.0.0"
#endif
#ifndef V_lofi
  #define V_lofi "1.0.0"
#endif
#ifndef V_bass808
  #define V_bass808 "1.0.0"
#endif
#ifndef V_tune
  #define V_tune "1.0.0"
#endif
#ifndef V_mixdoc
  #define V_mixdoc "1.0.0"
#endif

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
Name: "reverb";    Description: "Velvet SpaceVerb (reverb)";    Types: full custom
Name: "eq";        Description: "Velvet MixEQ (8-band EQ)";        Types: full custom
Name: "halftime";  Description: "Velvet SlowMo (half time / tape stop)";  Types: full custom
Name: "sidechain"; Description: "Velvet SidePump (sidechain pump)"; Types: full custom
Name: "delay";     Description: "Velvet EchoDelay (delay)";     Types: full custom
Name: "chorus";    Description: "Velvet Chorus (chorus, flanger, phaser)";    Types: full custom
Name: "sampler";   Description: "Velvet LoopSampler (sampler / slicer)";   Types: full custom
Name: "layer";     Description: "Velvet Harmonizer (harmony layers)";     Types: full custom
Name: "amp";       Description: "Velvet AmpRig (program + VST3 + 231 amp captures, ~100 MB)"; Types: full custom
Name: "drummer";   Description: "Velvet BeatMaker (program: writes a drum part for your song)"; Types: full custom
Name: "mixdoc";    Description: "Velvet MixCheck (program: checks your mix / master and suggests fixes)"; Types: full custom
Name: "drive";     Description: "Velvet Overdrive (pedal + amp + cab)";     Types: full custom
Name: "piano";     Description: "Velvet Piano (+ 60 MB piano samples)"; Types: full custom
Name: "synth";     Description: "Velvet PolySynth (4-oscillator synth)"; Types: full custom
Name: "vox";       Description: "Velvet VocalChain (automatic vocal chain)"; Types: full custom
Name: "rewind";    Description: "Velvet ReverseVerb (reverse reverb)"; Types: full custom
Name: "comp";      Description: "Velvet Compressor"; Types: full custom
Name: "limit";     Description: "Velvet MasterLimiter (limiter + LUFS meter)"; Types: full custom
Name: "lofi";      Description: "Velvet LofiTape (tape, vinyl, bit crusher)"; Types: full custom
Name: "bass808";   Description: "Velvet 808 Bass (808 bass synth)"; Types: full custom
Name: "tune";      Description: "Velvet PitchFix (pitch correction / autotune)"; Types: full custom
#ifdef V_ud
Name: "ud";        Description: "Velvet Ud (physical-model oud)"; Types: full custom
#endif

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
Source: "..\build\VelvetSynth\VelvetSynth_artefacts\Release\VST3\Velvet Synth.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Synth.vst3";     Components: synth;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetVox\VelvetVox_artefacts\Release\VST3\Velvet Vox.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Vox.vst3";       Components: vox;       Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetRewind\VelvetRewind_artefacts\Release\VST3\Velvet Rewind.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Rewind.vst3";       Components: rewind;    Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetComp\VelvetComp_artefacts\Release\VST3\Velvet Comp.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Comp.vst3";       Components: comp;      Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetLimit\VelvetLimit_artefacts\Release\VST3\Velvet Limit.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Limit.vst3";       Components: limit;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetLofi\VelvetLofi_artefacts\Release\VST3\Velvet Lofi.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Lofi.vst3";       Components: lofi;      Flags: recursesubdirs ignoreversion
Source: "..\build\Velvet808\Velvet808_artefacts\Release\VST3\Velvet 808.vst3\*";                  DestDir: "{commoncf64}\VST3\Velvet 808.vst3";          Components: bass808;   Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetTune\VelvetTune_artefacts\Release\VST3\Velvet Tune.vst3\*";            DestDir: "{commoncf64}\VST3\Velvet Tune.vst3";      Components: tune;      Flags: recursesubdirs ignoreversion
#ifdef V_ud
Source: "..\build\VelvetUd\VelvetUd_artefacts\Release\VST3\Velvet Ud.vst3\*";                DestDir: "{commoncf64}\VST3\Velvet Ud.vst3";        Components: ud;        Flags: recursesubdirs ignoreversion
#endif
Source: "..\build\VelvetDrive\VelvetDrive_artefacts\Release\VST3\Velvet Drive.vst3\*";          DestDir: "{commoncf64}\VST3\Velvet Drive.vst3";     Components: drive;     Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetAmp\VelvetAmp_artefacts\Release\VST3\Velvet Amp.vst3\*";              DestDir: "{commoncf64}\VST3\Velvet Amp.vst3";       Components: amp;       Flags: recursesubdirs ignoreversion
Source: "..\build\VelvetAmp\VelvetAmp_artefacts\Release\Standalone\Velvet Amp.exe";        DestDir: "{app}";                                     Components: amp;       Flags: ignoreversion
Source: "..\VelvetAmp\Captures\*";                DestDir: "{commonappdata}\Velvet Audio\Velvet Amp\Captures"; Components: amp; Flags: recursesubdirs ignoreversion
Source: "..\VelvetAmp\THIRD-PARTY-NOTICES.txt";    DestDir: "{app}"; DestName: "Velvet Amp - Third Party Notices.txt"; Components: amp; Flags: ignoreversion
Source: "..\VelvetAmp\KURULUM.md";                 DestDir: "{app}"; DestName: "Velvet Amp - Kurulum.txt"; Components: amp; Flags: ignoreversion
Source: "..\build\VelvetDrummer\VelvetDrummer_artefacts\Release\Velvet Drummer.exe"; DestDir: "{app}"; Components: drummer; Flags: ignoreversion
Source: "..\VelvetDrummer\KURULUM.md"; DestDir: "{app}"; DestName: "Velvet Drummer - Kurulum.txt"; Components: drummer; Flags: ignoreversion
Source: "..\build\VelvetLens\VelvetLens_artefacts\Release\Velvet Lens.exe"; DestDir: "{app}"; Components: mixdoc; Flags: ignoreversion
Source: "..\VelvetLens\KURULUM.md"; DestDir: "{app}"; DestName: "Velvet Lens - Kurulum.txt"; Components: mixdoc; Flags: ignoreversion
; piano sample library (read by the plugin from C:\ProgramData\Velvet Audio\Velvet Piano)
Source: "..\VelvetPiano\PianoData\*"; DestDir: "{commonappdata}\Velvet Audio\Velvet Piano"; Components: piano; Flags: recursesubdirs ignoreversion
Source: "license.txt"; DestDir: "{app}"; Flags: ignoreversion

[Tasks]
Name: "desktopicon"; Description: "Velvet AmpRig masaüstü kısayolu / desktop shortcut"; Components: amp

[InstallDelete]
; shortcuts under the names used before the products were renamed
Type: files; Name: "{group}\Velvet Amp.lnk"
Type: files; Name: "{group}\Velvet Drummer.lnk"
Type: files; Name: "{group}\Velvet Lens.lnk"
Type: files; Name: "{group}\Velvet Tokmak.lnk"
Type: files; Name: "{group}\Velvet Citadel.lnk"
Type: files; Name: "{autodesktop}\Velvet Amp.lnk"

[Icons]
Name: "{group}\Velvet AmpRig"; Filename: "{app}\Velvet Amp.exe"; Components: amp
Name: "{group}\Velvet BeatMaker"; Filename: "{app}\Velvet Drummer.exe"; Components: drummer
Name: "{group}\Velvet MixCheck"; Filename: "{app}\Velvet Lens.exe"; Components: mixdoc
Name: "{autodesktop}\Velvet AmpRig"; Filename: "{app}\Velvet Amp.exe"; Components: amp; Tasks: desktopicon

[Run]
Filename: "{app}\Velvet Amp.exe"; Description: "Velvet AmpRig'i şimdi aç / Launch Velvet AmpRig"; Components: amp; Flags: nowait postinstall skipifsilent unchecked

[Registry]
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\reverb"; ValueType: string; ValueName: "Version"; ValueData: "{#V_reverb}"; Components: reverb; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\eq"; ValueType: string; ValueName: "Version"; ValueData: "{#V_eq}"; Components: eq; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\halftime"; ValueType: string; ValueName: "Version"; ValueData: "{#V_halftime}"; Components: halftime; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\sidechain"; ValueType: string; ValueName: "Version"; ValueData: "{#V_sidechain}"; Components: sidechain; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\delay"; ValueType: string; ValueName: "Version"; ValueData: "{#V_delay}"; Components: delay; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\chorus"; ValueType: string; ValueName: "Version"; ValueData: "{#V_chorus}"; Components: chorus; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\sampler"; ValueType: string; ValueName: "Version"; ValueData: "{#V_sampler}"; Components: sampler; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\layer"; ValueType: string; ValueName: "Version"; ValueData: "{#V_layer}"; Components: layer; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\piano"; ValueType: string; ValueName: "Version"; ValueData: "{#V_piano}"; Components: piano; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\synth"; ValueType: string; ValueName: "Version"; ValueData: "{#V_synth}"; Components: synth; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\drive"; ValueType: string; ValueName: "Version"; ValueData: "{#V_drive}"; Components: drive; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\amp"; ValueType: string; ValueName: "Version"; ValueData: "{#V_amp}"; Components: amp; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\drummer"; ValueType: string; ValueName: "Version"; ValueData: "{#V_drummer}"; Components: drummer; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\vox"; ValueType: string; ValueName: "Version"; ValueData: "{#V_vox}"; Components: vox; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\rewind"; ValueType: string; ValueName: "Version"; ValueData: "{#V_rewind}"; Components: rewind; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\comp"; ValueType: string; ValueName: "Version"; ValueData: "{#V_comp}"; Components: comp; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\limit"; ValueType: string; ValueName: "Version"; ValueData: "{#V_limit}"; Components: limit; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\lofi"; ValueType: string; ValueName: "Version"; ValueData: "{#V_lofi}"; Components: lofi; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\bass808"; ValueType: string; ValueName: "Version"; ValueData: "{#V_bass808}"; Components: bass808; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\tune"; ValueType: string; ValueName: "Version"; ValueData: "{#V_tune}"; Components: tune; Flags: uninsdeletekey
#ifdef V_ud
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\ud"; ValueType: string; ValueName: "Version"; ValueData: "{#V_ud}"; Components: ud; Flags: uninsdeletekey
#endif
Root: HKLM64; Subkey: "SOFTWARE\Velvet Audio\Products\mixdoc"; ValueType: string; ValueName: "Version"; ValueData: "{#V_mixdoc}"; Components: mixdoc; Flags: uninsdeletekey

[UninstallDelete]
#ifdef V_ud
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Ud.vst3"
#endif
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Reverb.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet EQ.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet HalfTime.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Sidechain.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Delay.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Chorus.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Sampler.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Layer.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Piano.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Synth.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Drive.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Amp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Vox.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Rewind.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Comp.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Limit.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Lofi.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet 808.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\Velvet Tune.vst3"
Type: filesandordirs; Name: "{commonappdata}\Velvet Audio\Velvet Amp"
Type: filesandordirs; Name: "{commonappdata}\Velvet Audio\Velvet Piano"

[Messages]
turkish.FinishedLabel=Kurulum tamamlandı. FL Studio'da Options > Manage plugins > Find installed plugins ile eklentileri tarat.
english.FinishedLabel=Setup is complete. In FL Studio use Options > Manage plugins > Find installed plugins.
