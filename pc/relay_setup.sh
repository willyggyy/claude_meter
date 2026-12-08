#!/usr/bin/env bash
# relay_setup.sh：讓一台「一直開著」的 Linux 小電腦（樹莓派、舊筆電、NAS…）幫顯示器抓用量
#
# 筆電關機或睡覺時，顯示器還是會一直更新。原理：
#   這台小電腦裝官方的 Claude Code 並登入你的帳號（Anthropic 自己的登入流程），
#   claude_meter.py 在背景跑，用 WiFi 把用量送給顯示器（顯示器要開 WiFi 模式、在同一個網路）。
#
# 用法（在小電腦上，跟 claude_meter.py 放在同一個資料夾）：
#   bash relay_setup.sh            檢查 + 安裝成開機自動執行的服務
#   bash relay_setup.sh --remove   移除服務
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
UNIT="$HOME/.config/systemd/user/claude-meter.service"

if [[ "${1:-}" == "--remove" ]]; then
  systemctl --user disable --now claude-meter.service 2>/dev/null || true
  rm -f "$UNIT"
  systemctl --user daemon-reload
  echo "已移除 claude-meter 服務"
  exit 0
fi

echo "== 1/4 檢查 Python 和 pyserial"
command -v python3 >/dev/null || { echo "沒有 python3：sudo apt install python3"; exit 1; }
if ! python3 -c "import serial" 2>/dev/null; then
  echo "安裝 pyserial…"
  sudo apt-get install -y python3-serial 2>/dev/null || python3 -m pip install --user pyserial
fi

echo "== 2/4 檢查 Claude Code"
CLAUDE="$(command -v claude || true)"
[[ -z "$CLAUDE" && -x "$HOME/.local/bin/claude" ]] && CLAUDE="$HOME/.local/bin/claude"
if [[ -z "$CLAUDE" ]]; then
  echo "這台還沒有 Claude Code。先用官方安裝方式裝好："
  echo "  curl -fsSL https://claude.ai/install.sh | bash"
  echo "裝好後再跑一次這個腳本。"
  exit 1
fi

echo "== 3/4 檢查登入"
CRED="${CLAUDE_CONFIG_DIR:-$HOME/.claude}/.credentials.json"
if [[ ! -f "$CRED" ]]; then
  echo "Claude Code 還沒登入。請執行：  claude"
  echo "  進去後輸入 /login，選 Claude 帳號登入；它會給你一個網址，用手機或電腦打開登入，"
  echo "  再把畫面上的代碼貼回來。登入好後輸入 /exit，再跑一次這個腳本。"
  exit 1
fi
python3 "$DIR/claude_meter.py" --diagnose --no-usb | sed 's/^/   /'

echo "== 4/4 安裝成背景服務（開機自動執行、掛掉自動重開）"
mkdir -p "$(dirname "$UNIT")"
cat > "$UNIT" <<UNITEOF
[Unit]
Description=Claude Meter relay (send Claude usage to the ESP32 display over WiFi)
After=network-online.target

[Service]
WorkingDirectory=$DIR
Environment=PATH=$(dirname "$CLAUDE"):/usr/local/bin:/usr/bin:/bin
Environment=PYTHONUNBUFFERED=1
ExecStart=$(command -v python3) $DIR/claude_meter.py --no-usb
Restart=always
RestartSec=10

[Install]
WantedBy=default.target
UNITEOF
systemctl --user daemon-reload
systemctl --user enable --now claude-meter.service
# 沒有登入桌面也照樣跑（樹莓派開機就開始送）
loginctl enable-linger "$USER" 2>/dev/null || sudo loginctl enable-linger "$USER" || true

echo
echo "完成！看執行狀況：  journalctl --user -u claude-meter -f"
echo "顯示器要開 WiFi 模式，而且跟這台在同一個網路；找到後螢幕就會開始更新。"
