# Builds the test installer from a finished build and tries it: replace, repeat, put back, and with a newer release in between.
#   testbuild_windows.ps1 <folder with Velvet-Plugins-VST3> <folder with the new installers> <tag people have now>
param($built, $dist, $tag)
$ErrorActionPreference = "Stop"
$script:fails = @()
function Check($ok, $what) { if ($ok) { Write-Host "PASS  $what" } else { Write-Host "FAIL  $what"; $script:fails += $what } }
function Run($exe) { $p = Start-Process $exe -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/SP-" -PassThru; $null = $p.Handle; if (-not $p.WaitForExit(300000)) { throw "$exe hangs" }; $p.ExitCode }
$vst = "$env:CommonProgramFiles\VST3"
function Tree($folder) { Get-ChildItem $folder -Recurse -File -ErrorAction SilentlyContinue | Where-Object FullName -match "Velvet" | Sort-Object FullName | ForEach-Object { $_.FullName.Substring($folder.Length) + " " + (Get-FileHash $_.FullName).Hash } }
function Same($a, $b) { ($a -join "`n") -eq ($b -join "`n") }
function Reg { (Get-ChildItem "HKLM:\SOFTWARE\Velvet Audio\Products" | ForEach-Object { "$($_.PSChildName)=$($_.GetValue('Version'))" }) -join " " }
function Undo { $u = (Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\VelvetAudio.TestBuild_is1").UninstallString.Trim('"'); $c = Run $u; for ($i = 0; $i -lt 60 -and (Test-Path $u); $i++) { Start-Sleep -Milliseconds 500 }; Start-Sleep 1; $c }

New-Item -ItemType Directory stage -Force | Out-Null
Get-ChildItem $built -Recurse -Directory -Filter "*.vst3" | Where-Object { $_.Parent.Name -eq "VST3" } | ForEach-Object { Copy-Item $_.FullName stage -Recurse }
Check ((Get-ChildItem stage).Count -eq 20) "20 plugins in the test build"
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /Q "/DStage=..\stage" installer\TestBuild.iss
if ($LASTEXITCODE -ne 0) { throw "ISCC failed" }
$test = "dist\Velvet-Deneme-Kurulum.exe"; Write-Host "test installer: $([Math]::Round((Get-Item $test).Length / 1MB, 1)) MB"

gh release download $tag -R $env:GITHUB_REPOSITORY -p VelvetAmp-Setup.exe -p VelvetEQ-Setup.exe -p VelvetSampler-Setup.exe -p Velvet.Plugins.Setup.exe -D old --clobber
Check ((Run $test) -ne 0 -and -not (Tree $vst)) "with no Velvet plugin installed it changes nothing"
foreach ($n in "Amp", "EQ", "Sampler") { if ((Run "old\Velvet$n-Setup.exe") -ne 0) { throw "$n" } }
$before = Tree $vst; $reg = Reg; $data = Tree "$env:ProgramData\Velvet Audio"
Check ((Run $test) -eq 0) "test build installs"
Check ((Get-ChildItem $vst -Directory -Filter "Velvet*").Count -eq 3) "only the three installed plugins are touched"
$ok = $true; foreach ($n in "Velvet Amp", "Velvet EQ", "Velvet Sampler") { if (-not (Same (Tree "$vst\$n.vst3") (Tree "$((Get-Location).Path)\stage\$n.vst3"))) { $ok = $false } }
Check $ok "they are the new build, file for file"
Check ((Reg) -eq $reg) "Velvet Hub still sees the released versions ($reg)"
Check (Same (Tree "$env:ProgramData\Velvet Audio") $data) "captures and other data untouched"
Check ((Run $test) -eq 0) "running it a second time works"
$p = Start-Process old\VelvetEQ-Setup.exe -PassThru -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/SP-"; $p.WaitForExit(); Check ((Run $test) -eq 0) "and after someone reinstalled one plugin"
Check ((Undo) -eq 0 -and (Same (Tree $vst) $before)) "removing it brings back exactly what was there"
Check (-not (Test-Path "$env:ProgramFiles\Velvet Audio Deneme")) "and leaves nothing behind"
Check ((Run $test) -eq 0 -and (Run "$dist\VelvetEQ-Setup.exe") -eq 0) "a new release installs over the test build"
$eq = Tree "$vst\Velvet EQ.vst3"
Check ((Undo) -eq 0 -and (Same (Tree "$vst\Velvet EQ.vst3") $eq)) "removing the test build then leaves the new release alone"
Check ((Run $test) -eq 0 -and (Undo) -eq 0 -and (Same (Tree "$vst\Velvet EQ.vst3") $eq)) "also when the test build is run once more after that release"
Check ((Run "old\Velvet.Plugins.Setup.exe") -eq 0) "released all-in-one installs"
$before = Tree $vst
Check ((Run $test) -eq 0 -and -not (Same (Tree $vst) $before) -and (Get-ChildItem $vst -Directory -Filter "Velvet*").Count -eq 20) "test build over all 20"
$lock = [IO.File]::Open("$vst\Velvet EQ.vst3\Contents\x86_64-win\Velvet EQ.vst3", "Open", "Read", "Read")
$now = Tree $vst; $u = (Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\VelvetAudio.TestBuild_is1").UninstallString.Trim('"'); $c = Run $u; Start-Sleep 3
Check ((Same (Tree $vst) $now) -and (Test-Path $u)) "while a plugin is in use, removal stops and changes nothing (exit $c)"
$lock.Close()
Check ((Undo) -eq 0 -and (Same (Tree $vst) $before)) "all 20 come back exactly"
if ($fails.Count) { Write-Host "FAILED: $($fails -join '; ')"; exit 1 }
