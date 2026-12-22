#!/usr/bin/env bash
# Linux smoke test for a networking build with SDL's offscreen driver.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
game=$(realpath "${1:-$root/build/carworld}")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
ln -s "$root/data" data
ln -s "$root/data/Vehicles" "my vehicles"
ln -s "$root/data/Landscape" "my landscape"
touch carworld.cfg

reject() {
    local expected=$1
    shift
    local status=0
    timeout -k 2 5 "$game" "$@" >output 2>&1 || status=$?
    [[ $status == 1 ]] && grep -Fq -- "$expected" output || { cat output; exit 1; }
}
reject --vehicle --vehicle
reject --landscape --landscape -f
reject missing.vhc --vehicle missing.vhc
reject missing.txt --landscape missing.txt
reject 'server port' -server 65536
echo 'Invalid arguments rejected'

server() {
    local port=$1
    shift
    local status=0
    timeout -k 2 3 "$game" "$@" >output 2>&1 || status=$?
    [[ $status == 124 ]] && grep -Fq "server listening on UDP port $port." output &&
        grep -Fq "$work/my landscape/landscape.txt" output || { cat output; exit 1; }
    echo "Server port $port passed"
}
server 12000 -server --landscape "my landscape/landscape.txt" --vehicle "my vehicles/truck.vhc"
server 23145 --vehicle "my vehicles/truck.vhc" -server 23145 --landscape "my landscape/landscape.txt"

client() {
    local vehicle=$1 landscape=$2
    shift 2
    local status=0
    SDL_VIDEO_DRIVER=offscreen timeout -k 10 "${CW_TEST_SECONDS:-10}" "$game" "$@" >output 2>&1 || status=$?
    [[ $status == 124 ]] && grep -Fq 'resize:' log.txt && grep -Fq 'terminated' log.txt &&
        grep -Fq "$vehicle/truck.off" log.txt && grep -Fq "$vehicle/Wheel.off" log.txt &&
        grep -Fq "$vehicle/truck.png" log.txt && grep -Fq "$landscape/PeterDriving/" log.txt &&
        grep -Fq "$landscape/CWRoad.png" log.txt && grep -Fq "$landscape/Background.png" log.txt ||
        { cat output log.txt; exit 1; }
    echo "Client passed: $*"
}
client data/Vehicles data/Landscape
client "$work/my vehicles" data/Landscape --vehicle "my vehicles/truck.vhc"
client data/Vehicles "$work/my landscape" --landscape "$work/my landscape/landscape.txt"
client "$work/my vehicles" "$work/my landscape" -f --landscape "my landscape/landscape.txt" --vehicle "$work/my vehicles/truck.vhc"
