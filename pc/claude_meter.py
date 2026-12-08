#!/usr/bin/env python3
"""
claude_meter.py — 把 Claude 用量和「現在誰在吃 token」送到 ESP32 用量顯示器

需要：Python 3.9+、pip install pyserial
（平常用 ClaudeMeter.exe 就好：它在背景跑這支程式，右下角有小圖示；這支也可以單獨在命令列跑）
用法：
  python claude_meter.py            自動找 ESP32 的序列埠
  python claude_meter.py --port COM5
  python claude_meter.py --demo     不碰 API，送假資料測試螢幕
  python claude_meter.py --list     列出所有序列埠

資料來源：
  - 5 小時 / 每週用量：用 Claude Code 的登入 token 問 https://api.anthropic.com/api/oauth/usage
    （非官方端點，Anthropic 可能隨時修改；只讀取，不會改動你的登入資料）
  - 哪個專案在吃 token：讀 ~/.claude/projects/ 底下的對話紀錄（JSONL），算最近 60 秒的 token
    （計算 input + output + cache 寫入，不含 cache 讀取）
  - 累計 token：同樣的紀錄從頭加總（只有這台電腦上的 Claude Code；App / 網頁版沒有本機紀錄）
  - 用量多久問一次：有在用 Claude 時約 60 秒，閒著 5 分鐘；被限流會自動放慢並記住
"""
import argparse
import hashlib
import json
import socket
import threading
from concurrent.futures import ThreadPoolExecutor
import shutil
import math
import os
import platform
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request
from collections import deque
from datetime import datetime
from pathlib import Path

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    sys.exit("缺少 pyserial，請先執行：pip install pyserial")

sys.path.insert(0, str(Path(__file__).resolve().parent))
import statusline  # noqa: E402  從 Claude Code 狀態列拿用量（不用打 API）
import pcstats  # noqa: E402  電腦效能（第 6 頁），只用系統內建的東西，不用另外安裝

# 打包成 exe 時，設定檔和快取放在 exe 旁邊
BASE = Path(sys.executable).parent if getattr(sys, "frozen", False) else Path(__file__).resolve().parent
NO_WINDOW = 0x08000000 if os.name == "nt" else 0      # Windows：叫 Claude Code 時不要跳出黑色視窗

# 給 ClaudeMeter.exe 用：狀態（顯示在視窗上）和要送給顯示器的設定指令
STATUS = {}
OUTBOX = deque()

SKIP_DIRS = {"windows", "program files", "program files (x86)", "programdata", "$recycle.bin",
             "system volume information", "node_modules", ".git", "appdata"}


def _search_drive(root, depth=5):
    """在磁碟裡往下找最多 depth 層，回傳所有叫 .claude 的資料夾"""
    found, level = [], [root]
    for _ in range(depth):
        nxt = []
        for d in level:
            try:
                for e in os.scandir(d):
                    if e.name == ".credentials.json" and e.is_file():
                        found.append(Path(d))          # 不叫 .claude 的設定資料夾（CLAUDE_CONFIG_DIR）也找得到
                        continue
                    if not e.is_dir(follow_symlinks=False):
                        continue
                    if e.name == ".claude":
                        found.append(Path(e.path))
                    elif e.name.lower() not in SKIP_DIRS:
                        nxt.append(e.path)
            except OSError:
                continue
        level = nxt[:800]
    return found


def _expiry_of(d):
    """讀某個 .claude 資料夾的登入到期時間（秒）；只讀到期時間，不讀也不印出 token"""
    try:
        v = json.loads((d / ".credentials.json").read_text(encoding="utf-8")).get("claudeAiOauth", {}).get("expiresAt")
        return int(v) / 1000 if v else 0
    except Exception:
        return None


def list_claude_dirs():
    cands = []
    if os.environ.get("CLAUDE_CONFIG_DIR"):
        cands.append(Path(os.environ["CLAUDE_CONFIG_DIR"]))
    cands.append(Path.home() / ".claude")
    if platform.system() == "Windows":
        for letter in "DEFGHIJKLMNOPQRSTUVWXYZ":
            root = f"{letter}:\\"
            if os.path.exists(root):
                cands += _search_drive(root)
    elif platform.system() == "Darwin":
        vols = Path("/Volumes")
        if vols.exists():
            for v in vols.iterdir():
                cands += _search_drive(str(v))
    seen, out = set(), []
    for c in cands:
        k = str(c).lower()
        if k in seen or not c.exists():
            continue
        seen.add(k)
        out.append((c, _expiry_of(c) if (c / ".credentials.json").exists() else None, (c / "projects").exists()))
    return out


def find_claude_dir(verbose=True):
    """所有找得到的 .claude 裡，選登入到期時間最晚的那個（本機和行動硬碟都會找）"""
    found = list_claude_dirs()
    with_cred = [f for f in found if f[1] is not None]
    best = max(with_cred, key=lambda f: f[1])[0] if with_cred else next((f[0] for f in found if f[2]), None)
    if verbose:
        if found:
            print("找到的 Claude Code 資料夾：")
            for d, exp, proj in found:
                st = "沒有登入資料" if exp is None else (f"登入到 {datetime.fromtimestamp(exp):%m/%d %H:%M}" +
                                                    ("（有效）" if exp > time.time() else "（已過期）"))
                print(f"  {'→' if d == best else ' '} {d}  {st}")
        drives = [f"{l}:" for l in "DEFGHIJKLMNOPQRSTUVWXYZ" if platform.system() == "Windows" and os.path.exists(f"{l}:\\")]
        if platform.system() == "Windows":
            print(f"有搜尋的磁碟：C:（使用者資料夾）{'、' + '、'.join(drives) if drives else '（沒有其他磁碟，行動硬碟有插上嗎？）'}")
        print(f"使用：{best}" if best else "還沒找到 Claude Code 資料夾（行動硬碟插上後會自動再找）")
    return best


CLAUDE_DIR = Path(os.environ.get("CLAUDE_CONFIG_DIR", Path.home() / ".claude"))
USAGE_URL = "https://api.anthropic.com/api/oauth/usage"
KNOWN_USB = ("CP210", "CH340", "CH910", "USB-SERIAL", "USB SERIAL", "USB2.0-SER", "UART", "JTAG")
KNOWN_VID = {0x10C4, 0x1A86, 0x303A, 0x0403}


# ---------------------------------------------------------------- 序列埠
def find_port():
    ports = list(serial.tools.list_ports.comports())
    for p in ports:
        desc = f"{p.description} {p.manufacturer or ''}".upper()
        if (p.vid in KNOWN_VID) or any(k in desc for k in KNOWN_USB):
            return p.device
    return ports[0].device if len(ports) == 1 else None


