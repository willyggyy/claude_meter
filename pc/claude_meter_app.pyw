"""
ClaudeMeter — Claude 用量顯示器的電腦端 App
  * 右下角系統匣小圖示，在背景把用量送給 ESP32（USB 或 WiFi 都會自動找）
  * 視窗 = 顯示器的整個設定網頁（換 GIF、字型、轉場、WiFi、韌體更新…）＋ 電腦端狀態和記錄
    - 顯示器連 WiFi：App 幫你轉給 ESP32
    - 只有插 USB 線：App 透過 USB 線呼叫 ESP32 的同一套功能（韌體 v7 以上）
  * 關掉視窗只是縮到右下角；要真的結束：右下角圖示按右鍵 →「結束」
  * 可以設定開機自動啟動；叫 Claude Code 續期登入時不會跳出任何視窗

  * 第一次燒錄（v1.18）：用 USB 線把完整韌體燒進新的 ESP32，不用 Arduino IDE（esptool 打包在 exe 裡，見 flasher.py）

打包成 exe：雙擊 build_app.bat（會產生 ClaudeMeter.exe）
直接跑：pythonw claude_meter_app.pyw
"""
import hashlib
import io
import json
import os
import queue
import re
import shutil
import tempfile
import zipfile
import socket
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import webbrowser
from datetime import datetime
from email.parser import BytesParser
from email.policy import default as email_policy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

FROZEN = getattr(sys, "frozen", False)
BASE = Path(sys.executable).parent if FROZEN else Path(__file__).resolve().parent
RES = Path(getattr(sys, "_MEIPASS", BASE))          # 打包在 exe 裡面的檔案（設定網頁）
sys.path.insert(0, str(Path(__file__).resolve().parent))
import appdata  # noqa: E402  設定、快取、記錄放 %APPDATA%\ClaudeMeter（exe 放哪裡都能用）
DATA = appdata.DATA
_MIGRATE_MSG = []
if "--selftest" not in sys.argv and "--make-icon" not in sys.argv:
    appdata.migrate(log=_MIGRATE_MSG.append)       # 舊版放在 exe 旁邊的設定：第一次自動複製過來
APP_CFG = DATA / "app_settings.json"
LOG_FILE = DATA / "meter_log.txt"
SINGLE_PORT = 47811
WEB_PORT = 47812
VERSION = "v1.25"         # 跟韌體同一個版本號：小更新 +1，大改版才進 v2

# ---------------------------------------------------------------- 記錄：print 的東西都收起來（視窗裡看得到，也寫一份到檔案）
LOG_LINES, LOG_LOCK = [], threading.Lock()
LOG_BASE = [0]            # 已經丟掉的行數（只留最後 2000 行）


class LogWriter(io.TextIOBase):
    def __init__(self):
        self.f = None
        try:
            if LOG_FILE.exists() and LOG_FILE.stat().st_size > 1_000_000:
                LOG_FILE.unlink()
            self.f = open(LOG_FILE, "a", encoding="utf-8")
        except OSError:
            pass

    def write(self, s):
        if s:
            with LOG_LOCK:
                LOG_LINES.append(s)
                if len(LOG_LINES) > 2000:
                    del LOG_LINES[:500]
                    LOG_BASE[0] += 500
            if self.f:
                try:
                    self.f.write(s)
                    self.f.flush()
                except OSError:
                    pass
        return len(s or "")

    def flush(self):
        pass


if "--selftest" in sys.argv:               # build_app.bat 打包完檢查：exe 裡的 esptool 能不能用（結果寫到 flash_selftest.txt）
    try:
        import flasher
        _r = "OK " + flasher.selftest()
        _ok = True
    except Exception as _e:
        _r, _ok = f"FAIL {type(_e).__name__}: {_e}", False
    try:
        (BASE / "flash_selftest.txt").write_text(_r, encoding="utf-8")
    except OSError:
        pass
    sys.exit(0 if _ok else 1)

if "--make-icon" not in sys.argv:
    sys.stdout = sys.stderr = LogWriter()


# ---------------------------------------------------------------- 小橘狐圖示（原創角色）
FOX = [
    "..D..........D..", ".DOD........DOD.", ".DPOD......DOPD.", ".DPOODDDDDDOOPD.",
    ".DOOOOOOOOOOOOD.", "DOOEOOOOOOOOEOOD", "DOOEOOOOOOOOEOOD", "DOWWOOOOOOOOWWOD",
    ".DWWWWWNNWWWWWD.", "..DWWWWWWWWWWD..", "...DDDOOOODDD...", "....DOWWWWOD.DD.",
    "...DOOWWWWOODOOD", "...DOOWWWWOODOWD", "...DOOOOOOOOODD.", "....DDDD.DDDD...",
]
PAL = {"O": (232, 131, 58), "D": (58, 31, 20), "W": (255, 243, 230), "E": (27, 16, 16), "N": (42, 21, 16), "P": (244, 169, 160)}


