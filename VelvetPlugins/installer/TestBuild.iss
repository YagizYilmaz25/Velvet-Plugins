; Velvet test build (Inno Setup 6): lets someone hear their own projects with the next version before it is released.
;   ISCC /DStage=<folder with the *.vst3 bundles> TestBuild.iss
; Setup keeps a copy of every Velvet plugin it replaces and removing "Velvet Deneme Surumu" puts those copies back.
; It only touches plugins that are already installed, and tells Velvet Hub nothing: the Hub still sees the released
; versions, so the real update shows up as usual.

#ifndef Stage
  #define Stage "stage"
#endif

[Setup]
AppId=VelvetAudio.TestBuild
AppName=Velvet Deneme Sürümü
AppVersion=1.0
AppPublisher=Velvet Audio
DefaultDirName={autopf}\Velvet Audio Deneme
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
OutputBaseFilename=Velvet-Deneme-Kurulum
OutputDir=..\dist
Compression=lzma2/ultra64
SolidCompression=yes
LZMANumBlockThreads=1
LZMADictionarySize=65536
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayName=Velvet Deneme Sürümü (kaldırınca eski sürümler geri gelir)
CloseApplications=yes
WizardStyle=modern

[Languages]
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"

[Messages]
tr.WelcomeLabel2=Bu kurulum, bilgisayarındaki Velvet eklentilerini deneme sürümüyle değiştirir. Şimdiki sürümlerin bir kopyası saklanır.%n%nGeri dönmek için Windows'ta Ayarlar, Uygulamalar bölümünden "Velvet Deneme Sürümü"nü kaldırman yeter: eski sürümler aynen geri gelir.%n%nDevam etmeden önce FL Studio'yu kapat.
tr.FinishedLabelNoIcons=Deneme sürümü kuruldu. Projenin bir kopyasını FL Studio'da açıp dinleyebilirsin.
tr.FinishedLabel=Deneme sürümü kuruldu. Projenin bir kopyasını FL Studio'da açıp dinleyebilirsin.

[Files]
Source: "{#Stage}\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs uninsneveruninstall; Check: WasInstalled
Source: "LICENCES.txt"; DestDir: "{app}"; DestName: "Lisanslar.txt"; Flags: ignoreversion

[Code]
function Vst: String;
begin
  Result := ExpandConstant ('{commoncf64}\VST3');
end;

function Backup: String;
begin
  Result := ExpandConstant ('{app}\Yedek');
end;

