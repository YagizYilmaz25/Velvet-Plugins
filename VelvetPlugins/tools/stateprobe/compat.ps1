# Real Windows test of one product against every version ever released:
#   compat.ps1 <id> <Dir> "<Bundle name>" <new vst3 folder>
# installs each old release, saves settings with it the way a DAW does, then opens all of them in the current
# release and in the new build and compares every parameter and the sound.
param($id, $dir, $name, $new)
$ErrorActionPreference = "Stop"
$repo = $env:GITHUB_REPOSITORY; $probe = (Resolve-Path "probe-build\Release\stateprobe.exe").Path
$bundle = "$env:CommonProgramFiles\VST3\$name.vst3"
function Setup($exe) {
  $p = Start-Process $exe -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/SP-" -PassThru
  if (-not $p.WaitForExit(240000)) { throw "$exe did not finish" }
}
function Probe($what) { $p = Start-Process $probe -ArgumentList $what -PassThru -NoNewWindow -RedirectStandardOutput "out-$([guid]::NewGuid()).txt"; $null = $p.Handle; $p }
$rels = gh api "repos/$repo/releases?per_page=100" | ConvertFrom-Json | Sort-Object { [int]($_.tag_name -split '\.')[2] }
$todo = [ordered]@{}
foreach ($r in $rels) {
  $names = $r.assets.name
  if ($names -contains "$dir-Setup.exe") {
    $v = "?"
    if ($names -contains "manifest.json") { gh release download $r.tag_name -R $repo -p manifest.json -O man.json --clobber; $v = ((Get-Content man.json -Raw -Encoding UTF8 | ConvertFrom-Json).products | Where-Object id -eq $id).version }
    $todo["$v"] = @($r.tag_name, "$dir-Setup.exe")
  } elseif ($names -contains "Velvet.Plugins.Setup.exe" -and -not ($names -contains "manifest.json")) { $todo["set-$($r.tag_name)"] = @($r.tag_name, "Velvet.Plugins.Setup.exe") }
}
Write-Host "$name released versions: $($todo.Keys -join ', ')"
New-Item -ItemType Directory states -Force | Out-Null
$saved = @()
foreach ($v in $todo.Keys) {
  $tag, $file = $todo[$v]
  gh release download $tag -R $repo -p $file -O "old.exe" --clobber
  if (Test-Path $bundle) { Remove-Item $bundle -Recurse -Force }
  Setup "old.exe"
  if (-not (Test-Path $bundle)) { Write-Host "  $v ($tag): product not in it"; continue }
  $p = Probe @("save", "`"$bundle`"", "`"s-$v`"", "8")
  if (-not $p.WaitForExit(120000)) { $p.Kill(); throw "save hangs with $v" }
  $n = (Get-ChildItem "s-$v\*.comp" -ErrorAction SilentlyContinue).Count
  Write-Host "  $v ($tag): exit $($p.ExitCode), $n saved settings"
  Get-ChildItem "s-$v" | ForEach-Object { Copy-Item $_.FullName "states\$v-$($_.Name)" }
  $saved += $v
}
# the version people have now is the last one installed; the new build next to it
$b = (Get-ChildItem $new -Recurse -Directory -Filter "$name.vst3" | Select-Object -First 1).FullName
Write-Host "new build: $b"
$jobs = @((Probe @("check", "`"$bundle`"", "states", "a", "1.5")), (Probe @("check", "`"$bundle`"", "states", "a2", "1.5")), (Probe @("check", "`"$b`"", "states", "b", "1.5")))
foreach ($p in $jobs) { if (-not $p.WaitForExit(1500000)) { $p.Kill(); throw "check hangs" }; if ($p.ExitCode -ne 0) { Write-Host "check exit $($p.ExitCode)" } }
Get-ChildItem out-*.txt | ForEach-Object { Get-Content $_ | Select-Object -Last 1 }
python compare.py "$name (settings from $($saved -join ', '))" states a b a2
exit $LASTEXITCODE