def open_serial(port):
    s = serial.Serial()
    s.port = port
    s.baudrate = 115200
    s.timeout = 0
    s.write_timeout = 2
    s.dtr = False      # 不要在開埠時把 ESP32 重開機
    s.rts = False
    s.open()
    return s


class UsbLink:
    """USB 線：背景執行緒一直讀，把 ESP32 的訊息印出來，把 App 請求的回應（A / K）交給等待的人
    App 的設定網頁透過 rpc() 呼叫 ESP32 的 API（跟 WiFi 的網頁同一套，見 meter.cpp「USB 線」）"""
    CHUNK = 512

    def __init__(self):
        self.ser, self.port, self.alive = None, None, False
        self.wlock, self.rpc_lock = threading.Lock(), threading.Lock()
        self.cv = threading.Condition()
        self.replies, self.next_id = {}, 1
        self.gen = 0                    # 每次重新連線 +1：舊的讀取執行緒看到不一樣就自己結束（不會兩個一起搶著讀）

    def is_open(self):
        return self.ser is not None and self.alive

    def open(self, port):
        s = open_serial(port)
        s.timeout = 0.05
        self.gen += 1
        self.ser, self.port, self.alive = s, port, True
        threading.Thread(target=self._read_loop, args=(self.gen, s), daemon=True).start()

    def close(self):
        self.alive = False
        s, self.ser = self.ser, None
        try:
            s and s.close()
        except Exception:
            pass
        with self.cv:
            self.cv.notify_all()

    def write(self, data):
        with self.wlock:
            try:
                self.ser.write(data)
                return True
            except Exception:
                self.close()
                return False

    def _deliver(self, rid, r):
        with self.cv:
            self.replies[rid] = r
            self.cv.notify_all()

    def _read_loop(self, gen, ser):
        buf, need = b"", None
        last, rep = None, 0                         # 同一行一直重複：只記一次＋次數
        while self.alive and gen == self.gen:
            try:
                chunk = ser.read(ser.in_waiting or 1)
            except Exception as e:
                if self.alive and gen == self.gen:
                    print(f"USB 斷線（{e}）")
                    self.close()
                break
            if not chunk:
                continue
            buf += chunk
            while True:
                if need:                                  # 正在收回應內容（可能是二進位）
                    rid, code, n = need
                    if len(buf) < n:
                        break
                    body, buf, need = buf[:n], buf[n:], None
                    self._deliver(rid, ("A", code, body))
                    continue
                i = buf.find(b"\n")
                if i < 0:
                    if len(buf) > 65536:
                        buf = b""
                    break
                line, buf = buf[:i].rstrip(b"\r"), buf[i + 1:]
                parts = line.split()
                if len(parts) == 4 and parts[0] == b"A" and all(x.isdigit() for x in parts[1:]):
                    rid, code, n = int(parts[1]), int(parts[2]), int(parts[3])
                    if n:
                        need = (rid, code, n)
                    else:
                        self._deliver(rid, ("A", code, b""))
                    continue
                if len(parts) == 2 and parts[0] == b"K" and parts[1].isdigit():
                    self._deliver(int(parts[1]), ("K",))
                    continue
                txt = line.decode("utf-8", "replace").strip()
                if not txt:
                    continue
                if txt == last:
                    rep += 1
                    if rep % 500 == 0:
                        print(f"[ESP32] （上一行又重複了 {rep} 次）")
                    continue
                if rep and rep % 500:
                    print(f"[ESP32] （上一行重複了 {rep} 次）")
                last, rep = txt, 0
                print(f"[ESP32] {txt}")

    def _wait(self, rid, timeout):
        with self.cv:
            self.cv.wait_for(lambda: rid in self.replies or not self.alive, timeout)
            if rid in self.replies:
                return self.replies.pop(rid)
        if not self.alive:
            raise ConnectionError("USB 斷線了")
        raise TimeoutError("顯示器沒有回應（韌體要 v7 以上，才能從 App 用 USB 設定）")

    def rpc(self, method, path, body=None, timeout=10, progress=None):
        """回傳 (狀態碼, 內容 bytes)；body 不是 None 就是上傳（一塊一塊送，等 ESP32 說 K 才送下一塊）"""
        if not self.is_open():
            raise ConnectionError("USB 沒有連上")
        with self.rpc_lock:
            rid = self.next_id
            self.next_id = self.next_id % 99999 + 1
            if body is None:
                self.write(f"R {rid} {method} {path}\n".encode())
                r = self._wait(rid, timeout)
                return (r[1], r[2]) if r[0] == "A" else (500, b"")
            try:
                self.write(f"R {rid} {method} {path} {len(body)}\n".encode())
                r = self._wait(rid, timeout)
                if r[0] == "A":
                    return r[1], r[2]
                for off in range(0, len(body), self.CHUNK):
                    part = body[off:off + self.CHUNK]
                    self.write(f"B {rid} {len(part)}\n".encode() + part)
                    r = self._wait(rid, 20)
                    if r[0] == "A":
                        return r[1], r[2]
                    if progress:
                        progress(off + len(part), len(body))
                self.write(f"E {rid}\n".encode())
                r = self._wait(rid, 60)
                return (r[1], r[2]) if r[0] == "A" else (500, b"")
            except TimeoutError:
                self.write(f"X {rid}\n".encode())        # 叫 ESP32 放棄這次上傳
                raise


LINKS = {}       # App 用：目前的 USB / WiFi 連線
USB_HOLD = threading.Event()   # App 在用 USB 燒錄韌體：先放開序列埠，燒完才重新連


# ---------------------------------------------------------------- WiFi 連線
DATA_PORT = 47800


