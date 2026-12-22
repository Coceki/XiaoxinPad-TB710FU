#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export LD_LIBRARY_PATH="$HOME/metal-tools/darwin/lib:/opt/unixnu-linux/CommandLineTools/usr/libdispatch/lib"
cc="$HOME/metal-tools/local-bin/clang++"
test -x "$cc"
sign=( "$HOME"/metal-tools/apple-codesign-*/rcodesign )
out="$PWD/../artifacts/start470/center2"
tmp=$(mktemp -d)
printf 'Build in %s\n' "$tmp"
src=../source
inc=(-I"$src/package/Tb710fuInput" -I"$src/tools/tb710fu-touch-suite/OPDTouchControl")
flags=(-target arm64-apple-macos15.0 -O2 -std=c++17 -fblocks -Wall -Wextra -Wno-unused-parameter -Wno-fuse-ld-path)
app="$tmp/PadCenter470.app"
mac="$app/Contents/MacOS"
mkdir -p "$mac" "$out"
"$cc" "${flags[@]}" "${inc[@]}" -fobjc-arc PadCenter.mm -framework AppKit -framework CoreGraphics -framework QuartzCore -framework IOKit -framework Foundation -framework CoreFoundation -o "$mac/PadCenter470"
echo 'Compiled AppKit and HID client'
if [[ "${1:-}" == check ]];then
  echo "Verifying native tests and signed binaries only"
fi
python3 -B package.py info "$tmp" "$out"
"${sign[0]}" sign --digest sha256 "$app"
python3 -B package.py pin "$tmp" "$out"
"$cc" "${flags[@]}" "${inc[@]}" -I"$tmp" PowerService.cpp -o "$tmp/PadPower470"
"${sign[0]}" sign --digest sha256 --binary-identifier local.unixnu470.padpower "$tmp/PadPower470"
for f in "$mac/PadCenter470" "$tmp/PadPower470"; do
  file "$f"
  llvm-objdump --macho --dylibs-used "$f" > "$tmp/$(basename "$f").libs"
  grep -q '/usr/lib/libSystem' "$tmp/$(basename "$f").libs"
done
g++ -Wall -Wextra -std=c++17 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie "${inc[@]}" test.cpp -o "$tmp/test"
UBSAN_OPTIONS=halt_on_error=1 "$tmp/test" | tee "$out/tests.txt"
python3 -B package.py verify "$tmp" "$out"
if [[ "${1:-}" != check ]]; then
    bash -n user.sh
    bash -n service.sh
    bash -n terminal-pattern.sh
    bash terminal-pattern.sh selftest > "$tmp/pattern.txt"
    test "$(grep -o 'XIAOXIN 470' "$tmp/pattern.txt" | wc -l)" -eq 1030
    python3 -B package.py archive "$tmp" "$out"
fi
