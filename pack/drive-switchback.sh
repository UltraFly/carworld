#!/bin/sh
# Keep game settings and logs in a private working directory.
set -eu
pack=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
game="$pack/../build/carworld"
if [ ! -x "$game" ]; then
    echo "Build CarWorld in $pack/../build first." >&2
    exit 1
fi
session=$(mktemp -d)
trap 'rm -rf -- "$session"' EXIT
cd "$session"
touch carworld.cfg
"$game" --vehicle "$pack/../data/Vehicles/kafka.vhc" --landscape "$pack/terrain/1/landscape.txt"
