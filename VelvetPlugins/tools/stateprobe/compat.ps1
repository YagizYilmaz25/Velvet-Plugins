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
# products that can load the user's own file: which setting holds its path
$files = @{ sampler = @("samplePath", "sample.wav"); drive = @("userIR", "cab.wav"); amp = @("userIR", "cab.wav") }[$id]
if ($files) { python withfile.py make "$env:RUNNER_TEMP\probe files" }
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
  if ($files -and $n -gt 0) {   # the old version opens the user's file and saves again, as it would in a project
    $one = Join-Path (Get-Location) "f-$v"; New-Item -ItemType Directory $one -Force | Out-Null
    foreach ($k in (Get-ChildItem "s-$v\*.comp" | Select-Object -First 2)) {
      python withfile.py put $k.FullName "$one\file$($k.Name)" $files[0] "$env:RUNNER_TEMP\probe files\$($files[1])"
      if ($LASTEXITCODE -ne 0) { Write-Host "    $v keeps its settings in another form, file case skipped"; continue }
      Copy-Item ($k.FullName -replace 'comp$', 'ctrl') "$one\file$($k.BaseName).ctrl"
    }
    $p = Probe @("check", "`"$bundle`"", "`"$one`"", "`"$one-out`"", "0.2")
    if (-not $p.WaitForExit(120000)) { $p.Kill(); throw "opening a file hangs with $v" }
    foreach ($k in Get-ChildItem "$one-out\*.re.comp") {
      $b0 = $k.Name -replace '\.re\.comp$', ''
      Copy-Item $k.FullName "states\$v-$b0.comp"; Copy-Item "$one\$b0.ctrl" "states\$v-$b0.ctrl"
      if ($id -eq "sampler") {   # the file is gone, only the copy inside the project is left
        python withfile.py put $k.FullName "states\$v-gone$b0.comp" $files[0] "C:\not here\sample.wav"; Copy-Item "$one\$b0.ctrl" "states\$v-gone$b0.ctrl"
      }
    }
    Write-Host "    with the user's own file: $((Get-ChildItem "$one-out\*.re.comp").Count), $([int]((Get-ChildItem "$one-out\*.re.comp" | Measure-Object Length -Maximum).Maximum / 1KB)) KB"
  }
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