class NetLink:
    """在背景找 ESP32（claude-meter.local → 上次的 IP → 掃描電腦所在的網段，包含行動熱點），找到就用 TCP 送資料"""

    def __init__(self):
        self.sock = None
        self.ip = None
        self.lock = threading.Lock()
        self.searching = False
        self.next_search = 0
        self.rx = b""

    @staticmethod
    def _probe(ip, timeout=0.4):
        try:
            s = socket.create_connection((ip, DATA_PORT), timeout=timeout)
            s.settimeout(1.0)
            hello = s.recv(64)
            if b"claude-meter" in hello:
                s.setblocking(False)
                return s
            s.close()
        except OSError:
            pass
        return None

    @staticmethod
    def _local_ips():
        ips = set()
        try:
            ips.update(i for i in socket.gethostbyname_ex(socket.gethostname())[2] if not i.startswith("127."))
        except OSError:
            pass
        try:   # 預設路由的介面
            u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            u.connect(("8.8.8.8", 80))
            ips.add(u.getsockname()[0])
            u.close()
        except OSError:
            pass
        ips.add("192.168.137.1")   # Windows 行動熱點的固定網段
        return ips

    def _search(self):
        found = None
        try:
            cands = []
            cached = load_cache().get("esp_ip")
            if cached:
                cands.append(cached)
            try:
                cands.append(socket.gethostbyname("claude-meter.local"))
            except OSError:
                pass
            for ip in cands:
                found = self._probe(ip, 0.8)
                if found:
                    self._attach(found, ip)
                    return
            # 掃描電腦所在的每個 /24 網段
            targets = []
            for my in self._local_ips():
                pre = my.rsplit(".", 1)[0]
                targets += [f"{pre}.{i}" for i in range(1, 255) if f"{pre}.{i}" != my]
            with ThreadPoolExecutor(max_workers=96) as ex:
                for ip, s in zip(targets, ex.map(self._probe, targets)):
                    if s and not found:
                        found = (s, ip)
                    elif s:
                        s.close()
            if found:
                self._attach(*found)
        finally:
            self.searching = False
            self.next_search = time.time() + 20

    def _attach(self, s, ip):
        with self.lock:
            self.sock, self.ip = s, ip
        save_cache(esp_ip=ip)
        print(f"[{datetime.now():%H:%M:%S}] WiFi 連上顯示器：{ip}")

    def tick(self):
        if self.sock is None and not self.searching and time.time() >= self.next_search:
            self.searching = True
            threading.Thread(target=self._search, daemon=True).start()

    def send(self, data: bytes):
        with self.lock:
            if not self.sock:
                return
            try:
                self.sock.sendall(data)
            except OSError:
                print(f"[{datetime.now():%H:%M:%S}] WiFi 跟顯示器斷線，重新尋找…")
                try:
                    self.sock.close()
                except OSError:
                    pass
                self.sock = None
                self.next_search = 0
                return
            try:
                self.rx += self.sock.recv(4096)
            except (BlockingIOError, OSError):
                pass
            while b"\n" in self.rx:
                line, self.rx = self.rx.split(b"\n", 1)
                t = line.decode("utf-8", "replace").strip()
                if t and not t.startswith("HELLO"):
                    print(f"[ESP32 WiFi] {t}")


# ---------------------------------------------------------------- 用量 API
def read_token():
    f = CLAUDE_DIR / ".credentials.json"
    try:
        if f.exists():
            return json.loads(f.read_text(encoding="utf-8")).get("claudeAiOauth", {}).get("accessToken")
    except Exception:
        pass
    if platform.system() == "Darwin":
        r = subprocess.run(["security", "find-generic-password", "-s", "Claude Code-credentials", "-w"],
                           capture_output=True, text=True)
        if r.returncode == 0:
            try:
                return json.loads(r.stdout).get("claudeAiOauth", {}).get("accessToken")
            except Exception:
                pass
    return os.environ.get("CLAUDE_CODE_OAUTH_TOKEN")


import appdata  # noqa: E402  資料放 %APPDATA%\ClaudeMeter，跟程式放哪裡無關
DATA = appdata.DATA
CACHE = DATA / "usage_cache.json"
LIFETIME = DATA / "lifetime.json"        # 累計 token：每個紀錄檔算了多少＋已被刪掉的舊紀錄總和
DISPLAY_CFG = DATA / "display.json"
DISPLAY_DEFAULT = {"brightness": 100, "sleep_brightness": 15,
                   "saturation": 130, "contrast": 110, "panel_gamma": 0, "pure_black": True,
                   "page3_layout": "C1"}
# 第 3 頁版面：original 原本、A 倒數為主、B 圓環、C1 時鐘＋上下兩條、C2 時鐘＋兩張卡
PAGE3_LAYOUTS = {"original": 0, "0": 0, "a": 1, "b": 2, "c1": 3, "c": 3, "c2": 4}


def page3_code(v):
    if isinstance(v, (int, float)) and not isinstance(v, bool):
        return max(0, min(4, int(v)))
    return PAGE3_LAYOUTS.get(str(v).strip().lower(), 3)


def load_display():
    """讀畫質設定；檔案不存在就建一個預設的"""
    if not DISPLAY_CFG.exists():
        try:
            DISPLAY_CFG.write_text(json.dumps(DISPLAY_DEFAULT, indent=2, ensure_ascii=False), encoding="utf-8")
        except OSError:
            pass
        return dict(DISPLAY_DEFAULT)
    try:
        user = json.loads(DISPLAY_CFG.read_text(encoding="utf-8"))
        d = dict(DISPLAY_DEFAULT)
        d.update(user)
        if set(DISPLAY_DEFAULT) - set(user):          # 舊檔案少了新設定：補上，保留你改過的數字
            DISPLAY_CFG.write_text(json.dumps(d, indent=2, ensure_ascii=False), encoding="utf-8")
        return d
    except Exception as e:
        print(f"display.json 格式有誤（{e}），先用預設值")
        return dict(DISPLAY_DEFAULT)


def display_line(d):
    return (f"C sat={int(d['saturation'])} con={int(d['contrast'])} "
            f"gam={int(d['panel_gamma'])} blk={1 if d['pure_black'] else 0} "
            f"bri={int(d['brightness'])} sbr={int(d['sleep_brightness'])} "
            f"p3={page3_code(d.get('page3_layout', 'C1'))}\n")


def load_cache():
    try:
        return json.loads(CACHE.read_text(encoding="utf-8"))
    except Exception:
        return {}


def load_lifetime():
    try:
        return json.loads(LIFETIME.read_text(encoding="utf-8"))
    except Exception:
        return {}


def save_lifetime(d):
    try:
        tmp = LIFETIME.with_suffix(".tmp")
        tmp.write_text(json.dumps(d), encoding="utf-8")
        tmp.replace(LIFETIME)
    except OSError:
        pass


def save_cache(**kw):
    c = load_cache()
    c.update(kw)
    try:
        CACHE.write_text(json.dumps(c), encoding="utf-8")
    except OSError:
        pass


def token_expiry():
    """讀登入資料裡的到期時間（毫秒 epoch），讀不到回傳 None"""
    try:
        d = json.loads((CLAUDE_DIR / ".credentials.json").read_text(encoding="utf-8"))
        v = d.get("claudeAiOauth", {}).get("expiresAt")
        return int(v) / 1000 if v else None
    except Exception:
        return None


def find_claude_cli():
    p = shutil.which("claude")
    if p:
        return p
    for c in (Path.home() / ".local" / "bin" / "claude.exe", Path.home() / ".local" / "bin" / "claude"):
        if c.exists():
            return str(c)
    return None


_last_nudge = 0


