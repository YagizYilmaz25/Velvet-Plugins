#!/bin/bash
# AmpRig and its optional capture pack on a real Mac, then every plugin: settings saved with the released version
# opened in the new one (VST3) and Apple's own check of the Audio Units.
#   pack_mac.sh <folder with the new .pkg files> <tag of the released version> <stateprobe>
set -uo pipefail
DIST="$1"; TAG="$2"; PROBE="$3"; FAILS=0; HERE="$(cd "$(dirname "$0")/../.." && pwd)"
check() { if eval "$1"; then echo "PASS  $2"; else echo "FAIL  $2"; FAILS=$((FAILS+1)); fi; }
CAP="/Library/Velvet Audio/Velvet Amp/Captures"; V3="/Library/Audio/Plug-Ins/VST3"; AU="/Library/Audio/Plug-Ins/Components"
inst() { sudo /usr/sbin/installer -pkg "$1" -target / >/dev/null; }
caps() { find "$CAP" -name '*.nam' 2>/dev/null | wc -l | tr -d ' '; }
hash_() { (cd "$CAP" 2>/dev/null && find . -name '*.nam' -print0 | sort -z | xargs -0 shasum | shasum); }
gh release download "$TAG" -R "$GITHUB_REPOSITORY" -p '*-mac.pkg' -D old --clobber; rm -f old/Velvet-Audio-Tumu-mac.pkg
ls -la "$DIST" | awk '{print $5, $9}'
echo "--- someone who has AmpRig with its captures updates"
inst old/VelvetAmp-mac.pkg; H="$(hash_)"
check '[ "$(caps)" = 231 ]' "released AmpRig brings 231 captures"
inst "$DIST/VelvetAmp-mac.pkg"
check '[ "$(caps)" = 231 ] && [ "$(hash_)" = "$H" ]' "after the update every capture is still there ($(caps))"
check '[ ! -e "/Library/Velvet Audio/Velvet Amp/.keep" ]' "no working copy left behind"
check '[ -f "$CAP/index.json" ] && [ -f "$CAP/COPYING.txt" ] && [ -f "$CAP/CREDITS.txt" ]' "with index, GPL text and credits"
check '[ -f "/Library/Application Support/Velvet Audio/Licenses/amp.txt" ]' "licence file installed"
inst "$DIST/VelvetAmpCaptures-mac.pkg"
check '[ "$(caps)" = 231 ] && [ "$(hash_)" = "$H" ]' "installing the pack on top changes no capture"
echo "--- a new computer"
sudo rm -rf "/Library/Velvet Audio/Velvet Amp" "$V3/Velvet Amp.vst3" "$AU/Velvet Amp.component" "/Library/Application Support/Velvet Audio/Products/"amp*.version
sudo pkgutil --forget com.velvetaudio.amp >/dev/null; sudo pkgutil --forget com.velvetaudio.ampcaps >/dev/null
inst "$DIST/VelvetAmp-mac.pkg"
check '[ -d "$V3/Velvet Amp.vst3" ] && [ ! -e "$CAP" ]' "AmpRig installs without any capture"
inst "$DIST/VelvetAmpCaptures-mac.pkg"
check '[ "$(caps)" = 231 ] && [ "$(hash_)" = "$H" ] && [ -f "$CAP/COPYING.txt" ]' "the pack brings the same files"
check '[ "$(cat "/Library/Application Support/Velvet Audio/Products/ampcaps.version")" = 1.0.0 ]' "pack version recorded"
inst "$DIST/VelvetAmp-mac.pkg"
check '[ "$(caps)" = 231 ]' "a later AmpRig update leaves the pack alone"
echo "--- every plugin: settings from $TAG in the new build"
for p in old/*-mac.pkg; do case "$p" in *Hub*) ;; *) inst "$p";; esac; done
mkdir -p rel; cp -R "$V3"/Velvet*.vst3 rel/
for p in "$DIST"/*-mac.pkg; do case "$p" in *Hub*|*Tumu*) ;; *) inst "$p";; esac; done
check '[ "$(caps)" = 231 ]' "captures in place"
one() {
  local n="$1" d; d="t/${1// /_}"; mkdir -p "$d"; local w=700; [ "$n" = "Velvet Amp" ] && w=2500; export PROBE_WAIT=$w
  "$PROBE" save "rel/$n.vst3" "$d/s" 6 >"$d/log" 2>&1 || echo "save exit $? $n"
  "$PROBE" check "rel/$n.vst3" "$d/s" "$d/a" 1.5 >>"$d/log" 2>&1; "$PROBE" check "rel/$n.vst3" "$d/s" "$d/a2" 1.5 >>"$d/log" 2>&1
  "$PROBE" check "$V3/$n.vst3" "$d/s" "$d/b" 1.5 >>"$d/log" 2>&1
  python3 "$HERE/tools/stateprobe/compare.py" "$n" "$d/s" "$d/a" "$d/b" "$d/a2" >"$d/result" 2>&1
}
export -f one; export PROBE V3 HERE
(cd rel && ls -d *.vst3 | sed 's/\.vst3$//') | tr '\n' '\0' | xargs -0 -n1 -P3 bash -c 'one "$1"' _
cat t/*/result; F=$(cat t/*/result | grep -c '^FAIL'); P=$(cat t/*/result | grep -c '^PASS'); check "[ $F = 0 ] && [ $P = 20 ]" "VST3: $P of 20 plugins open the released version's settings the same"
echo "--- Audio Units"
killall -9 AudioComponentRegistrar 2>/dev/null; sleep 3
for c in "$AU"/Velvet*.component; do
  read -r t s m < <(python3 - "$c/Contents/Info.plist" <<'P'
import plistlib, sys
a = plistlib.load(open(sys.argv[1], "rb"))["AudioComponents"][0]; print(a["type"], a["subtype"], a["manufacturer"])
P
)
  if auval -v "$t" "$s" "$m" >au.log 2>&1; then echo "PASS  AU $(basename "$c") ($t $s $m)"; else echo "FAIL  AU $(basename "$c") ($t $s $m)"; grep -iE "error|fail" au.log | head -4; FAILS=$((FAILS+1)); fi
done
[ $FAILS = 0 ] || { echo "FAILED: $FAILS checks"; exit 1; }
