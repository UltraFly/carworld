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

c++ -std=c++17 -I../src -I../out/libs/usr/include ../editor/probe.cpp \
  "$objects"/src/{CarWorld,CarWorldClasses,CWCamera,CWVehicle,H_*,Tacho,WorldBlock}.cpp.o \
  -Wl,--disable-new-dtags "${libs[@]}" -o "$tmp/probe"
cd "$tmp"
for road in 1 2 3 4; do
 for car in kafka murasama rangerover bmw ferrari; do
  echo "Route $road / vehicle $car"
  ./probe "$root/pack/terrain/$road/landscape.txt" "$root/data/Vehicles/$car.vhc"
 done
done
