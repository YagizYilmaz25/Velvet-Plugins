#!/bin/bash
# Builds one macOS installer package (.pkg) per Velvet product, plus the Hub and an all-in-one package.
# Run from VelvetPlugins/ after `cmake --build build --config Release` on macOS.
#   installer/mac/make_pkgs.sh <outdir>
# Layout installed by every product package:
#   /Library/Audio/Plug-Ins/VST3/<Name>.vst3        (plugins)
#   /Library/Audio/Plug-Ins/Components/<Name>.component (plugins, AU)
#   /Applications/<Name>.app                        (Amp standalone, Drummer, Lens, Hub)
#   /Library/Velvet Audio/...                       (Piano samples, the optional capture pack)
#   /Library/Application Support/Velvet Audio/Licenses/<id>.txt
#   /Library/Application Support/Velvet Audio/Products/<id>.version  (read by Velvet Hub)
set -euo pipefail

OUT="${1:-dist-mac}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
WORK="$(mktemp -d)"
VERSIONS="installer/versions.json"

ver() { python3 -c "import json,sys;print(json.load(open('$VERSIONS')).get('$1',''))"; }

# id  Dir  "Product Name"  kind(plugin|app|amp)
PRODUCTS=(
  "reverb    VelvetReverb    Velvet Reverb    plugin"
  "eq        VelvetEQ        Velvet EQ        plugin"
  "halftime  VelvetHalfTime  Velvet HalfTime  plugin"
  "sidechain VelvetSidechain Velvet Sidechain plugin"
  "delay     VelvetDelay     Velvet Delay     plugin"
  "chorus    VelvetChorus    Velvet Chorus    plugin"
  "sampler   VelvetSampler   Velvet Sampler   plugin"
  "layer     VelvetLayer     Velvet Layer     plugin"
  "piano     VelvetPiano     Velvet Piano     plugin"
  "synth     VelvetSynth     Velvet Synth     plugin"
  "drive     VelvetDrive     Velvet Drive     plugin"
  "vox       VelvetVox       Velvet Vox       plugin"
  "rewind    VelvetRewind    Velvet Rewind    plugin"
  "comp      VelvetComp      Velvet Comp      plugin"
  "limit     VelvetLimit     Velvet Limit     plugin"
  "lofi      VelvetLofi      Velvet Lofi      plugin"
  "bass808   Velvet808       Velvet 808       plugin"
  "tune      VelvetTune      Velvet Tune      plugin"
  "ud        VelvetUd        Velvet Ud        plugin"
  "amp       VelvetAmp       Velvet Amp       amp"
  "drummer   VelvetDrummer   Velvet Drummer   app"
  "mixdoc    VelvetLens      Velvet Lens      app"
  "ampcaps   VelvetAmpCaptures  Velvet Amp Captures  data"
)

# pkgbuild marks bundles "relocatable" by default: macOS would then install over any copy with the
# same bundle id found elsewhere (e.g. a build folder) instead of the path we chose. Turn it off.
make_component_plist() {
  local root="$1" plist="$2"
  pkgbuild --analyze --root "$root" "$plist" >/dev/null
  /usr/libexec/PlistBuddy -c "Print" "$plist" >/dev/null 2>&1 || return 0
  local i=0
  while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" >/dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$plist" >/dev/null 2>&1 || true
    /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
    /usr/libexec/PlistBuddy -c "Delete :$i:BundleOverwriteAction" "$plist" >/dev/null 2>&1 || true
    /usr/libexec/PlistBuddy -c "Add :$i:BundleOverwriteAction string upgrade" "$plist"
    i=$((i+1))
  done
}

# unsigned builds still need an (ad-hoc) signature to run on Apple Silicon
adhoc_sign() { codesign --force --deep --sign - "$1" >/dev/null 2>&1 || true; }

copy_bundle() { mkdir -p "$2"; ditto "$1" "$2/$(basename "$1")"; adhoc_sign "$2/$(basename "$1")"; }

