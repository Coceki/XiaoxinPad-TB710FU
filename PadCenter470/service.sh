#!/bin/bash
# Optional, invoked explicitly with sudo after user install. Only the fixed board OID is writable.
set -euo pipefail
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
cd "$(dirname "$0")"
[[ $EUID == 0 ]] || { echo '需要管理员授权';exit 77; }
job=local.unixnu470.padpower
dst=/Library/PrivilegedHelperTools/PadPower470
plist=/Library/LaunchDaemons/$job.plist
case "${1:-}" in
install)
  [[ ! -e "$dst" && ! -L "$dst" && ! -e "$plist" && ! -L "$plist" ]] || { echo '存在旧服务，请先确认并停用旧版';exit 1; }
  shasum -a 256 -c SHA256SUMS
  codesign --verify --strict --verbose=2 PadPower470
  codesign --verify --strict --verbose=2 PadCenter470.app
  plutil -lint "$job.plist"
  sysctl -n kern.tb710fu_power_mode >/dev/null
  if launchctl print system/com.tb710fu.power-mode >/dev/null 2>&1; then echo "上游电源服务正在运行，暂不并用";exit 1;fi
  [[ -d /Library/PrivilegedHelperTools ]] || install -d -o root -g wheel -m 755 /Library/PrivilegedHelperTools
  install -o root -g wheel -m 755 PadPower470 "$dst"
  install -o root -g wheel -m 644 "$job.plist" "$plist"
  codesign --verify --strict "$dst"
  launchctl bootstrap system "$plist"
  echo "已注册按需启动的性能服务。请在小新菜单测试。"
  ;;
remove)
  if launchctl print "system/$job" >/dev/null 2>&1; then launchctl bootout "system/$job";fi
  dest=$(mktemp -d /Library/PrivilegedHelperTools/PadPower470.retired.XXXXXX)
  if [[ -f "$plist" ]]; then mv "$plist" "$dest/";fi
  if [[ -f "$dst" ]]; then mv "$dst" "$dest/";fi
  echo "已停用服务并保存到 $dest"
  ;;
*) echo 'sudo bash service.sh install | remove';exit 64;;
esac