def _run_cli(args, timeout):
    import tempfile
    cli = find_claude_cli()
    if not cli:
        return None
    try:
        # 在空的暫存資料夾執行，不會讀到你的任何專案
        return subprocess.run([cli] + args, capture_output=True, text=True, timeout=timeout,
                              cwd=tempfile.gettempdir(), encoding="utf-8", errors="replace",
                              stdin=subprocess.DEVNULL, creationflags=NO_WINDOW)
    except Exception as e:
        print(f"執行 Claude Code 失敗：{e}")
        return None


def nudge_refresh(auto_ping=True):
    """登入過期時讓 Claude Code 命令列版自己續期：
    1. 先跑 claude auth status（不呼叫模型、不花用量）
    2. 還是過期就跑一次最小的 claude -p（用 Haiku、一句話，會用掉一點點用量，大約幾個小時才一次）"""
    global _last_nudge
    if time.time() - _last_nudge < 600:
        return False
    _last_nudge = time.time()
    if not find_claude_cli():
        print("這台電腦沒有 Claude Code 命令列版，沒辦法自動續期（雙擊 login_claude.bat 安裝並登入一次）")
        return False
    before = token_expiry() or 0

    def renewed():
        after = token_expiry() or 0
        if after > before and after > time.time():
            print(f"[{datetime.now():%H:%M}] 登入已自動續期，到 {datetime.fromtimestamp(after):%m/%d %H:%M}")
            return True
        return False

    _run_cli(["auth", "status"], 60)
    if renewed():
        return True
    if auto_ping:
        print(f"[{datetime.now():%H:%M}] 請 Claude Code 跑一句話來續期登入（Haiku，只用掉一點點用量）…")
        _run_cli(["-p", "ok", "--model", "haiku", "--max-turns", "1"], 180)
        if renewed():
            return True
    print("自動續期沒有成功：可能是登入本身失效了（例如在別處登出），雙擊 login_claude.bat 重新登入一次就好")
    return False


def iso_to_epoch(s):
    if not s:
        return 0
    try:
        return int(datetime.fromisoformat(s.replace("Z", "+00:00")).timestamp())
    except ValueError:
        return 0


def fetch_usage(token):
    req = urllib.request.Request(USAGE_URL, headers={
        "Authorization": f"Bearer {token}",
        "anthropic-beta": "oauth-2025-04-20",
        "User-Agent": "claude-usage-meter/1.0",
        "Accept": "application/json",
    })
    with urllib.request.urlopen(req, timeout=15) as r:
        d = json.load(r)
    five, week = d.get("five_hour") or {}, d.get("seven_day") or {}
    return {
        "u5": float(five.get("utilization") or 0), "r5": iso_to_epoch(five.get("resets_at")),
        "uw": float(week.get("utilization") or 0), "rw": iso_to_epoch(week.get("resets_at")),
        "at": int(time.time()),          # 這筆數字是什麼時候拿到的（判斷是不是過期的舊資料）
    }


FLOOR_FORGET = 6 * 3600  # 被限流後放慢的快速間隔，6 小時後就忘掉（以前會永遠卡在最慢）
ACTIVE_HOLD = 10 * 60    # 偵測到用量增加（App／網頁版在聊）後，10 分鐘內都用快速間隔（以前只有 3 分鐘）
MANUAL_MIN_GAP = 30      # 手動「立即更新」最短間隔（秒）
STALE_AFTER = 30 * 60   # 超過 30 分鐘沒拿到新的用量：螢幕改顯示「--」，不再顯示舊數字


def usage_for_display(usage, now=None):
    """把要送到螢幕的用量整理成「現在還成立」的數字：
    - 5 小時 / 每週區間的重設時間已經過了：那一格歸零（舊區間的 81% 已經不算了）
    - 太久沒拿到新資料（電腦睡眠、登入過期、斷網）：回傳 None，螢幕顯示「--」
    （v1.18 以前會一直顯示最後一次拿到的數字，筆電睡一覺起來就會卡在舊的 81%）"""
    if not usage:
        return None
    now = now or time.time()
    if now - usage.get("at", 0) > STALE_AFTER:
        return None
    u = dict(usage)
    if u.get("r5") and u["r5"] <= now:
        u["u5"], u["r5"] = 0.0, 0
    if u.get("rw") and u["rw"] <= now:
        u["uw"], u["rw"] = 0.0, 0
    return u


# ---------------------------------------------------------------- 專案紀錄掃描
def short_model(m):
    m = (m or "").lower()
    for k in ("opus", "sonnet", "haiku", "fable", "mythos"):
        if k in m:
            return k
    return re.sub(r"^claude-", "", m)[:10] or "?"


def clean_name(s, fallback="project"):
    # 螢幕字型只有英數字：中文等字元會拿掉，拿光了就用資料夾名稱
    s = re.sub(r"[^\x21-\x7e]+", "-", s)
    s = re.sub(r"[,;=]+", "-", s)
    s = re.sub(r"-{2,}", "-", s).strip("-")[:31]
    return s if len(s) >= 2 else fallback


def day_start():
    n = datetime.now()
    return n.replace(hour=0, minute=0, second=0, microsecond=0).timestamp()


def usage_tokens(u):
    """一則回覆用掉的 token：輸入＋輸出＋寫入快取＋讀取快取（跟 ccusage／官方統計的「總 token」一樣）。
    v1.21 以前沒算「讀取快取」，但 Claude Code 每一輪都會重讀整段對話，這部分常常佔總量的 7～9 成"""
    return sum(int(u.get(k) or 0) for k in
               ("input_tokens", "output_tokens", "cache_creation_input_tokens", "cache_read_input_tokens"))


class TokenBook:
    """同一則回覆在紀錄檔裡會寫好幾行（串流中途各寫一次，前面幾行的數字還不完整）。
    每則回覆只算一次：有 stop_reason（已完成）的那行為準；還沒完成就先用最新一行，之後再補差額。
    v1.21 以前是「第一行為準」，輸出 token 會少算"""

    def __init__(self):
        self.best = {}                  # key → (已完成?, token)

    def add(self, key, done, tok):
        """回傳這一行要加進總量多少（可能是 0 或補差額）"""
        if not key:
            return tok
        old = self.best.get(key)
        if old is None:
            self.best[key] = (done, tok)
            return tok
        if old[0] and not done:         # 已經有完成的那行了：後面的中途紀錄不理
            return 0
        self.best[key] = (done, tok)
        return tok - old[1]

    def __len__(self):
        return len(self.best)

    def clear(self):
        self.best.clear()


def entry_key(j):
    msg = j.get("message") or {}
    return (msg.get("id"), j.get("requestId")) if msg.get("id") else None