def fox_image(size=64, level=None):
    """level：5 小時用量 %，在圖示底下畫一條小進度條（綠 / 黃 / 紅）"""
    from PIL import Image, ImageDraw
    im = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    for y, row in enumerate(FOX):
        for x, c in enumerate(row):
            if c != ".":
                im.putpixel((x, y), PAL[c] + (255,))
    im = im.resize((size, size), Image.NEAREST)
    if level is not None:
        d = ImageDraw.Draw(im)
        h = max(4, size // 8)
        col = (61, 220, 132) if level < 60 else (255, 176, 32) if level < 85 else (255, 77, 77)
        d.rectangle([0, size - h, size - 1, size - 1], fill=(20, 22, 26, 255))
        d.rectangle([0, size - h, max(1, int(size * min(level, 100) / 100)) - 1, size - 1], fill=col + (255,))
    return im


if "--make-icon" in sys.argv:              # build_app.bat 用：產生 exe 的圖示
    imgs = [fox_image(s) for s in (16, 24, 32, 48, 64, 128, 256)]
    imgs[-1].save(BASE / "claude_meter.ico", sizes=[(i.width, i.height) for i in imgs])
    print("icon ok")
    sys.exit(0)


# ---------------------------------------------------------------- 只能開一個
def single_instance(wait=0):
    """wait：剛更新完的新 exe 要等舊的關掉（最多 wait 秒）再接手"""
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        for i in range(max(1, wait * 4)):
            try:
                s.bind(("127.0.0.1", SINGLE_PORT))
                break
            except OSError:
                if i >= wait * 4 - 1:
                    raise
                time.sleep(0.25)
        s.listen(2)
        return s
    except OSError:                         # 已經有一個在跑：叫它把視窗打開，自己結束
        try:
            c = socket.create_connection(("127.0.0.1", SINGLE_PORT), timeout=1)
            c.sendall(b"SHOW\n")
            c.close()
        except OSError:
            pass
        sys.exit(0)


# ---------------------------------------------------------------- App 設定
DEFAULT_CFG = {"autostart": True, "usage_fast": 60, "usage_every": 300, "first_run": True, "pc_stats": True,
               "statusline": True}


def load_cfg():
    c = dict(DEFAULT_CFG)
    try:
        c.update(json.loads(APP_CFG.read_text(encoding="utf-8")))
    except Exception:
        pass
    return c


def save_cfg(c):
    try:
        APP_CFG.write_text(json.dumps(c, ensure_ascii=False, indent=2), encoding="utf-8")
    except OSError:
        pass


# ---------------------------------------------------------------- 開機自動啟動（目前使用者的啟動清單，不用管理員權限）
RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"


def launch_cmd():
    if FROZEN:
        return f'"{sys.executable}" --hidden'
    pyw = Path(sys.executable).with_name("pythonw.exe")
    return f'"{pyw if pyw.exists() else sys.executable}" "{Path(__file__).resolve()}" --hidden'


def set_autostart(on):
    if os.name != "nt":
        return False
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN_KEY, 0, winreg.KEY_SET_VALUE) as k:
            if on:
                winreg.SetValueEx(k, "ClaudeMeter", 0, winreg.REG_SZ, launch_cmd())
            else:
                try:
                    winreg.DeleteValue(k, "ClaudeMeter")
                except FileNotFoundError:
                    pass
        return True
    except OSError as e:
        print(f"設定開機啟動失敗：{e}")
        return False


# ---------------------------------------------------------------- 背景：送資料給顯示器
class Worker:
    def __init__(self, cm, cfg, extra):
        self.cm, self.cfg, self.extra = cm, cfg, extra
        self.stop = threading.Event()
        self.thread = None

    def start(self):
        self.stop = threading.Event()
        args = ["--usage-fast", str(self.cfg["usage_fast"]), "--usage-every", str(self.cfg["usage_every"])] + self.extra
        if not self.cfg.get("pc_stats", True):
            args.append("--no-pcstats")
        if not self.cfg.get("statusline", True):
            args.append("--no-statusline")
        stop = self.stop

        def run():
            while not stop.is_set():
                try:
                    self.cm.main(args, stop)
                except SystemExit:
                    pass
                except Exception as e:
                    print(f"[{datetime.now():%H:%M:%S}] 發生錯誤：{e}，5 秒後重新開始")
                stop.wait(5)
        self.thread = threading.Thread(target=run, daemon=True)
        self.thread.start()

    def restart(self):
        self.stop.set()
        if self.thread:
            self.thread.join(8)
        print(f"[{datetime.now():%H:%M:%S}] 套用新的更新頻率")
        self.start()


# ---------------------------------------------------------------- 本機網頁伺服器：設定網頁 + 轉給顯示器
def settings_page():
    for p in (RES / "settings_page.html", BASE / "settings_page.html"):
        if p.exists():
            return p.read_bytes()
    return "<h1>找不到 settings_page.html</h1>".encode()


def parse_multipart(body, ctype):
    msg = BytesParser(policy=email_policy).parsebytes(b"Content-Type: " + ctype.encode() + b"\r\n\r\n" + body)
    for part in msg.iter_parts():
        if part.get_filename():
            return part.get_filename(), part.get_payload(decode=True)
    return None, None


# ---------------------------------------------------------------- 編譯韌體：用 Arduino IDE 內建的編譯器（你電腦上的 TFT_eSPI 設定）
SKETCH_FILES = ["claude_meter.ino", "meter.cpp", "web_page.h", "fox_sprites.h", "fonts_gen.h", "pc_stats.h"]
FQBN = "esp32:esp32:esp32:PartitionScheme=default"       # ESP32 Dev Module、Default 4MB with spiffs（有 OTA）


CLI_REL = Path("resources") / "app" / "lib" / "backend" / "resources" / "arduino-cli.exe"


def arduino_roots():
    """Arduino IDE 2 可能裝的地方（每人安裝版通常是 AppData\\Local\\Programs\\arduino-ide）"""
    roots = []
    la = os.environ.get("LOCALAPPDATA")
    if la:
        roots.append(Path(la) / "Programs")
    for k in ("ProgramFiles", "ProgramFiles(x86)", "ProgramW6432"):
        if os.environ.get(k):
            roots.append(Path(os.environ[k]))
    for d in "CDEF":                               # 裝在其他磁碟
        roots.append(Path(f"{d}:/Program Files"))
        roots.append(Path(f"{d}:/"))
    return roots


def find_arduino_cli():
    env = os.environ.get("CLAUDEMETER_ARDUINO_CLI")
    if env and Path(env).exists():
        return env
    seen = set()
    for root in arduino_roots():
        try:
            kids = [c for c in root.iterdir() if c.is_dir() and "arduino" in c.name.lower()]
        except OSError:
            continue
        for c in kids:                             # arduino-ide、Arduino IDE、Arduino IDE 2…
            if c in seen:
                continue
            seen.add(c)
            exe = c / CLI_REL
            if exe.exists():
                return str(exe)
    return shutil.which("arduino-cli")


def sketch_dir():
    for d in (BASE.parent, BASE):
        if (d / "claude_meter.ino").exists() and (d / "meter.cpp").exists():
            return d
    return None


