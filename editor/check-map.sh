#!/bin/bash
# Linux, CMake Unix Makefiles, stock game build under build/
set -eu
cd "$(dirname "$0")/.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd build
objects=CMakeFiles/carworld.dir
# Reuse native objects and their original linked libraries without SDLMain's entry point.
read -ra libs <<< "$(sed 's/^.* -o carworld  *//;s/-Wl,--dependency-file=[^ ]* //' "$objects/link.txt")"

c++ -O2 -std=c++17 -I../src -I../out/libs/usr/include ../editor/map-probe.cpp \
  "$objects"/src/{CarWorld,CarWorldClasses,CWCamera,CWVehicle,H_*,Tacho,WorldBlock}.cpp.o \
  -Wl,--disable-new-dtags "${libs[@]}" -o "$tmp/probe"
cd "$tmp"
export SDL_VIDEO_DRIVER=offscreen QT_QPA_PLATFORM=offscreen
if [[ -n ${WORLD:-} ]]; then
  ./probe "$WORLD/landscape.txt" "$root/data/Vehicles/ferrari.vhc" ${RENDER:+render}
  exit
fi
status=0
for tile in "${@:-125}"; do
  "$root/build/studio/studio" --map-export "$root/pack/Valdora.cwmap" "$tmp/map-$tile" "$tile"
  ./probe "$tmp/map-$tile/landscape.txt" "$root/data/Vehicles/ferrari.vhc" ${RENDER:+render} || status=1
done
exit "$status"