class Scanner:
    WINDOW = 60

    def __init__(self, root):
        self.root = root
        self.pos, self.tail = {}, {}
        self.seen = TokenBook()
        self.events = deque()           # (epoch, project, model, tokens)
        self.today = 0
        self.day = day_start()

    def _handle(self, line, fallback_proj):
        try:
            j = json.loads(line)
        except ValueError:
            return
        if j.get("type") != "assistant":
            return
        msg = j.get("message") or {}
        u = msg.get("usage") or {}
        if not u:
            return
        tok = self.seen.add(entry_key(j), bool(msg.get("stop_reason")), usage_tokens(u))
        if not tok:
            return
        ts = iso_to_epoch(j.get("timestamp")) or time.time()
        proj = clean_name(Path(j["cwd"]).name, fallback_proj) if j.get("cwd") else fallback_proj
        if ts >= self.day:
            self.today += tok
        if tok > 0 and ts >= time.time() - self.WINDOW:
            self.events.append((ts, proj, short_model(msg.get("model")), tok))

    def poll(self):
        if day_start() != self.day:           # 過午夜歸零
            self.day, self.today = day_start(), 0
        if not self.root.exists():
            return
        for f in self.root.rglob("*.jsonl"):
            try:
                st = f.stat()
            except OSError:
                continue
            if f not in self.pos:
                # 第一次看到：今天動過的檔案從頭讀（算今日總量），舊檔案跳過
                self.pos[f] = 0 if st.st_mtime >= self.day else st.st_size
                self.tail[f] = b""
            if st.st_size < self.pos[f]:      # 檔案被截短就重來
                self.pos[f], self.tail[f] = 0, b""
            if st.st_size == self.pos[f]:
                continue
            with open(f, "rb") as fh:
                fh.seek(self.pos[f])
                chunk = fh.read()
            self.pos[f] += len(chunk)
            data = self.tail[f] + chunk
            lines = data.split(b"\n")
            self.tail[f] = lines.pop()       # 最後一行可能還沒寫完
            fallback = clean_name(f.parent.name.split("-")[-1] or f.parent.name)
            for ln in lines:
                if ln.strip():
                    self._handle(ln.decode("utf-8", "replace"), fallback)
        cut = time.time() - self.WINDOW
        while self.events and self.events[0][0] < cut:
            self.events.popleft()
        if len(self.seen) > 200000:
            self.seen.clear()

    def top(self, n=3):
        agg = {}
        for _, p, m, t in self.events:
            a = agg.setdefault(p, [0, m])
            a[0] += t
            a[1] = m
        rows = sorted(((p, v[1], v[0]) for p, v in agg.items()), key=lambda r: -r[2])
        return [(p, m, int(t * 60 / self.WINDOW)) for p, m, t in rows[:n] if t > 0]


class Lifetime:
    """累計 token：在背景把所有對話紀錄從頭加總一次，之後每分鐘只讀新增的部分"""

    def __init__(self):
        self._reset(None)

    def _reset(self, root):
        self.root, self.total, self.ready = root, 0, False
        self.pos, self.tail, self.seen = {}, {}, TokenBook()
        self.owner, self.per_file = {}, {}            # 每則回覆算在哪個檔案、每個檔案算了多少
        st = load_lifetime()
        self.gone = int(st.get("gone") or 0)          # 已經被 Claude Code 刪掉的舊紀錄（30 天自動清理）
        self.saved = st.get("files") or {}
        # 被刪掉的紀錄裡有哪些回覆（短雜湊）：續接對話時舊回覆會被複製到新檔，重開 App 時不要再算一次
        self.gone_keys = list(st.get("gone_keys") or [])
        for h in self.gone_keys:
            self.seen.best[h] = (True, 0)
        self.dirty = False

    @staticmethod
    def _h(key):
        return hashlib.blake2s(repr(key).encode(), digest_size=6).hexdigest()

    def _forget_deleted(self, alive):
        """紀錄檔不見了（Claude Code 預設刪掉 30 天前的對話）：它算過的 token 留在「已刪除」裡，累計不會倒退"""
        root = str(self.root)
        for name in [n for n in self.saved if n.startswith(root) and n not in alive]:
            tok = self.saved.pop(name)
            self.gone += self.per_file.pop(name, int(tok))    # 這次有算到就用這次的數字，不然用上次存的
            self.dirty = True
        for f in [f for f in self.per_file if f not in alive]:
            self.gone += self.per_file.pop(f)
            self.dirty = True
        dead = {f for f in set(self.owner.values()) if f not in alive}
        if dead:
            for k in [k for k, f in self.owner.items() if f in dead]:
                self.gone_keys.append(self._h(k))
                del self.owner[k]
            del self.gone_keys[:-300000]                # 最多記 30 萬則（大約 4 MB）

    def save(self):
        if not self.dirty:
            return
        self.saved.update(self.per_file)
        save_lifetime({"gone": self.gone, "files": self.saved, "gone_keys": self.gone_keys})
        self.dirty = False

    def scan(self):
        if not self.root or not self.root.exists():
            return
        alive = set()
        for f in self.root.rglob("*.jsonl"):
            alive.add(str(f))
            try:
                size = f.stat().st_size
            except OSError:
                continue
            p = self.pos.get(f, 0)
            if size < p:                       # 檔案被截短：只從頭讀新的部分（已經算過的不扣回來）
                p, self.tail[f] = 0, b""
            if size == p:
                continue
            try:
                with open(f, "rb") as fh:
                    fh.seek(p)
                    chunk = fh.read()
            except OSError:
                continue
            self.pos[f] = p + len(chunk)
            lines = (self.tail.get(f, b"") + chunk).split(b"\n")
            self.tail[f] = lines.pop()
            for ln in lines:
                if b'"usage"' not in ln or b'"assistant"' not in ln:
                    continue
                try:
                    j = json.loads(ln)
                except ValueError:
                    continue
                msg = j.get("message") or {}
                u = msg.get("usage") or {}
                key = entry_key(j)
                if key and self._h(key) in self.seen.best:   # 已被刪掉的檔案算過了
                    continue
                d = self.seen.add(key, bool(msg.get("stop_reason")), usage_tokens(u))
                if d:
                    owner = self.owner.setdefault(key, str(f)) if key else str(f)
                    self.per_file[owner] = self.per_file.get(owner, 0) + d
                    self.dirty = True
        self._forget_deleted(alive)
        self.total = self.gone + sum(self.per_file.values())

    def run(self, get_root, stop):
        while not (stop and stop.is_set()):
            root = get_root()
            if root != self.root:
                self._reset(root)
            try:
                t0 = time.time()
                first = not self.ready
                self.scan()
                if self.root and self.root.exists():
                    self.save()
                if first and self.root and self.root.exists():
                    self.ready = True
                    save_cache(lt=self.total)
                    print(f"[{datetime.now():%H:%M:%S}] 累計 token：{self.total:,}（掃描 {time.time() - t0:.0f} 秒）")
                elif self.ready:
                    save_cache(lt=self.total)
            except Exception as e:
                print(f"累計 token 計算失敗：{e}")
            (stop.wait(60) if stop else time.sleep(60))