class App:
    def __init__(self, cm, cfg, worker):
        self.cm, self.cfg, self.worker = cm, cfg, worker
        self.progress = {"done": 0, "total": 0, "usb": False}
        self.url = ""
        self.restart_timer = None
        self.build = {"state": "idle", "msg": "", "lines": [], "bin": "", "ver": ""}
        self.build_lock = threading.Lock()
        import flasher
        self.fl = flasher
        self.flasher = flasher.Flasher()
        self.release = {"state": "idle"}
        self.upd = {"state": "idle", "cur": VERSION}   # App 自己更新（updater.py）
        self.on_quit = None                             # main() 填：更新完要關掉自己

    # ---- 第一次燒錄（USB）：內附韌體 / GitHub 最新版 / 自己選的檔案 ----
    def bundled_fw(self):
        """exe 裡面內附的韌體（build_app.bat 放進去的 firmware\\claude_meter_vX_full.bin）"""
        for d in (RES / "firmware", BASE / "firmware_bundle"):
            fs = sorted(d.glob("claude_meter_*_full.bin")) if d.exists() else []
            if fs:
                f = fs[-1]
                m = re.search(r"claude_meter_(.+)_full\.bin", f.name)
                return {"path": str(f), "name": f.name, "ver": m.group(1) if m else ""}
        return None

    def repo(self):
        return self.cfg.get("fw_repo") or self.fl.GITHUB_REPO

    def check_release(self):
        """背景查 GitHub 最新版（不擋畫面）"""
        if self.release.get("state") == "checking":
            return
        self.release = {"state": "checking"}

        def run():
            try:
                tag, name, url, _ = self.fl.latest_release(self.repo())
                self.release = {"state": "ok", "ver": tag, "name": name, "url": url}
            except urllib.error.HTTPError as e:
                why = "還沒有發布任何版本，或存放庫是私人的" if e.code == 404 else f"錯誤 {e.code}"
                self.release = {"state": "error", "msg": f"GitHub 找不到 {self.repo()} 的韌體（{why}）"}
            except Exception as e:
                self.release = {"state": "error", "msg": f"連不上 GitHub（{e}）"}
        threading.Thread(target=run, daemon=True).start()

    # ---- App 自己更新：GitHub Releases 的 ClaudeMeter.exe ----
    def check_update(self, quiet=False):
        if self.upd.get("state") in ("checking", "downloading", "installing"):
            return
        self.upd = {"state": "checking", "cur": VERSION}

        def run():
            import updater
            updater.API = self.cfg.get("gh_api") or "https://api.github.com"     # 測試用（tests/test_updater_e2e.py）
            try:
                r = updater.latest_app(self.repo(), self.cfg.get("gh_token", ""))
                st = "new" if updater.newer(r["ver"], VERSION) else "latest"
                self.upd = dict(r, state=st, cur=VERSION, src=not FROZEN, at=time.time())
                if st == "new" and not quiet:
                    print(f"[{datetime.now():%H:%M:%S}] 有新版 App：{r['ver']}（目前 {VERSION}）")
            except urllib.error.HTTPError as e:
                why = "還沒有發布任何版本，或存放庫是私人的" if e.code == 404 else f"錯誤 {e.code}"
                self.upd = {"state": "error", "cur": VERSION, "msg": f"GitHub 找不到 {self.repo()} 的 App（{why}）"}
            except Exception as e:
                self.upd = {"state": "error", "cur": VERSION, "msg": f"查不到新版（{e}）"}
        threading.Thread(target=run, daemon=True).start()

    def start_update(self):
        if self.upd.get("state") != "new":
            return False, "沒有可以更新的新版"
        if not FROZEN:
            return False, "現在是用原始碼（.pyw）執行：請下載新的原始碼，或改用 ClaudeMeter.exe"
        info = dict(self.upd)
        self.upd = dict(info, state="downloading", done=0, total=info.get("size", 0))

        def prog(d, t):
            self.upd["done"], self.upd["total"] = d, t or self.upd["total"]

        def run():
            import updater
            new = BASE / "ClaudeMeter.new.exe"
            try:
                print(f"[{datetime.now():%H:%M:%S}] 下載 App {info['ver']}…")
                updater.download(info["url"], new, self.cfg.get("gh_token", ""), prog, sha256=info.get("sha256", ""))
                self.upd["state"] = "installing"
                (BASE / "flash_selftest.txt").unlink(missing_ok=True)
                # 開自己的 exe 一定要帶 PYINSTALLER_RESET_ENVIRONMENT：不然新的會借用舊的解壓資料夾（跑到舊的程式），
                # 舊的結束時也刪不掉那個資料夾，會跳出錯誤視窗卡住不關
                env = dict(os.environ, PYINSTALLER_RESET_ENVIRONMENT="1")
                r = subprocess.run([str(new), "--selftest"], cwd=str(BASE), timeout=90, creationflags=cm_no_window(), env=env)
                res = (BASE / "flash_selftest.txt")
                if r.returncode != 0 or not res.exists() or not res.read_text(encoding="utf-8").startswith("OK"):
                    raise RuntimeError("新的 exe 自我檢查沒通過，先不換（舊的照常用）")
                updater.swap(BASE, new)
                print(f"[{datetime.now():%H:%M:%S}] App 已換成 {info['ver']}，重新開啟…")
                self.upd["state"] = "restarting"
                subprocess.Popen([str(BASE / updater.EXE), "--updated"] + [a for a in sys.argv[1:] if a == "--headless"],
                                 cwd=str(BASE), env=env)
                time.sleep(1.5)                               # 讓網頁拿到「重新開啟中」
                if self.on_quit:
                    self.on_quit()
            except Exception as e:
                try:
                    new.unlink(missing_ok=True)
                except OSError:
                    pass
                print(f"[{datetime.now():%H:%M:%S}] App 更新失敗：{e}")
                self.upd = dict(info, state="error", msg=f"更新失敗：{e}")
        threading.Thread(target=run, daemon=True).start()
        return True, ""

    def ports_info(self):
        ports = self.fl.list_ports()
        info = {"ports": ports, "drivers": []}
        if not any(p["likely"] for p in ports):
            info["drivers"] = self.fl.driver_problems()      # 有插板子但驅動沒裝好（裝置管理員 code 28）
        return info

    def try_ota(self, f, plan, ver):
        """顯示器現在連得上（WiFi 或 USB）而且支援 OTA：把程式部分用 OTA 傳過去。回傳 True = 更新好了"""
        try:
            code, _, resp = self.device("GET", "/api/state", None, None)
            s = json.loads(resp.decode("utf-8", "replace")) if code == 200 else {}
        except Exception:
            s = {}
        if not s:
            f.say("顯示器現在沒有連上：改用 USB 線完整燒錄")
            return False
        if not s.get("ota"):
            f.say("顯示器目前的分割表沒有 OTA 空間：改用 USB 線完整燒錄（之後就能 OTA 了）")
            return False
        app = next(b for off, b, name in plan if name == "程式")
        how = "WiFi" if self.cm.STATUS.get("wifi") else "USB 線"
        f.st.update(state="ota", pct=0, msg=f"用 OTA 更新（{how}，不用進燒錄模式）…")
        f.say(f"顯示器目前 {s.get('ver') or '?'}，用 OTA 傳 {ver or ''} 的程式（{len(app) // 1024} KB，經 {how}）")
        bd = "----claudemeter"
        body = (f"--{bd}\r\nContent-Disposition: form-data; name=\"fw\"; filename=\"claude_meter_{ver or 'fw'}.bin\"\r\n"
                f"Content-Type: application/octet-stream\r\n\r\n").encode() + app + f"\r\n--{bd}--\r\n".encode()
        stop = threading.Event()

        def watch():                                     # 把傳送進度搬到燒錄卡片上
            while not stop.wait(0.5):
                g = self.progress
                if g.get("total"):
                    f.st["pct"] = min(99, int(g["done"] * 100 / g["total"]))
                    f.st["msg"] = f"OTA 傳送中 {f.st['pct']}%" + ("（USB 比較慢，大約 2～3 分鐘）" if g.get("usb") else "")
        threading.Thread(target=watch, daemon=True).start()
        try:
            code, _, resp = self.device("POST", f"/update?size={len(app)}", body, f"multipart/form-data; boundary={bd}")
        finally:
            stop.set()
        try:
            j = json.loads(resp.decode("utf-8", "replace"))
        except ValueError:
            j = {}
        if code == 200 and j.get("ok"):
            f.st.update(state="done", pct=100, msg="更新完成（OTA）！顯示器正在重新開機，大約 10 秒。")
            f.say("OTA 完成")
            return True
        f.say("OTA 沒成功（" + (j.get("err") or f"錯誤 {code}") + "）：改用 USB 線完整燒錄")
        f.st.update(state="flashing", pct=0)
        return False

    def start_flash(self, src, port, erase, data=None, fname="", mode="auto"):
        fl = self.fl

        def get_plan(f):
            if src == "bundled":
                b = self.bundled_fw()
                if not b:
                    raise RuntimeError("這個 App 沒有內附韌體：改用「GitHub 最新版」或「選擇檔案」")
                raw = Path(b["path"]).read_bytes()
                f.say(f"使用內附韌體 {b['name']}")
            elif src == "github":
                f.st.update(state="download", msg="查詢 GitHub 最新版…")
                try:
                    tag, name, url, sha = fl.latest_release(self.repo())
                except urllib.error.HTTPError as e:
                    raise RuntimeError(f"GitHub 找不到 {self.repo()} 的韌體（{'還沒有發布版本，或存放庫是私人的' if e.code == 404 else e.code}）")
                cache = DATA / "firmware_cache" / name
                old = cache.read_bytes() if cache.exists() else b""
                if (fl.is_full(old) or fl.is_app(old)) and (not sha or hashlib.sha256(old).hexdigest() == sha):
                    raw = old
                    f.say(f"用已下載的 {name}（{tag}）")
                else:
                    f.say(f"下載 {name}（{tag}）")

                    def prog(n, t):
                        f.st["msg"] = f"下載 {name} " + (f"{n * 100 // t}%" if t else f"{n // 1024} KB")
                    raw = fl.download(url, cache, prog, sha256=sha)
            else:
                raw = data or b""
                f.say(f"使用選擇的檔案 {fname}（{len(raw) // 1024} KB）")
            boot = pt = None
            if not fl.is_full(raw):                        # 只有程式：配上內附的 bootloader / 分割表
                b = self.bundled_fw()
                if b:
                    full = Path(b["path"]).read_bytes()
                    boot, pt = full[fl.BOOT_OFF:fl.PT_OFF], full[fl.PT_OFF:fl.PT_OFF + 0xC00]
            plan = fl.plan_images(raw, boot, pt)
            ver = fl.fw_version(raw)
            f.say(f"韌體版本：{ver or '看不出來（舊版韌體沒有版本標記）'}")
            return plan, ver

        def pick_port():
            p = port
            if not p or p == "auto":
                ps = [x for x in fl.list_ports() if x["likely"]]
                if not ps:
                    drv = fl.driver_problems()
                    if drv:
                        raise RuntimeError(f"找到 {drv[0]['name']}，但驅動沒裝好：先安裝 {drv[0]['chip']} 驅動再試")
                    raise RuntimeError("找不到 ESP32：確認 USB 線插好（要能傳資料的線，不是只能充電的）")
                p = ps[0]["port"]
            # 先把背景程式的 USB 連線放開，不然 esptool 打不開序列埠
            hold = getattr(self.cm, "USB_HOLD", None)
            if hold is not None:
                hold.set()
                usb = self.cm.LINKS.get("usb")
                if usb:
                    usb.close()
                time.sleep(0.6)
                if usb:
                    usb.close()
            return p

        def done():
            hold = getattr(self.cm, "USB_HOLD", None)
            if hold is not None:
                threading.Timer(1.5, hold.clear).start()   # 等 ESP32 重開機一下再連回去
        ota = self.try_ota if (mode == "auto" and not erase) else None   # 要全部清除，或指定用 USB：直接燒
        return self.flasher.flash(pick_port, get_plan, erase_all=erase, on_done=done, try_ota=ota)

    # ---- 編譯 → 存 .bin 和原始碼 → （要的話）直接用 OTA 更新 ----
    def start_build(self, flash):
        if not self.build_lock.acquire(blocking=False):
            return False
        threading.Thread(target=self._build, args=(flash,), daemon=True).start()
        return True

    def _build(self, flash):
        b = self.build
        b.update(state="compiling", msg="準備中…", lines=[], bin="", ver="")

        def say(t):
            b["lines"].append(t)
            del b["lines"][:-200]
            print(f"[韌體] {t}")
        try:
            src = sketch_dir()
            if not src:
                raise RuntimeError("找不到 claude_meter.ino（ClaudeMeter.exe 要放在 claude_meter\\pc 資料夾裡）")
            cli = find_arduino_cli()
            if not cli:
                raise RuntimeError("找不到 Arduino IDE 的編譯器（arduino-cli.exe）。找過：" +
                                   "、".join(str(r) for r in arduino_roots()[:3]) + " 底下名稱有 arduino 的資料夾")
            m = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', (src / "meter.cpp").read_text(encoding="utf-8", errors="replace"))
            ver = m.group(1) if m else "dev"
            b["ver"] = ver
            # 中文路徑有時候會讓編譯器出問題：複製到暫存資料夾（英文路徑）再編
            work = Path(tempfile.gettempdir()) / "claude_meter_build"
            sk = work / "claude_meter"
            shutil.rmtree(sk, ignore_errors=True)
            sk.mkdir(parents=True, exist_ok=True)
            for f in SKETCH_FILES:
                shutil.copy2(src / f, sk / f)
            out = work / "out"                         # 留著：下次只重編改過的部分，比較快
            args = [cli, "compile", "--fqbn", FQBN, "--build-path", str(out), str(sk)]
            cfg = Path.home() / ".arduinoIDE" / "arduino-cli.yaml"
            if cfg.exists():                           # 用 Arduino IDE 的設定：找得到你裝的板子和函式庫
                args[1:1] = ["--config-file", str(cfg)]
            b["msg"] = f"編譯 {ver} 中…（第一次大約 2～4 分鐘，之後會快很多）"
            say(f"開始編譯 {ver}（編譯器：{cli}）")
            p = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=cm_no_window(),
                                 encoding="utf-8", errors="replace")
            for line in p.stdout:
                line = line.rstrip()
                if line:
                    b["lines"].append(line)
                    del b["lines"][:-200]
                    if "Sketch uses" in line or "草稿碼" in line or "error" in line.lower():
                        say(line)
            if p.wait() != 0:
                raise RuntimeError("編譯失敗，看下面的訊息")
            binf = out / "claude_meter.ino.bin"
            if not binf.exists():
                raise RuntimeError("編譯完了但找不到 .bin")
            # 輸出：firmware\claude_meter_v1.18.bin ＋ _full.bin（第一次燒錄用）＋ 同一版的原始碼
            fw = src / "firmware"
            fw.mkdir(exist_ok=True)
            dst = fw / f"claude_meter_{ver}.bin"
            shutil.copy2(binf, dst)
            with zipfile.ZipFile(fw / f"claude_meter_{ver}_source.zip", "w", zipfile.ZIP_DEFLATED) as z:
                for f in SKETCH_FILES:
                    z.write(src / f, f"claude_meter/{f}")
            b["bin"] = str(dst)
            boot, pt = out / "claude_meter.ino.bootloader.bin", out / "claude_meter.ino.partitions.bin"
            if boot.exists() and pt.exists():          # 完整韌體：第一次燒錄、GitHub Releases 用
                (fw / f"claude_meter_{ver}_full.bin").write_bytes(
                    self.fl.merge_full(dst.read_bytes(), boot.read_bytes(), pt.read_bytes()))
            say(f"已輸出 {dst.name}（{dst.stat().st_size // 1024} KB）、_full.bin 和原始碼 zip，在 firmware 資料夾")
            if not flash:
                b.update(state="done", msg=f"完成：firmware\\{dst.name}")
                return
            b.update(state="uploading", msg="傳到顯示器…")
            data = dst.read_bytes()
            bd = "----claudemeter"
            body = (f"--{bd}\r\nContent-Disposition: form-data; name=\"fw\"; filename=\"{dst.name}\"\r\n"
                    f"Content-Type: application/octet-stream\r\n\r\n").encode() + data + f"\r\n--{bd}--\r\n".encode()
            code, _, resp = self.device("POST", f"/update?size={len(data)}", body, f"multipart/form-data; boundary={bd}")
            try:
                j = json.loads(resp.decode("utf-8", "replace"))
            except ValueError:
                j = {}
            if code != 200 or not j.get("ok"):
                raise RuntimeError("更新失敗：" + (j.get("err") or f"錯誤 {code}"))
            say(f"顯示器已更新到 {ver}，正在重新開機")
            b.update(state="done", msg=f"顯示器已更新到 {ver}，正在重新開機（約 10 秒）")
        except Exception as e:
            b.update(state="error", msg=str(e))
            print(f"[韌體] {e}")
        finally:
            self.build_lock.release()

    # ---- 轉給顯示器：WiFi 有連就走網路，否則走 USB 線 ----
    def device(self, method, path, body, ctype):
        cm = self.cm
        ip = cm.STATUS.get("wifi")
        is_up = method == "POST" and path.split("?")[0] in ("/api/clip", "/update")
        if ip:
            try:
                req = urllib.request.Request(f"http://{ip}{path}", data=body if method == "POST" else None, method=method,
                                             headers={"Content-Type": ctype} if ctype else {})
                if is_up:
                    self.progress = {"done": 0, "total": len(body or b""), "usb": False}
                with urllib.request.urlopen(req, timeout=180 if is_up else 15) as r:
                    data = r.read()
                    if is_up:
                        self.progress["done"] = self.progress["total"]
                    return r.status, r.headers.get("Content-Type", "application/json"), data
            except urllib.error.HTTPError as e:
                return e.code, e.headers.get("Content-Type", "application/json"), e.read()
            except Exception:
                pass                                         # WiFi 不通：試 USB
        usb = cm.LINKS.get("usb")
        if usb and usb.is_open():
            try:
                p = path
                if is_up:
                    fname, data = parse_multipart(body or b"", ctype or "")
                    if data is None:
                        return 400, "application/json", b'{"ok":0,"err":"no file"}'
                    if path.startswith("/api/clip"):
                        q = urllib.parse.parse_qs(urllib.parse.urlparse(path).query)
                        p = "/api/clip?slot=" + urllib.parse.quote(Path(fname).stem) + ("&trial=1" if q.get("trial") == ["1"] else "")
                    else:
                        p = f"/update?size={len(data)}"
                    self.progress = {"done": 0, "total": len(data), "usb": True}

                    def prog(done, total):
                        self.progress["done"] = done
                    code, resp = usb.rpc("POST", p, data, progress=prog)
                else:
                    if method == "POST" and body and path.startswith("/api/wifi"):
                        p = path.split("?")[0] + "?" + body.decode("utf-8", "replace")   # 表單內容改放網址參數
                    code, resp = usb.rpc(method, p, timeout=30 if p.startswith("/api/scan") else 10)
                binary = path.startswith(("/m/", "/api/screen")) and code == 200
                return code, "application/octet-stream" if binary else "application/json", resp
            except Exception as e:
                return 504, "application/json", json.dumps({"ok": 0, "err": str(e)}, ensure_ascii=False).encode()
        msg = "顯示器沒有連上：插上 USB 線，或讓顯示器跟電腦在同一個 WiFi"
        return 503, "application/json", json.dumps({"ok": 0, "err": msg}, ensure_ascii=False).encode()

    # ---- 電腦端狀態 ----
    def status(self):
        S, now = self.cm.STATUS, time.time()
        if S.get("usb"):
            link = f"USB {S['usb']}" + (f"＋WiFi {S['wifi']}" if S.get("wifi") else "")
        elif S.get("wifi"):
            link = f"WiFi {S['wifi']}"
        else:
            link = "尋找中…（插 USB 線，或同一個 WiFi）"
        exp = S.get("exp")
        if S.get("demo"):
            login = "展示模式"
        elif exp:
            login = f"有效，到 {datetime.fromtimestamp(exp):%m/%d %H:%M}" if exp > now else "已過期（會自動續期；一直不行就按「登入 Claude」）"
        else:
            login = "找不到登入資料（按「登入 Claude」）"
        nu, iv = S.get("next_usage"), S.get("interval")
        nxt = "—"
        if nu:
            left = int(max(0, nu - now))
            mode = "使用中" if iv and iv < self.cfg["usage_every"] else "閒置"
            nxt = (f"{left // 60} 分 {left % 60} 秒後" if left >= 60 else f"{left} 秒後") + f"（{mode}，每 {iv} 秒）"
            if S.get("blocked"):
                nxt += "　被限流（可以按「立即更新用量」試一次）"
        u = S.get("usage") or {}
        age = int(now - u["at"]) if u.get("at") else 0
        if u.get("src") == "statusline" and age < 120:
            nxt = "即時（從 Claude Code 狀態列，不用問用量 API）"
        elif age >= 120:                                  # 數字不是剛拿到的：講清楚是多久以前的
            nxt += f"　目前數字是 {age // 60} 分鐘前的"
        return {"app": 1, "ver": VERSION, "link": link, "usage": S.get("usage"), "projects": S.get("projects") or [],
                "ce": S.get("ce") or 0, "lt": S.get("lt"), "lt_ready": S.get("lt_ready"), "login": login, "next": nxt,
                "cfg": {"usage_fast": self.cfg["usage_fast"], "autostart": bool(self.cfg.get("autostart")),
                        "pc_stats": bool(self.cfg.get("pc_stats", True)),
                        "statusline": bool(self.cfg.get("statusline", True))},
                "pc": S.get("pc") or {}, "url": self.url}

    def set_cfg(self, q):
        if "usage_fast" in q:
            v = max(30, min(300, int(q["usage_fast"])))
            if v != self.cfg["usage_fast"]:
                self.cfg["usage_fast"] = v
                save_cfg(self.cfg)
                if self.restart_timer:
                    self.restart_timer.cancel()
                self.restart_timer = threading.Timer(1.0, self.worker.restart)
                self.restart_timer.start()
        if "statusline" in q:
            on = q["statusline"] == "1"
            if on != bool(self.cfg.get("statusline", True)):
                self.cfg["statusline"] = on
                save_cfg(self.cfg)
                print(f"[{datetime.now():%H:%M:%S}] 從 Claude Code 狀態列取得用量：{'開' if on else '關'}")
                if self.restart_timer:
                    self.restart_timer.cancel()
                self.restart_timer = threading.Timer(1.0, self.worker.restart)
                self.restart_timer.start()
        if "pc_stats" in q:
            on = q["pc_stats"] == "1"
            if on != bool(self.cfg.get("pc_stats", True)):
                self.cfg["pc_stats"] = on
                save_cfg(self.cfg)
                print(f"[{datetime.now():%H:%M:%S}] 電腦效能（第 6 頁）：{'開' if on else '關'}")
                if self.restart_timer:
                    self.restart_timer.cancel()
                self.restart_timer = threading.Timer(1.0, self.worker.restart)
                self.restart_timer.start()
        if "autostart" in q:
            self.cfg["autostart"] = q["autostart"] == "1"
            save_cfg(self.cfg)
            if set_autostart(self.cfg["autostart"]):
                print(f"[{datetime.now():%H:%M:%S}] 開機自動啟動：{'開' if self.cfg['autostart'] else '關'}")

    def action(self, a):
        if a == "poll":
            self.cm.STATUS["poll_now"] = True
            print(f"[{datetime.now():%H:%M:%S}] 馬上更新用量…")
        elif a == "login" and os.name == "nt":
            bat = BASE / "login_claude.bat"
            if bat.exists():
                os.startfile(str(bat))                      # 登入要你自己操作，這個會開視窗
            else:
                subprocess.Popen('start "Claude 登入" cmd /k claude auth login', shell=True)
        elif a == "folder" and os.name == "nt":
            os.startfile(str(DATA))                         # 設定和記錄都在這裡
        elif a == "browser":
            webbrowser.open(self.url)
        elif a.startswith("driver_"):                      # 打開驅動程式下載頁（只開固定的網址）
            url = self.fl.DRIVER_URL.get(a[7:])
            if url:
                webbrowser.open(url)
        elif a == "devmgr" and os.name == "nt":
            subprocess.Popen(["devmgmt.msc"], shell=True)


