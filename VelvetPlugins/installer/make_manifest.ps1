# Writes dist\manifest.json for Velvet Hub from installer\versions.json and the built Setup files.
param([string]$Tag, [string]$Repo = "YagizYilmaz25/Velvet-Audio")
$ErrorActionPreference = "Stop"
$versions = Get-Content "$PSScriptRoot\versions.json" -Raw | ConvertFrom-Json
$dirs = @{ reverb="VelvetReverb"; eq="VelvetEQ"; halftime="VelvetHalfTime"; sidechain="VelvetSidechain"; delay="VelvetDelay";
           chorus="VelvetChorus"; sampler="VelvetSampler"; layer="VelvetLayer"; piano="VelvetPiano"; drive="VelvetDrive"; amp="VelvetAmp"; drummer="VelvetDrummer"; mixdoc="VelvetMixDoc" }
$base = "https://github.com/$Repo/releases/download/$Tag/"
$dist = Join-Path $PSScriptRoot "..\dist"
$products = @()
foreach ($id in $dirs.Keys | Sort-Object) {
    $file = Join-Path $dist ($dirs[$id] + "-Setup.exe")
    $products += [ordered]@{
        id      = $id
        version = $versions.$id
        url     = $base + $dirs[$id] + "-Setup.exe"
        size    = (Get-Item $file).Length
        sha256  = (Get-FileHash $file -Algorithm SHA256).Hash.ToLower()
    }
}
$manifest = [ordered]@{
    release  = $Tag
    hub      = [ordered]@{ version = $versions.hub; url = $base + "Velvet-Hub-Setup.exe" }
    products = $products
}
$manifest | ConvertTo-Json -Depth 5 | Set-Content (Join-Path $dist "manifest.json") -Encoding utf8NoBOM
Get-Content (Join-Path $dist "manifest.json")