build_pkg() {   # id version root outfile
  local id="$1" v="$2" root="$3" out="$4"
  local plist="$WORK/$id.plist" extra=()
  if [ "$id" != "ampcaps" ]; then   # (the capture pack is plain files, no bundles)
    make_component_plist "$root" "$plist"
    echo "    relocatable: $(/usr/libexec/PlistBuddy -c "Print :0:BundleIsRelocatable" "$plist")"
    extra+=(--component-plist "$plist")
  fi
  if [ -d "installer/mac/scripts-$id" ]; then extra+=(--scripts "installer/mac/scripts-$id"); fi
  pkgbuild --root "$root" ${extra[@]+"${extra[@]}"} --identifier "com.velvetaudio.$id" \
           --version "$v" --install-location / --ownership recommended "$out" >/dev/null
  echo "  $(basename "$out")  ($(du -h "$out" | cut -f1))"
}

ALL_PKGS=()
for line in "${PRODUCTS[@]}"; do
  id=$(echo "$line" | awk '{print $1}')
  dir=$(echo "$line" | awk '{print $2}')
  kind=$(echo "$line" | awk '{print $NF}')
  name=$(echo "$line" | awk '{ $1=""; $2=""; $NF=""; sub(/^ +/, ""); sub(/ +$/, ""); print }')
  v=$(ver "$id")
  if [ -z "$v" ]; then echo "  skip $id (not in versions.json yet)"; continue; fi
  art="build/$dir/${dir}_artefacts/Release"
  root="$WORK/root-$id"
  mkdir -p "$root"

  case "$kind" in
    plugin|amp)
      copy_bundle "$art/VST3/$name.vst3"     "$root/Library/Audio/Plug-Ins/VST3"
      copy_bundle "$art/AU/$name.component"  "$root/Library/Audio/Plug-Ins/Components"
      ;;
  esac
  if [ "$kind" = "amp" ]; then
    copy_bundle "$art/Standalone/$name.app" "$root/Applications"
  fi
  if [ "$kind" = "data" ]; then
    mkdir -p "$root/Library/Velvet Audio/Velvet Amp/Captures"
    ditto "$dir" "$root/Library/Velvet Audio/Velvet Amp/Captures"
  else
    mkdir -p "$root/Library/Application Support/Velvet Audio/Licenses"
    cp installer/LICENCES.txt "$root/Library/Application Support/Velvet Audio/Licenses/$id.txt"
  fi
  if [ "$kind" = "app" ]; then
    copy_bundle "$art/$name.app" "$root/Applications"
  fi
  if [ "$id" = "piano" ]; then
    mkdir -p "$root/Library/Velvet Audio/Velvet Piano"
    ditto "VelvetPiano/PianoData" "$root/Library/Velvet Audio/Velvet Piano"
  fi
  mkdir -p "$root/Library/Application Support/Velvet Audio/Products"
  printf '%s' "$v" > "$root/Library/Application Support/Velvet Audio/Products/$id.version"

  out="$OUT/$dir-mac.pkg"
  build_pkg "$id" "$v" "$root" "$out"
  if [ "$kind" != "data" ]; then ALL_PKGS+=("$out"); fi   # the capture pack stays a separate download
done

# Velvet Hub
hv=$(ver hub)
root="$WORK/root-hub"
copy_bundle "build/VelvetHub/VelvetHub_artefacts/Release/Velvet Hub.app" "$root/Applications"
mkdir -p "$root/Library/Application Support/Velvet Audio/Licenses"
cp installer/LICENCES.txt "$root/Library/Application Support/Velvet Audio/Licenses/hub.txt"
build_pkg hub "$hv" "$root" "$OUT/Velvet-Hub-mac.pkg"

# All-in-one: every product + the Hub in one installer
args=()
for p in "${ALL_PKGS[@]}" "$OUT/Velvet-Hub-mac.pkg"; do args+=(--package "$p"); done
productbuild "${args[@]}" "$OUT/Velvet-Audio-Tumu-mac.pkg" >/dev/null
echo "  Velvet-Audio-Tumu-mac.pkg  ($(du -h "$OUT/Velvet-Audio-Tumu-mac.pkg" | cut -f1))"

rm -rf "$WORK"