# ---------------------------------------------------------------- 主程式
def build_line(usage, projects, today, ce=0, lt=None):
    now = int(time.time())
    tz = int(datetime.now().astimezone().utcoffset().total_seconds())
    parts = [f"t={now}", f"tz={tz}", f"td={today}", f"ce={ce}"]
    if lt:
        parts.append(f"lt={lt}")
    usage = usage_for_display(usage)
    if usage:
        parts += ["ok=1", f"u5={usage['u5']:.1f}", f"r5={usage['r5']}", f"uw={usage['uw']:.1f}", f"rw={usage['rw']}"]
    else:
        parts.append("ok=0")
    parts.append("p=" + ";".join(f"{p},{m},{r}" for p, m, r in projects))
    return "U " + " ".join(parts) + "\n"


def demo_data(t):
    u5 = 50 + 45 * math.sin(t / 40)
    usage = {"u5": max(0, u5), "r5": int(time.time()) + 6200, "uw": 18 + 10 * math.sin(t / 200), "rw": int(time.time()) + 3 * 86400, "at": int(time.time())}
    phase = int(t / 30) % 3
    projects = [] if phase == 0 else [("esp32-meter", "sonnet", 2400 + int(600 * math.sin(t)))] if phase == 1 else \
        [("my-website", "opus", 5100), ("esp32-meter", "sonnet", 2400), ("data-script", "haiku", 600)]
    return usage, projects, 1_240_000 + int(t * 50)


def demo_board(t):
    """展示模式：假裝有三個室友，看得到排行榜長什麼樣子"""
    me5 = 50 + 45 * math.sin(t / 40)
    rows = [("Willy", me5, 18 + 10 * math.sin(t / 200), 1_240_000 + int(t * 50), 1),
            ("Alex", 72 + 20 * math.sin(t / 55), 61, 3_400_000, 2), ("Mei", 35, 22, 820_000, 0),
            ("Jun", 88 + 10 * math.sin(t / 30), 93, 5_100_000, 2)]
    rows.sort(key=lambda r: -r[1])
    return "L s=0 n=4 r=" + ";".join(f"{i + 1},{n},{int(round(a))},{int(round(b))},{c},{f}"
                                     for i, (n, a, b, c, f) in enumerate(rows)) + "\n"


