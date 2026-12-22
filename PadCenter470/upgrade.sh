#!/bin/bash
# Paired upgrade for the verified local 0.1 build. No change to LaunchAgent or LaunchDaemon plists.
set -euo pipefail
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
umask 077
cd "$(dirname "$0")"
oldapp=b28c495f1f5faececc7dc241c82cb4d100f0ab9398a814250d402f8bb02e2ae0
oldsvc=c8cf92019e0150240f2ea46720449088436139ba6a2e0866aeafc3f253817a1b
newapp=__CLIENT__
newsvc=__SERVICE__
srv=local.unixnu470.padpower
dst=/Library/PrivilegedHelperTools/PadPower470
daemon=/Library/LaunchDaemons/$srv.plist
check(){
    [[ -f "$1" && ! -L "$1" && "$(/usr/bin/shasum -a 256 "$1" | /usr/bin/awk '{print $1}')" == "$2" ]]
}
if [[ $EUID == 0 ]]; then
    [[ ${1:-} == service && ${SUDO_UID:-0} -gt 0 ]]
    check "$daemon" 388dd489fdcc5227b50baa7701728f80e0856590ca65ef613f8b07e7ee7e7695
    [[ $(stat -f %u "$daemon") == 0 && $(stat -f %u "$dst") == 0 ]]
    check "$dst" "$oldsvc"
    check PadPower470 "$newsvc"
    tmp=$(mktemp -d /Library/PrivilegedHelperTools/PadPower470.previous.XXXXXX)
    install -m 755 -o root -g wheel PadPower470 "$tmp/new"
    install -m 755 -o root -g wheel "$dst" "$tmp/PadPower470"
    check "$tmp/new" "$newsvc"
    check "$tmp/PadPower470" "$oldsvc"
    codesign --verify --strict "$tmp/new"
    launchctl print "system/$srv" >/dev/null
    recover(){
        if ! check "$dst" "$oldsvc"; then
            launchctl bootout "system/$srv" 2>/dev/null || true
            install -o root -g wheel -m 755 "$tmp/PadPower470" "$dst"
        fi
        launchctl print "system/$srv" >/dev/null 2>&1 || launchctl bootstrap system "$daemon"
    }
    launchctl bootout "system/$srv"
    trap recover EXIT
    mv -f "$tmp/new" "$dst"
    check "$dst" "$newsvc"
    launchctl bootstrap system "$daemon"
    launchctl print "system/$srv" >/dev/null
    trap - EXIT
    echo "Service backup $tmp"
    exit 0
fi

[[ $# == 0 && "$EUID" == $(stat -f %u /dev/console) && $(id -un) == unixnu ]]
[[ $(sysctl -n kern.tb710fu_power_mode) == 0 ]]
shasum -a 256 -c SHA256SUMS
base="$HOME/Library/Application Support/PadCenter470"
job=local.unixnu470.padcenter
app="$base/PadCenter470.app"
binary=Contents/MacOS/PadCenter470
scope=gui/$EUID
plist="$HOME/Library/LaunchAgents/$job.plist"
[[ ! -L "$app" && ! -L "$base" && ! -L "$plist" ]]
[[ $(plutil -extract ProgramArguments.0 raw "$plist") == "$app/$binary" ]]
check "$app/$binary" "$oldapp"
check "$dst" "$oldsvc"
check PadPower470 "$newsvc"
check PadCenter470.app/$binary "$newapp"
codesign --verify --strict PadPower470
codesign --verify --strict PadCenter470.app
launchctl print "$scope/$job" >/dev/null
tmp=$(mktemp -d "$base/Previous.XXXXXX")
ditto PadCenter470.app "$tmp/Next.app"
check "$tmp/Next.app/$binary" "$newapp"
codesign --verify --strict "$tmp/Next.app"
printf '%s\n' "READY $tmp" > ui-status
sudo -k
# Validate once while the old UI is running and input focus is in this terminal.
sudo -p 'PadPower470 Update Password: ' -v
rollback(){
    sudo -k
    if [[ -d "$tmp/PadCenter470.app" ]] && ! check "$dst" "$newsvc"; then
        launchctl bootout "$scope/$job" 2>/dev/null || true
        if [[ -d "$app" ]];then mv "$app" "$tmp/Failed.app";fi
        mv "$tmp/PadCenter470.app" "$app"
    fi
    launchctl print "$scope/$job" >/dev/null 2>&1 || launchctl bootstrap "$scope" "$plist"
    echo 'Verify app and service before retrying' >> ui-status
}
trap rollback EXIT
launchctl bootout "$scope/$job"
sleep 1
mv "$app" "$tmp/PadCenter470.app"
mv "$tmp/Next.app" "$app"
launchctl bootstrap "$scope" "$plist"
sleep 4
launchctl print "$scope/$job" | grep 'state = running' >/dev/null
check "$app/$binary" "$newapp"
echo 'CLIENT_OK' >> ui-status
sudo -n /bin/bash ./upgrade.sh service >> ui-status
sudo -k
check "$dst" "$newsvc"
trap - EXIT
echo 'PAIR_OK' | tee -a ui-status
