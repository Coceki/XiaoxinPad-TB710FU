#!/usr/bin/env bash
set -eu
src=${1:?provide upstream source directory}
tmp=$(mktemp -d)
trap 'rm -f "$tmp/center" "$tmp/rate"; rmdir "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -I"$src/package/Tb710fuInput" -I"$src/tools/tb710fu-touch-suite/OPDTouchControl" PadCenter470/test.cpp -o "$tmp/center"
"$tmp/center"
"${CXX:-c++}" -std=c++17 patches/rate/test-rate470.cpp -o "$tmp/rate"
"$tmp/rate"