def main(argv=None, stop=None):
    ap = argparse.ArgumentParser(description="Claude 用量 → ESP32 顯示器")
    ap.add_argument("--port")
    ap.add_argument("--demo", action="store_true", help="送假資料測試螢幕")
    ap.add_argument("--list", action="store_true", help="列出序列埠")
    ap.add_argument("--interval", type=float, default=2.0, help="多久送一次資料（秒）")
    ap.add_argument("--usage-every", type=int, default=300, help="閒著的時候多久問一次用量 API（秒）")
    ap.add_argument("--usage-fast", type=int, default=60, help="有在用 Claude 的時候多久問一次（秒；被限流會自動放慢）")
    ap.add_argument("--dry-run", action="store_true", help="不開序列埠，只把要送的資料印出來")
    ap.add_argument("--diagnose", action="store_true", help="檢查登入資料和用量 API，印出結果就結束")
    ap.add_argument("--no-auto-renew", action="store_true", help="登入過期時不要自動叫 Claude Code 跑一句話續期")
    ap.add_argument("--no-usb", action="store_true", help="不用 USB，只用 WiFi")
    ap.add_argument("--no-wifi", action="store_true", help="不用 WiFi，只用 USB")
    ap.add_argument("--no-statusline", action="store_true",
                    help="不要在 Claude Code 裝狀態列（已經裝的會拿掉）；用量只靠用量 API")
    ap.add_argument("--no-pcstats", action="store_true", help="不要送電腦效能（CPU / RAM / GPU）到第 6 頁")
    a = ap.parse_args(argv)
    if stop is None:                 # 直接跑 start_meter.bat：舊版放在程式旁邊的設定，第一次複製到 %APPDATA%\ClaudeMeter
        appdata.migrate()

    if a.diagnose:
        print("=== 登入診斷（不會印出你的 token）===")
        print(f"現在時間：{datetime.now():%m/%d %H:%M}")
        d = find_claude_dir()
        if not d:
            return
        globals()["CLAUDE_DIR"] = d
        logs = list((d / "projects").rglob("*.jsonl")) if (d / "projects").exists() else []
        if logs:
            newest = max(f.stat().st_mtime for f in logs)
            print(f"本機 Claude Code 對話紀錄：{len(logs)} 個，最近一次 {datetime.fromtimestamp(newest):%m/%d %H:%M}")
        else:
            print("本機 Claude Code 對話紀錄：沒有（桌面 App / 網頁版的對話不會留在這裡，「誰在吃」會改用用量變化偵測）")
        exp = token_expiry()
        print(f"登入檔：{d / '.credentials.json'}  {'存在' if (d / '.credentials.json').exists() else '不存在'}")
        if exp:
            print(f"到期時間：{datetime.fromtimestamp(exp):%m/%d %H:%M}（{'還有效' if exp > time.time() else '已過期'}）")
        tok = read_token()
        if not tok:
            print("讀不到 token：這個資料夾沒有登入資料")
            return
        c = load_cache()
        if c.get("blocked_until", 0) > time.time():
            print(f"目前被限流中，還要等 {int(c['blocked_until'] - time.time())} 秒，先不打 API")
            return
        try:
            save_cache(last_call=time.time())
            u = fetch_usage(tok)
            save_cache(usage=u, blocked_until=0)
            print(f"用量 API：成功！5 小時 {u['u5']:.0f}%、每週 {u['uw']:.0f}%")
        except urllib.error.HTTPError as e:
            try:
                body = e.read().decode("utf-8", "replace")[:200]
            except Exception:
                body = ""
            print(f"用量 API：HTTP {e.code}  {body}")
            if e.code == 429:
                save_cache(blocked_until=time.time() + 600)
        except Exception as e:
            print(f"用量 API 連不上：{e}")
        return

    if a.list:
        for p in serial.tools.list_ports.comports():
            print(f"{p.device:12} {p.description}  VID={p.vid and hex(p.vid)}")
        return

    global CLAUDE_DIR
    found = None if a.demo else find_claude_dir()
    if found:
        CLAUDE_DIR = found
    use_sl = not (a.demo or a.dry_run or a.no_statusline)

    def setup_statusline():
        if a.demo or a.dry_run:
            return
        r = statusline.ensure(CLAUDE_DIR, on=use_sl)
        if r == "other":
            print("Claude Code 已經有你自己的狀態列，沒有動它；用量照舊從用量 API 取得"
                  "（想要即時又不被限流：把自己的狀態列拿掉，重開 App）")
    setup_statusline()
    sl_seen = False
    scanner = Scanner(CLAUDE_DIR / "projects")
    usage, backoff = None, a.usage_every
    cache = {} if a.demo else load_cache()
    if cache.get("usage"):
        usage = cache["usage"]          # 先顯示上次的數字，重開程式不用等
    # 多久問一次用量：有在用（本機 Claude Code 在跑，或上次用量有增加）就快，閒著就慢
    last_call = cache.get("last_call", 0)
    hold_until = cache.get("blocked_until", 0)          # 被限流或出錯時，這之前都不問
    fast_floor = cache.get("fast_floor", 0)              # 曾經被限流：快速模式不要比這個更快
    if fast_floor and time.time() - cache.get("fast_floor_at", 0) > FLOOR_FORGET:
        fast_floor = 0                                   # 很久以前的限流：忘掉，恢復設定的快速間隔
    ok_streak = 0                                        # 連續成功幾次（用來慢慢把 fast_floor 降回來）
    last_active = 0
    active_until = 0                                     # 用量有增加（App／網頁版在用）：這之前都算使用中
    limited_until = 0                                    # 被限流到什麼時候（顯示用）

    def cur_interval():
        if time.time() - last_active < 180 or time.time() < active_until:
            return min(a.usage_every, max(a.usage_fast, fast_floor))
        return a.usage_every

    def usage_due():
        return max(hold_until, last_call + cur_interval())
    lifetime = None
    if not a.demo:
        lifetime = Lifetime()
        threading.Thread(target=lifetime.run, args=(lambda: CLAUDE_DIR / "projects", stop), daemon=True).start()
    if usage_due() > time.time() and not a.demo:
        print(f"上次查詢不久前，{int(usage_due() - time.time())} 秒後再問用量 API（先顯示上次的數字）")
    usb, t0 = UsbLink(), time.time()
    LINKS["usb"] = usb
    next_search = time.time() + 60
    next_port_try, usb_warned = 0, False
    net = None if (a.no_wifi or a.dry_run) else NetLink()
    LINKS["net"] = net
    if net:
        print("WiFi：會自動尋找顯示器（同一個網路或你的行動熱點）")
    disp_mtime, disp_sent, disp_line = None, 0, ""
    import leaderboard
    board = leaderboard.get_board(DATA)                 # 多台顯示器排行榜（預設關閉，App 裡打開）
    pcs = None                                       # 電腦效能（第 6 頁）：背景每 2 秒讀一次
    if not a.no_pcstats and not a.demo:
        try:
            pcs = pcstats.shared()
            for n in pcs.notes:
                print(f"電腦效能：{n}")
        except Exception as e:
            print(f"電腦效能讀不到（{e}），第 6 頁先不顯示")
    last_u5, last_r5, ce = (usage or {}).get("u5"), (usage or {}).get("r5"), 0
    manual_try = 0                                       # 限流中手動更新：原本要等到的時間（失敗就回到這裡）

    while not (stop and stop.is_set()):
        try:
            if USB_HOLD.is_set():
                if usb.is_open():
                    usb.close()
                    print("USB 先放開（App 正在燒錄韌體）")
                next_port_try = time.time() + 2
            elif not a.dry_run and not a.no_usb and not usb.is_open() and time.time() >= next_port_try:
                next_port_try = time.time() + 5
                port = a.port or find_port()
                if port:
                    try:
                        usb.open(port)
                        print(f"USB 連上 {port}")
                    except (serial.SerialException, OSError) as e:
                        if not usb_warned:
                            print(f"USB {port} 打不開（{e}）：Arduino IDE 的序列埠監控視窗開著嗎？會繼續用 WiFi")
                            usb_warned = True
            if net:
                net.tick()

            if not a.demo and time.time() >= next_search:
                next_search = time.time() + 60
                exp = token_expiry()
                if (not (CLAUDE_DIR / ".credentials.json").exists() and not (CLAUDE_DIR / "projects").exists()) \
                        or (exp is not None and exp < time.time()):
                    found = find_claude_dir(verbose=False)
                    if found and found != CLAUDE_DIR:
                        CLAUDE_DIR = found
                        scanner = Scanner(CLAUDE_DIR / "projects")
                        last_call = hold_until = 0
                        print(f"找到 Claude Code 資料夾：{CLAUDE_DIR}")
                        setup_statusline()

            if a.demo:
                usage, projects, today = demo_data(time.time() - t0)
            else:
                scanner.poll()
                projects, today = scanner.top(), scanner.today
                if projects or ce > 0:
                    last_active = time.time()
                exp_now = token_expiry()
                if exp_now and exp_now - time.time() < 600 and find_claude_cli():
                    nudge_refresh(not a.no_auto_renew)
                # Claude Code 狀態列送來的用量：即時、不用打 API。有新的就用它，用量 API 順延
                sl = statusline.read() if use_sl else None
                if sl and sl["at"] > (usage or {}).get("at", 0):
                    usage = sl
                    last_u5, last_r5 = sl["u5"], sl["r5"]       # 本機 Claude Code 用掉的，不要算成 App / 網頁版
                    last_call = max(last_call, sl["at"])
                    save_cache(usage=usage)
                    if not sl_seen:
                        sl_seen = True
                        print(f"[{datetime.now():%H:%M:%S}] 用量改從 Claude Code 狀態列取得：5h {sl['u5']:.0f}%  週 {sl['uw']:.0f}%"
                              "（Claude Code 在跑時即時更新，不會被限流）")
                if STATUS.pop("poll_now", False):         # App 按了「立即更新」
                    if time.time() >= hold_until:
                        last_call = 0
                    elif time.time() - last_call >= MANUAL_MIN_GAP:
                        # 被限流中也讓手動更新試一次（這個 API 常常回 429 但馬上又好了）；
                        # 失敗的話維持原本的等待時間，不會越等越久
                        last_call, hold_until, manual_try = 0, 0, hold_until
                        print(f"[{datetime.now():%H:%M:%S}] 限流中，手動更新先試一次")
                    else:
                        print(f"[{datetime.now():%H:%M:%S}] 剛剛才問過，{int(MANUAL_MIN_GAP - (time.time() - last_call))} 秒後再按一次")

                if time.time() >= usage_due():
                    token = read_token()
                    used_interval = cur_interval()
                    if not token:
                        print("找不到 Claude Code 的登入資料：行動硬碟插上了嗎？只顯示專案資訊，60 秒後再找。")
                        usage, hold_until = None, time.time() + 60
                    else:
                        try:
                            last_call = time.time()
                            save_cache(last_call=last_call)
                            usage = fetch_usage(token)
                            # App / 網頁版偵測：5 小時用量比上次多，就代表有在用（同一個 5 小時區間才比）
                            if last_u5 is not None and usage["r5"] == last_r5:
                                ce = max(0, int(round((usage["u5"] - last_u5) * 10)))
                            else:
                                ce = 0
                            last_u5, last_r5 = usage["u5"], usage["r5"]
                            if ce > 0:
                                last_active = time.time()
                                active_until = time.time() + ACTIVE_HOLD
                            backoff = a.usage_every
                            hold_until = manual_try = 0
                            ok_streak += 1
                            if fast_floor and ok_streak >= 10:   # 一陣子沒被限流：快速模式慢慢加快回來
                                fast_floor = max(a.usage_fast, fast_floor - 15)
                                if fast_floor <= a.usage_fast:
                                    fast_floor = 0
                                ok_streak = 0
                                save_cache(fast_floor=fast_floor)
                            save_cache(usage=usage, blocked_until=0)
                            print(f"[{datetime.now():%H:%M:%S}] 5h {usage['u5']:.0f}%  週 {usage['uw']:.0f}%"
                                  f"  （下次 {cur_interval()} 秒後）")
                        except urllib.error.HTTPError as e:
                            ok_streak = 0
                            if e.code == 429 and manual_try:     # 手動試的那次也被限流：回到原本的等待
                                hold_until = limited_until = manual_try
                                manual_try = 0
                                save_cache(blocked_until=hold_until)
                                print(f"還在限流，{int(hold_until - time.time())} 秒後再自動試")
                                continue
                            if e.code == 429:
                                ra = e.headers.get("Retry-After") if e.headers else None
                                wait = int(ra) if ra and ra.isdigit() else min(backoff * 2, 1800)
                                backoff = max(wait, a.usage_every)
                                hold_until = limited_until = time.time() + backoff
                                if used_interval < a.usage_every:    # 快速模式被限流：以後快速模式慢一點
                                    fast_floor = min(a.usage_every, max(int(used_interval * 1.5), 90))
                                    print(f"快速更新太頻繁了，之後使用中改成每 {fast_floor} 秒一次")
                                save_cache(blocked_until=hold_until, fast_floor=fast_floor, fast_floor_at=time.time())
                                print(f"用量 API 被限流，{backoff // 60} 分 {backoff % 60} 秒後再試"
                                      f"{'（螢幕先顯示上次的數字）' if usage else ''}")
                            elif e.code in (401, 403):
                                try:
                                    body = e.read().decode("utf-8", "replace")[:160]
                                except Exception:
                                    body = ""
                                exp = token_expiry()
                                if exp and exp < time.time() and nudge_refresh(not a.no_auto_renew):
                                    hold_until, last_call = time.time() + 5, 0
                                    continue
                                if exp and exp < time.time():
                                    print(f"登入憑證在 {datetime.fromtimestamp(exp):%m/%d %H:%M} 過期了。"
                                          "打開 Claude Code 送一則訊息，它會自動更新，這裡 2 分鐘內會自己接上。")
                                elif "scope" in body:
                                    print("這組登入沒有讀取用量的權限（可能是用 setup-token 或 API key 登入的）。"
                                          "請在 Claude Code 裡用 /login 改成一般帳號登入。")
                                else:
                                    print(f"用量 API 拒絕存取（HTTP {e.code}）：{body or '沒有說明'}。"
                                          "先試著打開 Claude Code 送一則訊息，再看這裡會不會接上。")
                            else:
                                print(f"用量 API 錯誤 {e.code}")
                            hold_until = max(hold_until, time.time() + backoff)
                        except Exception as e:
                            print(f"用量 API 連不上：{e}")
                            hold_until = time.time() + 60

            lt = (lifetime.total if lifetime and lifetime.ready else cache.get("lt")) if not a.demo else 12_450_000
            line = build_line(usage, projects, today, 0 if a.demo else ce, lt)
            pc = {}
            if a.demo and not a.no_pcstats:
                pc = pcstats.demo_stats(time.time() - t0)
            elif pcs:
                pc = pcs.snapshot()
            if pc:
                line = pcstats.build_stats_line(pc) + line
            if a.demo:
                line += demo_board(time.time() - t0)
            else:
                board.update(usage_for_display(usage), today, bool((projects and projects[0][2]) or ce > 0), lt)
                line += board.line()
            while OUTBOX:                                   # App 改的設定（休眠時間、亮度…）
                line = OUTBOX.popleft() + line
            STATUS.update(usage=usage_for_display(usage), projects=projects, today=today, ce=ce, lt=lt,
                          lt_ready=bool(a.demo or (lifetime and lifetime.ready)), usb=usb.port if usb.is_open() else None,
                          wifi=(net.ip if net and net.sock else None), exp=None if a.demo else token_expiry(),
                          next_usage=None if a.demo else usage_due(), interval=None if a.demo else cur_interval(),
                          blocked=None if a.demo else (limited_until if limited_until > time.time() else None),
                          claude_dir=str(CLAUDE_DIR), demo=a.demo, pc=pc)
            # 畫質設定：只有 display.json 被改過才送（設定網頁改的值才不會被蓋掉）
            try:
                mt = DISPLAY_CFG.stat().st_mtime if DISPLAY_CFG.exists() else None
            except OSError:
                mt = None
            if mt and mt != disp_mtime:
                if disp_mtime is None:
                    disp_mtime = load_cache().get("disp_sent_mtime", mt)   # 程式剛啟動：只有程式關著時改過才送
                if mt != disp_mtime:
                    dl = display_line(load_display())
                    print(f"[{datetime.now():%H:%M:%S}] 套用 display.json：{dl.strip()[2:]}")
                    line = dl + line
                    save_cache(disp_sent_mtime=mt)
                disp_mtime = mt
            if a.dry_run:
                print(line, end="")
            else:
                data = line.encode("ascii", "replace")
                if usb.is_open() and not USB_HOLD.is_set() and not usb.write(data):
                    print("USB 斷線，5 秒後重新尋找")
                if net:
                    net.send(data)
            (stop.wait(a.interval) if stop else time.sleep(a.interval))
        except serial.SerialException as e:
            print(f"序列埠斷線（{e}），3 秒後重連")
            usb.close()
            time.sleep(3)
        except KeyboardInterrupt:
            print("\n結束")
            break
    usb.close()


if __name__ == "__main__":
    main()
