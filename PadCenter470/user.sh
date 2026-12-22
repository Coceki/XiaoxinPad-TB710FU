#!/bin/bash
# Run manually as the macOS desktop user. No root and no changes to disk layout.
set -euo pipefail
cd "$(dirname "$0")"
[[ $EUID != 0 && $(/usr/bin/id -u) == $(/usr/bin/stat -f %u /dev/console) ]] || exit 77
scope="gui/$EUID"
agents="$HOME/Library/LaunchAgents"
base="$HOME/Library/Application Support/PadCenter470"
job=local.unixnu470.padcenter
legacy=local.unixnu470.sensors
old="$agents/$legacy.plist"
save="$base/Sensors470.saved"
plist="$agents/$job.plist"
app="$base/PadCenter470.app"
restore() {
  if [[ -f "$save" && ! -e "$old" ]]; then
    mv "$save" "$old"
    launchctl bootstrap "$scope" "$old" || echo "请重新登录恢复原助手"
  fi
}
case "${1:-}" in
install)
  shasum -a 256 -c SHA256SUMS
  codesign --verify --strict --verbose=2 PadCenter470.app
  [[ ! -e "$app" && ! -e "$plist" && ! -e "$save" ]] || { echo "已有安装或备份，先核对并回退"; exit 1; }
  if pgrep -x OPDTouchControl >/dev/null; then echo "请先退出 OPDTouchControl";exit 1;fi
  mkdir -p "$agents" "$base"
  ditto PadCenter470.app "$app"
  codesign --verify --strict "$app"
  plutil -create xml1 "$plist"
  plutil -insert Label -string "$job" "$plist"
  plutil -insert ProgramArguments -array "$plist"
  plutil -insert ProgramArguments.0 -string "$app/Contents/MacOS/PadCenter470" "$plist"
  plutil -insert ProgramArguments.1 -string background "$plist"
  plutil -insert RunAtLoad -bool YES "$plist"
  plutil -insert LimitLoadToSessionType -string Aqua "$plist"
  plutil -lint "$plist"
  if [[ -f "$old" ]]; then
    [[ "$(plutil -extract Label raw "$old")" == "$legacy" ]]
    if launchctl print "$scope/$legacy" >/dev/null 2>&1;then launchctl bootout "$scope/$legacy";fi
    mv "$old" "$save"
  fi
  if launchctl bootstrap "$scope" "$plist" && sleep 3 && launchctl print "$scope/$job" | grep 'state = running' >/dev/null; then
    echo '小新控制中心已启动，请点菜单栏的小新图标'
  else
    launchctl bootout "$scope/$job" 2>/dev/null || true
    mv "$plist" "$base/failed-$(date +%s).plist"
    restore
    echo "启动失败，已尝试恢复旧助手。请运行 bash user.sh remove 收起本次副本。"
    exit 1
  fi
  ;;
remove)
  if launchctl print "$scope/$job" >/dev/null 2>&1;then launchctl bootout "$scope/$job";fi
  backup=$(mktemp -d "$base/retired.XXXXXX")
  if [[ -f "$plist" ]]; then mv "$plist" "$backup/"; fi
  if [[ -d "$app" ]]; then mv "$app" "$backup/"; fi
  restore
  echo "已停用本用户的控制中心，副本保存在 $backup"
  ;;
*) echo "bash user.sh install | remove"; exit 64;;
esac
