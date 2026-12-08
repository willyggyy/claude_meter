"""App 的資料放哪裡：設定、快取、記錄都放在使用者資料夾，跟 exe 放在哪裡無關。

- Windows：%APPDATA%\\ClaudeMeter（例如 C:\\Users\\你\\AppData\\Roaming\\ClaudeMeter）
- 其他系統（Linux 中繼、開發用）：程式旁邊，跟以前一樣
- 想自己指定：設環境變數 CLAUDE_METER_DATA

ClaudeMeter.exe 下載到哪裡都能直接開：桌面、下載、隨身碟都可以，搬家也不會掉設定。
v1.22 以前資料放在 exe 旁邊；第一次用新版會自動把舊資料「複製」過來（舊檔不刪），
舊資料夾從兩個地方找：這個 exe 所在的資料夾、開機自動啟動登記的舊 exe 位置。
"""
import os
import re
import shutil
import sys
from pathlib import Path

FROZEN = getattr(sys, "frozen", False)
BASE = Path(sys.executable).parent if FROZEN else Path(__file__).resolve().parent   # 程式本身在哪

# 會搬過來的東西（v1.22 以前都在 exe 旁邊）
FILES = ["app_settings.json", "usage_cache.json", "lifetime.json", "display.json",
         "leaderboard.json", "meter_log.txt"]
DIRS = ["webview_data", "firmware_cache"]
MARK = ".migrated"
RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"


def _pick():
    env = os.environ.get("CLAUDE_METER_DATA")
    if env:
        return Path(env)
    if os.name == "nt" and os.environ.get("APPDATA"):
        return Path(os.environ["APPDATA"]) / "ClaudeMeter"
    return BASE


def _usable(d):
    try:
        d.mkdir(parents=True, exist_ok=True)
        t = d / ".write_test"
        t.write_text("ok", encoding="utf-8")
        t.unlink()
        return True
    except OSError:
        return False


DATA = _pick()
if not _usable(DATA):
    DATA = BASE                                   # 萬一使用者資料夾不能寫：退回程式旁邊


def autostart_dir():
    """開機自動啟動登記的程式在哪個資料夾（舊版 exe 通常就在那裡）"""
    if os.name != "nt":
        return None
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN_KEY) as k:
            cmd, _ = winreg.QueryValueEx(k, "ClaudeMeter")
    except OSError:
        return None
    for p in reversed(re.findall(r'"([^"]+)"', cmd or "")):   # 最後一個引號裡的是 exe 或 .pyw
        f = Path(p)
        if f.suffix.lower() in (".exe", ".pyw", ".py") and f.name.lower() not in ("python.exe", "pythonw.exe"):
            return f.parent
    return None


def migrate(sources=None, log=print):
    """把舊位置的資料複製到 DATA（只做一次；DATA 已經有的檔案不覆蓋）"""
    if (DATA / MARK).exists():
        return []
    if sources is None:
        sources = [autostart_dir(), BASE]         # 開機啟動的那個是用最久的，優先
    done, seen = [], set()
    for src in sources:
        if not src:
            continue
        try:
            src = Path(src).resolve()
        except OSError:
            continue
        if src in seen or src == DATA.resolve() or not src.is_dir():
            continue
        seen.add(src)
        for name in FILES:
            a, b = src / name, DATA / name
            if a.is_file() and not b.exists():
                try:
                    shutil.copy2(a, b)
                    done.append(name)
                except OSError:
                    pass
        for name in DIRS:
            a, b = src / name, DATA / name
            if a.is_dir() and not b.exists():
                try:
                    shutil.copytree(a, b)
                    done.append(name + "\\")
                except OSError:
                    pass
        if done:
            log(f"已把舊的設定從 {src} 複製到 {DATA}：{'、'.join(done)}（舊檔沒刪，確認沒問題可以自己刪）")
            break                                  # 找到一份就好，不要混兩個資料夾的設定
    try:
        (DATA / MARK).write_text("\n".join(str(s) for s in seen), encoding="utf-8")
    except OSError:
        pass
    return done
