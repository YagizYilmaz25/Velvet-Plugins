#!/bin/bash
# Publishes the files in <dist> as release <tag> of <repo>, with retries (REST API only).
# GitHub sometimes answers release creation with 403 "Resource not accessible by integration" or 5xx
# for a moment (seen in runs 35, 38, 39). We retry with backoff. The release is made as a draft,
# every file is uploaded (an existing file with the same name is replaced, so a rerun finishes the job),
# sizes are checked, and only then it is published and marked latest. Velvet Hub reads
# releases/latest, so it never sees a release whose files are not all there.
#   GH_TOKEN=... installer/publish_release.sh <repo> <tag> <title> <notes> <dist> [latest]
set -uo pipefail
REPO="$1"; TAG="$2"; TITLE="$3"; NOTES="$4"; DIST="$5"; LATEST="${6:-}"
TARGET="${TARGET_SHA:-}"

shopt -s nullglob
FILES=("$DIST"/*.exe "$DIST"/*.pkg "$DIST"/*.pdf)
[ -f "$DIST/manifest.json" ] || { echo "no manifest.json in $DIST"; exit 1; }
FILES+=("$DIST/manifest.json")          # manifest last

retry() {   # retry <tries> <cmd...>
  local n=1 max="$1"; shift
  until "$@"; do
    if [ "$n" -ge "$max" ]; then echo "giving up after $n tries: $*"; return 1; fi
    local wait=$(( n * n * 10 ))
    echo "try $n failed, waiting ${wait}s"; sleep "$wait"; n=$((n+1))
  done
}

release_id() {   # drafts are only visible in the list, not under /releases/tags/<tag>
  gh api "repos/$REPO/releases?per_page=100" --jq ".[] | select(.tag_name==\"$TAG\") | .id" 2>/dev/null | head -1
}

create() {
  RID=$(release_id)
  [ -n "$RID" ] && return 0
  local args=(-X POST "repos/$REPO/releases" -f tag_name="$TAG" -f name="$TITLE" -f body="$NOTES" -F draft=true)
  [ -n "$TARGET" ] && args+=(-f target_commitish="$TARGET")
  gh api "${args[@]}" --jq .id >/dev/null
  sleep 2
  RID=$(release_id)
  [ -n "$RID" ]
}

upload() {   # upload <file>: replace an asset with the same name
  local f="$1" name; name=$(basename "$f" | tr ' ' '.')   # GitHub turns spaces into dots
  local old; old=$(gh api "repos/$REPO/releases/$RID/assets?per_page=100" --jq ".[] | select(.name==\"$name\") | .id")
  for a in $old; do gh api -X DELETE "repos/$REPO/releases/assets/$a" >/dev/null || return 1; done
  local ct=application/octet-stream; [[ "$name" == *.json ]] && ct=application/json
  gh api -X POST "https://uploads.github.com/repos/$REPO/releases/$RID/assets?name=$name" \
     -H "Content-Type: $ct" --input "$f" --jq .size >/dev/null
}

RID=""
retry 6 create || exit 1
echo "release id $RID"
for f in "${FILES[@]}"; do
  echo "upload $(basename "$f")"
  retry 6 upload "$f" || exit 1
done

missing=0
sizes=$(gh api "repos/$REPO/releases/$RID/assets?per_page=100" --jq '.[] | "\(.name) \(.size) \(.state)"')
for f in "${FILES[@]}"; do
  name=$(basename "$f" | tr ' ' '.'); want=$(stat -c %s "$f")
  line=$(echo "$sizes" | awk -v n="$name" '$1==n')
  [ "$line" = "$name $want uploaded" ] || { echo "MISSING or wrong: $name want $want, got '${line:-none}'"; missing=1; }
done
[ $missing -eq 0 ] || exit 1

ml=false; [ "$LATEST" = "latest" ] && ml=true
retry 6 gh api -X PATCH "repos/$REPO/releases/$RID" -F draft=false -f make_latest="$ml" --jq .html_url || exit 1
echo "published $REPO $TAG (${#FILES[@]} files)"
