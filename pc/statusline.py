"""從 Claude Code 的「狀態列」拿 5 小時／每週用量，不用打用量 API（不會被限流）。

Claude Code 每次收到回應都會執行設定裡的 statusLine 指令，並從 stdin 傳一段 JSON 進來，
訂閱帳號（Pro / Max）裡面有：
    "rate_limits": {"five_hour": {"used_percentage": 23.5, "resets_at": 1738425600},
                    "seven_day": {"used_percentage": 41.2, "resets_at": 1738857600}}
（官方文件：https://code.claude.com/docs/en/statusline）

做法：在 %APPDATA%\\ClaudeMeter 放一個很小的腳本，把這段 JSON 存成 statusline.json，
App 每 2 秒看一下檔案有沒有更新。Claude Code 有在跑的時候數字是即時的；
只用 Claude App／網頁版聊天時狀態列不會動，就照舊用用量 API。

只在 Claude Code 還沒有設定狀態列時才自動裝（不會蓋掉你自己的）；App 裡關掉會拿掉。
"""
import json
import os
import shlex
import time
from pathlib import Path

import appdata

SL_FILE = appdata.DATA / "statusline.json"
TAG = "ClaudeMeter_statusline"           # 腳本檔名，也用來認出是我們裝的那個指令

PS1 = r"""# ClaudeMeter：Claude Code 狀態列 → 存成 statusline.json 給 ClaudeMeter 讀（不會連網）
[Console]::InputEncoding = [Text.Encoding]::UTF8
$j = [Console]::In.ReadToEnd()
$d = $PSScriptRoot
try {
  $t = Join-Path $d 'statusline.json.tmp'
  [IO.File]::WriteAllText($t, $j, (New-Object Text.UTF8Encoding $false))
  Move-Item -Force $t (Join-Path $d 'statusline.json')
} catch {}
try {
  $r = ($j | ConvertFrom-Json).rate_limits
  $s = @()
  if ($r.five_hour) { $s += ('5h ' + [math]::Round($r.five_hour.used_percentage) + '%') }
  if ($r.seven_day) { $s += ('7d ' + [math]::Round($r.seven_day.used_percentage) + '%') }
  if ($s.Count) { Write-Output ($s -join ' | ') }
} catch {}
"""

SH = """#!/bin/sh
# ClaudeMeter：Claude Code 狀態列 → 存成 statusline.json 給 ClaudeMeter 讀（不會連網）
d="$(dirname "$0")"
cat > "$d/statusline.json.tmp" && mv -f "$d/statusline.json.tmp" "$d/statusline.json"
"""


def _script():
    """寫出腳本，回傳要放進 settings.json 的指令"""
    if os.name == "nt":
        p = appdata.DATA / (TAG + ".ps1")
        p.write_text(PS1, encoding="utf-8-sig")
        path = str(p).replace("\\", "/")         # Git Bash、cmd、PowerShell 都看得懂的寫法
        return f'powershell -NoProfile -ExecutionPolicy Bypass -File "{path}"'
    p = appdata.DATA / (TAG + ".sh")
    p.write_text(SH, encoding="utf-8")
    p.chmod(0o755)
    return "sh " + shlex.quote(str(p))      # 路徑有特殊字元也不會被 shell 當成指令


def _ours(sl):
    return isinstance(sl, dict) and TAG in str(sl.get("command", ""))


def ensure(claude_dir, on=True, log=print):
    """裝上／拿掉 Claude Code 的狀態列。回傳 'on' / 'off' / 'other'（已經有別的狀態列，沒動）/ 'error'"""
    if not claude_dir:
        return "error"
    f = Path(claude_dir) / "settings.json"
    try:
        cfg = json.loads(f.read_text(encoding="utf-8")) if f.exists() else {}
        if not isinstance(cfg, dict):
            return "error"
    except (OSError, ValueError):
        return "error"                            # 看不懂的 settings.json：不要亂動
    cur = cfg.get("statusLine")
    if on:
        try:
            cmd = _script()
        except OSError:
            return "error"
        if cur and not _ours(cur):
            return "other"
        want = {"type": "command", "command": cmd, "padding": 0}
        if cur == want:
            return "on"
        cfg["statusLine"] = want
        msg = "已在 Claude Code 加上狀態列：用量改從 Claude Code 即時取得，不用一直問用量 API"
    else:
        if not cur or not _ours(cur):
            return "off"
        del cfg["statusLine"]
        msg = "已從 Claude Code 拿掉 ClaudeMeter 的狀態列"
    try:
        if f.exists():
            bak = f.with_name("settings.json.claudemeter.bak")
            if not bak.exists():
                bak.write_bytes(f.read_bytes())   # 第一次改之前備份一份
        tmp = f.with_name("settings.json.claudemeter.tmp")
        tmp.write_text(json.dumps(cfg, ensure_ascii=False, indent=2), encoding="utf-8")
        tmp.replace(f)
    except OSError as e:
        log(f"改 Claude Code 設定失敗：{e}")
        return "error"
    log(msg)
    return "on" if on else "off"


def read(path=None):
    """讀最新的狀態列資料，轉成跟用量 API 一樣的格式；沒有或看不懂回傳 None"""
    p = Path(path) if path else SL_FILE
    try:
        mt = p.stat().st_mtime
        d = json.loads(p.read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return None
    r = d.get("rate_limits") if isinstance(d, dict) else None
    r = r if isinstance(r, dict) else {}
    five, week = r.get("five_hour"), r.get("seven_day")
    five, week = (five if isinstance(five, dict) else {}), (week if isinstance(week, dict) else {})
    if "used_percentage" not in five and "used_percentage" not in week:
        return None
    try:
        return {"u5": float(five.get("used_percentage") or 0), "r5": int(five.get("resets_at") or 0),
                "uw": float(week.get("used_percentage") or 0), "rw": int(week.get("resets_at") or 0),
                "at": int(min(mt, time.time())), "src": "statusline"}
    except (TypeError, ValueError, AttributeError):
        return None