def cm_no_window():
    return 0x08000000 if os.name == "nt" else 0


def make_handler(app):
    class H(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, *a):
            pass

        def send(self, code, ctype, data, extra=None):
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            for k, v in (extra or {}).items():
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(data)

        def j(self, obj, code=200):
            self.send(code, "application/json", json.dumps(obj, ensure_ascii=False).encode())

        def body(self):
            n = int(self.headers.get("Content-Length") or 0)
            return self.rfile.read(n) if n else b""

        def allowed(self, method):
            """只接受自己這個網頁的請求：擋掉別的網站偷偷叫本機（CSRF）和 DNS rebinding"""
            port = self.server.server_address[1]
            mine = (f"127.0.0.1:{port}", f"localhost:{port}")
            if (self.headers.get("Host") or "").lower() not in mine:
                return False
            if method == "POST":
                o = self.headers.get("Origin")
                if o is not None and o.lower() not in tuple("http://" + h for h in mine):
                    return False
                if (self.headers.get("Sec-Fetch-Site") or "same-origin") not in ("same-origin", "none"):
                    return False
            return True

        def route(self, method):
            if not self.allowed(method):
                self.close_connection = True              # 不讀請求內容，直接斷線
                return self.send(403, "application/json", b'{"ok":0,"err":"forbidden"}', {"Connection": "close"})
            u = urllib.parse.urlparse(self.path)
            if method != "POST" and u.path in ("/app/set", "/app/do"):     # 會改東西的只收 POST
                return self.j({"ok": 0, "err": "POST only"}, 405)
            q = {k: v[0] for k, v in urllib.parse.parse_qs(u.query).items()}
            body = self.body() if method == "POST" else None
            if u.path == "/":
                return self.send(200, "text/html; charset=utf-8", settings_page())
            if u.path == "/favicon.ico":
                b = io.BytesIO()
                fox_image(32).save(b, "PNG")
                return self.send(200, "image/png", b.getvalue())
            if u.path == "/app/status":
                return self.j(app.status())
            if u.path == "/app/log":
                since = int(q.get("since", 0))
                with LOG_LOCK:
                    start = max(0, since - LOG_BASE[0])
                    lines, n = LOG_LINES[start:], LOG_BASE[0] + len(LOG_LINES)
                return self.j({"n": n, "lines": lines})
            if u.path == "/app/progress":
                return self.j(app.progress)
            if u.path == "/app/build":
                if method == "POST":
                    ok = app.start_build(q.get("flash", "1") == "1")
                    return self.j({"ok": int(ok), "err": "" if ok else "已經在編譯了"})
                b = dict(app.build)
                b["tail"] = b.pop("lines")[-6:]
                b["progress"] = app.progress
                b["cli"] = bool(find_arduino_cli())
                return self.j(b)
            if u.path == "/app/flash/ports":
                return self.j(app.ports_info())
            if u.path == "/app/flash/release":
                if method == "POST" or app.release.get("state") == "idle":
                    app.check_release()
                return self.j(dict(app.release, repo=app.repo()))
            if u.path == "/app/update":                    # App 自己更新：GET 看狀態，POST a=check / a=go
                if method == "POST":
                    if q.get("a") == "go":
                        ok, err = app.start_update()
                        return self.j({"ok": int(ok), "err": err})
                    app.check_update()
                elif app.upd.get("state") == "idle":
                    app.check_update(quiet=True)
                return self.j(app.upd)
            if u.path == "/app/flash":
                if method == "POST":
                    src = q.get("src", "bundled")
                    if src == "file" and not body:
                        return self.j({"ok": 0, "err": "沒有收到檔案"})
                    ok = app.start_flash(src, q.get("port", "auto"), q.get("erase") == "1", body, q.get("name", ""),
                                         q.get("mode", "auto"))
                    return self.j({"ok": int(ok), "err": "" if ok else "已經在燒錄了"})
                f = dict(app.flasher.st)
                f["tail"] = f.pop("lines")[-8:]
                f["bundled"] = app.bundled_fw()
                return self.j(f)
            if u.path == "/app/set":
                app.set_cfg(q)
                return self.j({"ok": 1})
            if u.path == "/app/lb":                        # 排行榜：GET 看名單，POST 改設定
                import leaderboard
                board = leaderboard.get_board(app.cm.DATA)
                if method == "POST":
                    board.set_cfg({k: v[0] for k, v in urllib.parse.parse_qs(u.query, keep_blank_values=True).items()})
                return self.j(board.status())
            if u.path == "/app/do":
                app.action(q.get("a", ""))
                return self.j({"ok": 1})
            if u.path.startswith(("/api/", "/m/", "/update")):
                code, ctype, data = app.device(method, self.path, body, self.headers.get("Content-Type"))
                return self.send(code, ctype, data)
            self.j({"ok": 0, "err": "not found"}, 404)

        def do_GET(self):
            self.route("GET")

        def do_POST(self):
            self.route("POST")
    return H