// "Velvet EQ.vst3" out of "...\VST3\Velvet EQ.vst3\Contents\..."
function BundleOf (Path: String): String;
var p: Integer;
begin
  Result := Path; StringChangeEx (Result, Vst + '\', '', True);
  p := Pos ('\', Result);
  if p > 0 then Result := Copy (Result, 1, p - 1);
end;

function WasInstalled: Boolean;
var b: String;
begin
  b := BundleOf (ExpandConstant (CurrentFileName));
  Result := DirExists (Vst + '\' + b) or DirExists (Backup + '\' + b);
end;

function CopyTree (Src, Dst: String): Boolean;
var f: TFindRec;
begin
  Result := ForceDirectories (Dst);
  if Result and FindFirst (Src + '\*', f) then
  try
    repeat
      if (f.Name <> '.') and (f.Name <> '..') then
      begin
        if f.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then
          Result := CopyTree (Src + '\' + f.Name, Dst + '\' + f.Name) and Result
        else
          Result := CopyFile (Src + '\' + f.Name, Dst + '\' + f.Name, False) and Result;
      end;
    until not FindNext (f);
  finally
    FindClose (f);
  end;
end;

function Binary (Bundle: String): String;
begin
  Result := '\' + Bundle + '\Contents\x86_64-win\' + Bundle;
end;

function Fingerprint (Folder, Bundle: String): String;
begin
  Result := '';
  if FileExists (Folder + Binary (Bundle)) then Result := GetSHA256OfFile (Folder + Binary (Bundle));
end;

// the version Velvet Hub sees; the test build never changes it, a real release does (even when its files are the same)
function HubVersion (Bundle: String): String;
var id: String;
begin
  id := Lowercase (Bundle); StringChangeEx (id, 'velvet ', '', True); StringChangeEx (id, '.vst3', '', True);
  if id = '808' then id := 'bass808';
  if not RegQueryStringValue (HKLM, 'SOFTWARE\Velvet Audio\Products\' + id, 'Version', Result) then Result := 'yok';
end;

function IsTestCopy (Bundle: String): Boolean;
begin
  Result := (Fingerprint (Vst, Bundle) <> '')
        and (GetIniString ('Deneme', Bundle, '-', Backup + '\kayit.ini') = Fingerprint (Vst, Bundle))
        and (GetIniString ('Surum', Bundle, '-', Backup + '\kayit.ini') = HubVersion (Bundle));
end;

// keep what is there now; nothing is replaced unless every copy is complete
function PrepareToInstall (var NeedsRestart: Boolean): String;
var f: TFindRec; count: Integer;
begin
  Result := ''; count := 0;
  if FindFirst (Vst + '\Velvet *.vst3', f) then
  try
    repeat
      if f.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then
      begin
        count := count + 1;
        if not IsTestCopy (f.Name) then
        begin
          DelTree (Backup + '\' + f.Name, True, True, True);
          if not CopyTree (Vst + '\' + f.Name, Backup + '\' + f.Name) or (Fingerprint (Backup, f.Name) <> Fingerprint (Vst, f.Name)) then
          begin
            Result := f.Name + ' yedeklenemedi, hiçbir şey değiştirilmedi. Diskte yer olduğundan emin olup yeniden dene.';
            exit;
          end;
        end;
      end;
    until not FindNext (f);
  finally
    FindClose (f);
  end;
  if count = 0 then Result := 'Bu bilgisayarda kurulu Velvet eklentisi bulunamadı, değiştirilecek bir şey yok.';
end;

procedure CurStepChanged (Step: TSetupStep);
var f: TFindRec;
begin
  if (Step = ssPostInstall) and FindFirst (Backup + '\Velvet *.vst3', f) then
  try
    repeat
      SetIniString ('Deneme', f.Name, Fingerprint (Vst, f.Name), Backup + '\kayit.ini');
      SetIniString ('Surum', f.Name, HubVersion (f.Name), Backup + '\kayit.ini');
    until not FindNext (f);
  finally
    FindClose (f);
  end;
end;

function InitializeUninstall: Boolean;
var f: TFindRec; busy: String;
begin
  busy := '';
  if FindFirst (Backup + '\Velvet *.vst3', f) then
  try
    repeat
      if FileExists (Vst + Binary (f.Name)) and not RenameFile (Vst + Binary (f.Name), Vst + Binary (f.Name) + '.x') then busy := f.Name
      else RenameFile (Vst + Binary (f.Name) + '.x', Vst + Binary (f.Name));
    until not FindNext (f);
  finally
    FindClose (f);
  end;
  Result := busy = '';
  if not Result then SuppressibleMsgBox (busy + ' şu anda açık. FL Studio''yu kapatıp yeniden dene.', mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged (Step: TUninstallStep);
var f: TFindRec; ok: Boolean;
begin
  if Step = usPostUninstall then RemoveDir (ExpandConstant ('{app}'));
  if Step <> usUninstall then exit;
  ok := True;
  if FindFirst (Backup + '\Velvet *.vst3', f) then
  try
    repeat
      // put the copy back only where the test version is still in place; a newer release or a removed plugin stays as it is
      if IsTestCopy (f.Name) then
      begin
        DelTree (Vst + '\' + f.Name, True, True, True);
        if not CopyTree (Backup + '\' + f.Name, Vst + '\' + f.Name) then ok := False;
      end;
    until not FindNext (f);
  finally
    FindClose (f);
  end;
  if ok then DelTree (Backup, True, True, True)
  else SuppressibleMsgBox ('Bazı eklentiler geri konamadı. Yedekleri burada duruyor: ' + Backup, mbError, MB_OK, IDOK);
end;
