#!/bin/bash
# Non-private fixture. Only writes ANSI patterns to the current terminal.
set -eu
export LC_ALL=C
[[ -t 1 || ${1:-} == selftest ]] || exit 64
reset_screen() { printf '\033[0m\033[?25h\033[?1049l'; }
trap reset_screen EXIT
trap 'exit 130' INT TERM HUP
printf '\033[?1049h\033[?25l'
line(){
  local v=$1
  printf '\033[0;3%dm%04d | A1B2C3D4 | %-16s | 0123456789 | ######## | ...... | %04d\033[0m' "$((2+v%6))" "$v" "XIAOXIN 470" "$v"
}
pause_test() {
  [[ ${1:-} == selftest ]] || sleep 5
}
mode=${1:-}
case "$mode" in
 ""|selftest) ;;
 *) exit 64;;
esac
printf '\033[2J\033[HSTEP 1 / STATIC     80 x 24 minimum\r\n'
for ((i=1;i<=20;i++)); do line "$i"; printf '\r\n'; done
pause_test "$mode"
printf '\033[1;1HSTEP 2 / PARTIAL    only even rows should change'
for ((i=2;i<=20;i+=2)); do printf '\033[%d;1H' "$((i+1))"; line "$((i+100))"; done
pause_test "$mode"
printf '\033[2J\033[HSTEP 3 / SCROLL\r\n'
for ((i=1;i<=1000;i++)); do
  line "$i";printf '\r\n'
  if [[ "$mode" != selftest && $((i%25)) == 0 ]]; then sleep 0.1; fi
done
printf 'STEP 4 / RESIZE OR COVER THE WINDOW  (12 s)'
if [[ "$mode" != selftest ]]; then sleep 12; fi
