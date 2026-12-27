# AmpRig and its optional capture pack on a real Windows: updates, fresh installs, removals, going back.
#   pack_windows.ps1 <folder with the new installers> <tag of the released version to update from>
param($dist, $tag)
$ErrorActionPreference = "Stop"
$script:fails = @()
function Check($ok, $what) { if ($ok) { Write-Host "PASS  $what" } else { Write-Host "FAIL  $what"; $script:fails += $what } }
function Run($exe) { $p = Start-Process $exe -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/SP-" -PassThru; $null = $p.Handle; if (-not $p.WaitForExit(240000)) { throw "$exe hangs" }; $p.ExitCode }
$cap = "$env:ProgramData\Velvet Audio\Velvet Amp\Captures"; $app = "$env:ProgramFiles\Velvet Audio"; $vst = "$env:CommonProgramFiles\VST3"
function Captures { if (Test-Path $cap) { (Get-ChildItem $cap -Recurse -Filter *.nam).Count } else { 0 } }
function Hash { (Get-ChildItem $cap -Recurse -Filter *.nam | Sort-Object FullName | Get-FileHash | ForEach-Object Hash) -join "" }
function Version($id) { (Get-ItemProperty "HKLM:\SOFTWARE\Velvet Audio\Products\$id" -ErrorAction SilentlyContinue).Version }
function Entry($id) { (Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\VelvetAudio.${id}_is1" -ErrorAction SilentlyContinue).UninstallString }
function Remove-Product($id) { $u = (Entry $id); if (-not $u) { throw "no uninstaller for $id" }; $c = Run $u.Trim('"'); for ($i = 0; $i -lt 60 -and (Entry $id); $i++) { Start-Sleep -Milliseconds 500 }; Start-Sleep 2; $c }
gh release download $tag -R $env:GITHUB_REPOSITORY -p VelvetAmp-Setup.exe -p VelvetEQ-Setup.exe -p Velvet.Plugins.Setup.exe -D old --clobber
$new = "$dist\VelvetAmp-Setup.exe"; $pack = "$dist\VelvetAmpCaptures-Setup.exe"; $all = "$dist\Velvet Plugins Setup.exe"
Get-ChildItem $dist\*.exe | Select-Object Name, @{n="MB";e={[Math]::Round($_.Length/1MB,1)}} | Format-Table | Out-String | Write-Host

Write-Host "--- someone who has AmpRig with its captures updates"
Check ((Run "old\VelvetAmp-Setup.exe") -eq 0) "released AmpRig installs"
$h = Hash; Check ((Captures) -eq 231) "it brings 231 captures"
Check ((Run $new) -eq 0) "new AmpRig installs over it"
Check ((Captures) -eq 231 -and (Hash) -eq $h) "every capture is still there, unchanged"
Check ((Version "amp") -eq (Get-Content installer\versions.json -Raw | ConvertFrom-Json).amp) "version recorded: $(Version 'amp')"
Check (Test-Path "$app\Lisanslar\Velvet Amp.txt") "licence file installed"
Check (-not (Test-Path "$app\Velvet Amp - Third Party Notices.txt")) "old notice file gone"
Check ((Run "old\VelvetAmp-Setup.exe") -eq 0 -and (Captures) -eq 231 -and (Version "amp") -eq "2.1.0") "going back to the released version works, captures stay"
Check ((Run $new) -eq 0 -and (Captures) -eq 231) "and forward again"
Check ((Run $pack) -eq 0 -and (Captures) -eq 231 -and (Hash) -eq $h) "installing the pack on top changes no capture"
Remove-Product "amp" | Out-Null
Check ((Captures) -eq 0 -and -not (Test-Path "$vst\Velvet Amp.vst3") -and -not (Version "amp")) "removing AmpRig removes program and captures"
Check (-not (Version "ampcaps") -and -not (Entry "ampcaps")) "and leaves no entry of the pack behind"

Write-Host "--- a new computer"
Check ((Run $new) -eq 0 -and (Test-Path "$vst\Velvet Amp.vst3")) "AmpRig installs"
Check (-not (Test-Path $cap)) "without any capture"
$gpl = Get-ChildItem $app, "$vst\Velvet Amp.vst3", "$env:ProgramData\Velvet Audio" -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -eq ".nam" -or $_.Name -eq "COPYING.txt" }
Check (-not $gpl) "no GPL file anywhere"
Check ((Run $pack) -eq 0 -and (Captures) -eq 231 -and (Hash) -eq $h) "the pack brings the same 231 files"
Check ((Test-Path "$cap\COPYING.txt") -and (Test-Path "$cap\CREDITS.txt") -and (Test-Path "$cap\README.txt") -and (Test-Path "$cap\index.json")) "with GPL text, credits, source and index"
Check ((Version "ampcaps") -eq "1.0.0") "pack version recorded"
Remove-Product "ampcaps" | Out-Null
Check ((Captures) -eq 0 -and -not (Version "ampcaps") -and (Test-Path "$vst\Velvet Amp.vst3")) "removing the pack leaves AmpRig"
Check ((Run $pack) -eq 0 -and (Captures) -eq 231) "pack installs again"
Remove-Product "amp" | Out-Null
Check ((Captures) -eq 0 -and -not (Version "ampcaps") -and -not (Entry "ampcaps")) "removing AmpRig takes the pack with it"

Write-Host "--- every product"
$v = Get-Content installer\versions.json -Raw | ConvertFrom-Json
Get-ChildItem $dist\Velvet*-Setup.exe | Where-Object Name -notin "Velvet-Hub-Setup.exe" | ForEach-Object { if ((Run $_.FullName) -ne 0) { Check $false "$($_.Name) installs" } }
$ids = $v.PSObject.Properties.Name | Where-Object { $_ -ne "hub" }
Check (-not ($ids | Where-Object { (Version $_) -ne $v.$_ })) "all $($ids.Count) installers record their version"
$lic = (Get-ChildItem "$app\Lisanslar" -File).Count
Check ($lic -eq $ids.Count - 1) "one licence file per program ($lic)"
Remove-Product "eq" | Out-Null
Check (-not (Test-Path "$app\Lisanslar\Velvet EQ.txt") -and (Get-ChildItem "$app\Lisanslar" -File).Count -eq $lic - 1) "removing one product leaves the other licence files"

Write-Host "--- the all-in-one installer"
foreach ($id in $ids) { if ((Entry $id)) { Remove-Product $id | Out-Null } }
Check ((Run "old\Velvet.Plugins.Setup.exe") -eq 0 -and (Captures) -eq 231) "released all-in-one brings captures"
Check ((Run $all) -eq 0 -and (Captures) -eq 231 -and (Hash) -eq $h) "new all-in-one leaves them in place"
Check (Test-Path "$app\Lisanslar\Velvet Audio.txt") "licence file installed"
Check ((Get-Item $all).Length -lt 110MB) "it no longer carries the captures ($([Math]::Round((Get-Item $all).Length / 1MB)) MB)"
if ($fails.Count) { Write-Host "FAILED: $($fails -join '; ')"; exit 1 }