def start_server(app):
    for port in (WEB_PORT, 0):
        try:
            srv = ThreadingHTTPServer(("127.0.0.1", port), make_handler(app))
            break
        except OSError:
            continue
    srv.daemon_threads = True
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    app.url = f"http://127.0.0.1:{srv.server_address[1]}/"
    return srv


# ---------------------------------------------------------------- 視窗：內建瀏覽器（Edge WebView2）→ Edge App 視窗 → 一般瀏覽器
def edge_path():
    for p in (shutil.which("msedge"), r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Microsoft\Edge\Application\msedge.exe"):
        if p and Path(p).exists():
            return p
    return None


def main():
    updated = "--updated" in sys.argv            # App 剛換成新版（updater.py）
    listener = single_instance(wait=20 if updated else 0)
    extra = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--demo" in sys.argv:
        extra.append("--demo")
    hidden = "--hidden" in sys.argv
    headless = "--headless" in sys.argv          # 測試用：只開伺服器，不開視窗也沒有圖示
    try:
        import claude_meter as cm
    except SystemExit as e:
        print(f"少了需要的套件：{e}")
        return
    if os.name == "nt":
        try:
            import ctypes
            ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID("claude.meter")
        except Exception:
            pass

    cfg = load_cfg()
    if cfg.get("first_run"):
        cfg["first_run"] = False
        save_cfg(cfg)
    if cfg.get("autostart"):
        set_autostart(True)          # 每次開都更新：exe 搬到別的地方，開機啟動也跟著指到新位置

    worker = Worker(cm, cfg, extra)
    worker.start()
    app = App(cm, cfg, worker)
    start_server(app)
    if FROZEN:
        import updater
        def clean():                             # 舊的可能還在收尾：多試幾次再刪 .old.exe
            for _ in range(30 if updated else 1):
                updater.cleanup(BASE)
                if not (BASE / "ClaudeMeter.old.exe").exists():
                    return
                time.sleep(2)
        threading.Thread(target=clean, daemon=True).start()
    print(f"[{datetime.now():%H:%M:%S}] ClaudeMeter {VERSION} 啟動（程式：{BASE}　設定和記錄：{DATA}）")
    for m in _MIGRATE_MSG:
        print(f"[{datetime.now():%H:%M:%S}] {m}")
    print(f"[{datetime.now():%H:%M:%S}] 設定頁面：{app.url}")
    if updated:
        print(f"[{datetime.now():%H:%M:%S}] App 已更新到 {VERSION}。記得到「連線與更新」→「更新韌體」把顯示器也更新")

    def auto_check():                            # 開機 20 秒後查一次新版，之後每 12 小時
        time.sleep(20)
        while not worker.stop.is_set():
            if app.upd.get("state") in ("idle", "latest", "error"):
                app.check_update()
            worker.stop.wait(12 * 3600)
    threading.Thread(target=auto_check, daemon=True).start()

    quit_ev = threading.Event()
    win = [None]
    mode = ["none"]

    def show_window():
        if mode[0] == "webview" and win[0]:
            try:
                win[0].show()
                win[0].restore()
            except Exception:
                pass
        elif mode[0] == "edge":
            subprocess.Popen([edge_path(), f"--app={app.url}", "--window-size=720,960"])
        else:
            webbrowser.open(app.url)

    def quit_app():
        quit_ev.set()
        worker.stop.set()
        if tray[0]:
            try:
                tray[0].stop()
            except Exception:
                pass
        if win[0]:
            try:
                win[0].destroy()
            except Exception:
                pass

    def quit_for_update():
        quit_app()
        threading.Timer(5, lambda: os._exit(0)).start()   # 保險：視窗卡住也一定要讓出位置給新版
    app.on_quit = quit_for_update

    # 第二次開啟（雙擊 exe）：把視窗叫出來
    def listen():
        while True:
            try:
                c, _ = listener.accept()
                if c.recv(16).startswith(b"SHOW"):
                    show_window()
                c.close()
            except OSError:
                return
    threading.Thread(target=listen, daemon=True).start()

    # ---- 右下角圖示 ----
    tray = [None]
    if not headless:
        try:
            import pystray
            tray[0] = pystray.Icon("ClaudeMeter", fox_image(64), "Claude 用量顯示器", menu=pystray.Menu(
                pystray.MenuItem("打開視窗", lambda: show_window(), default=True),
                pystray.MenuItem("用瀏覽器打開", lambda: webbrowser.open(app.url)),
                pystray.MenuItem("立即更新用量", lambda: app.action("poll")),
                pystray.MenuItem("檢查 App 新版", lambda: (app.check_update(), show_window())),
                pystray.Menu.SEPARATOR,
                pystray.MenuItem("結束", lambda: quit_app()),
            ))
            tray[0].run_detached()
        except Exception as e:
            print(f"右下角圖示沒辦法建立（{e}）")
            tray[0] = None

    def tray_updater():                       # 滑鼠移到圖示上看用量；圖示底下的小條是 5 小時用量
        last = None
        while not quit_ev.wait(3):
            u = cm.STATUS.get("usage")
            if not tray[0]:
                continue
            if not u:                         # 太久沒拿到新用量：不要一直顯示舊數字
                if last != "none":
                    last = "none"
                    try:
                        tray[0].title = "Claude 用量：目前沒有最新資料"
                    except Exception:
                        pass
                continue
            try:
                tray[0].title = f"Claude 5 小時 {u['u5']:.0f}%　每週 {u['uw']:.0f}%"
                lv = round(u["u5"] / 5) * 5
                if lv != last:
                    last = lv
                    tray[0].icon = fox_image(64, u["u5"])
            except Exception:
                pass
    threading.Thread(target=tray_updater, daemon=True).start()

    if headless:
        quit_ev.wait()
        return

    # ---- 視窗 ----
    try:
        import webview
        w = webview.create_window("Claude 用量顯示器", app.url, width=720, height=960, min_size=(480, 600),
                                  hidden=hidden, background_color="#0b0d10")
        win[0] = w
        mode[0] = "webview"
        tip_shown = [False]

        def on_closing():
            if quit_ev.is_set() or not tray[0]:
                quit_ev.set()
                return True
            w.hide()                          # 關掉 = 縮到右下角
            if not tip_shown[0]:
                tip_shown[0] = True
                try:
                    tray[0].notify("還在背景執行，右下角的小狐狸點兩下可以再打開。要結束：右鍵 → 結束", "Claude 用量顯示器")
                except Exception:
                    pass
            return False
        w.events.closing += on_closing
        webview.start(private_mode=False, storage_path=str(DATA / "webview_data"))
    except Exception as e:
        print(f"內建視窗開不起來（{e}），改用 Edge／瀏覽器開設定頁")
        mode[0] = "edge" if edge_path() else "browser"
        if not hidden:
            show_window()
        quit_ev.wait()
    quit_app()


if __name__ == "__main__":
    main()
