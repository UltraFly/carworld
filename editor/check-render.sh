#!/bin/bash
# Linux with SDL3 offscreen video and Mesa. Run with a normal desktop user's SDL device access.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
for r in 1 2 3 4; do
 for v in kafka murasama rangerover bmw ferrari; do
  dir="$r-$v"
  mkdir "$dir"
  (
   cd "$dir"
   echo 'set gl_use_opt 1' >carworld.cfg
   status=0
   limit=5
   if [[ $v == ferrari ]]; then limit=12; fi
   SDL_VIDEO_DRIVER=offscreen timeout -k 6s "$limit" "$root/build/carworld" \
     --vehicle "$root/data/Vehicles/$v.vhc" --landscape "$root/pack/terrain/$r/landscape.txt" \
     >output.txt 2>&1 || status=$?
   if [[ $status != 124 ]] || ! grep -q 'resize:' log.txt || ! grep -Fq "$v.png" log.txt ||
      ! grep -Fq "$v-wheel" log.txt || ! grep -Fq "/terrain/$r/CWRoad.png" log.txt ||
      ! grep -q 'terminated' log.txt; then
    cat output.txt log.txt
    exit 1
   fi
   echo "$dir loaded"
  )
 done
done
