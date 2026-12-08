"""多台顯示器連動：同一個網路裡的 ClaudeMeter 互相分享用量，排出排行榜

做法（全部在電腦端，所以 USB 模式和 WiFi 模式的顯示器都能用）：
  - 每台電腦每 5 秒用 UDP 廣播一小包 JSON（暱稱、5 小時 %、每週 %、今天的 token、是不是正在用）
  - 同時聽同一個 port，收到別人的就記下來；40 秒沒聽到就當作離線
  - 排好名次後，用一行 "L ..." 送給顯示器（第 5 頁「排行榜」），App 的設定網頁也看得到完整名單

隱私：預設關閉，要自己在 App 裡打開才會送出；只送上面那幾個數字和暱稱，不送專案名稱、token 或帳號。
「群組密語」：只有密語一樣的人看得到彼此（宿舍網路上其他陌生人看不到）；送出去的是密語的雜湊，不是密語本身。

跨網路（net）：不在同一個網路的朋友，透過公開的 MQTT 中繼站交換（見 lb_internet.py），一定要設群組密語，內容會用密語加密。

設定存在 pc/leaderboard.json（App 的設定網頁會改它；只用 start_meter.bat 的人可以手動編輯）：
  {"on": true, "name": "Willy", "group": "302寢", "sort": "u5", "peers": ["192.168.1.23"], "net": true}
peers：宿舍網路擋廣播時，手動填室友電腦的 IP（可以寫 IP:port）
broker：跨網路用的中繼站（預設 broker.emqx.io），可以改成自己架的 MQTT 伺服器
"""
import hashlib
import json
import os
import re
import secrets
import socket
import threading
import time
from pathlib import Path

LB_PORT = 47820
PROTO = 1
ANNOUNCE_EVERY = 5          # 秒
PEER_TIMEOUT = 40           # 秒沒聽到就移除
NET_EVERY = 15              # 跨網路：幾秒送一次（公開中繼站，不要太頻繁）
NET_TIMEOUT = 90
MAX_PEERS = 32
MAX_ROWS = 5                # 送給顯示器的列數（螢幕放得下 5 列）
SORTS = ("u5", "uw", "td")
SORT_CODE = {"u5": 0, "uw": 1, "td": 2}
DEFAULT_CFG = {"on": False, "name": "", "group": "", "sort": "u5", "peers": [], "net": False, "broker": ""}


def screen_name(name, pid):
    """螢幕只有英數字型：留下英數和 _ - . ，最多 9 個字；全部是中文就用 P-編號"""
    s = re.sub(r"[^A-Za-z0-9_.\-]", "", (name or "").replace(" ", "_"))[:9]
    return s or ("P-" + pid[:3].upper())


def _num(v, lo, hi):
    try:
        f = float(v)
    except (TypeError, ValueError):
        return None
    if f != f:                   # NaN
        return None
    return max(lo, min(hi, f))


def group_tag(group):
    g = (group or "").strip()
    return hashlib.sha256(("claude-meter:" + g).encode("utf-8")).hexdigest()[:12] if g else ""


class Board:
    def __init__(self, cfg_path, port=LB_PORT, log=print):
        self.cfg_path = Path(cfg_path)
        self.port = port
        self.log = log
        self.lock = threading.Lock()
        self.peers = {}             # id → dict
        self.learned = {}           # 收過封包的對方位址 → 最後時間（單向廣播被擋時改用直接傳）
        self.me = {}
        self.sock = None
        self.err = ""
        self.started = False
        self.last_send = 0
        self.last_net = 0
        self.relay = None
        self.relay_key = None
        self.stop_ev = threading.Event()
        self.cfg = self._load()

    # ---------- 設定 ----------
    def _load(self):
        c = dict(DEFAULT_CFG)
        try:
            c.update(json.loads(self.cfg_path.read_text(encoding="utf-8")))
        except Exception:
            pass
        if not re.fullmatch(r"[0-9a-f]{8}", str(c.get("id", ""))):
            c["id"] = secrets.token_hex(4)          # 這台電腦的隨機編號（不是帳號，只用來分辨誰是誰）
            self._save(c)
        if c.get("sort") not in SORTS:
            c["sort"] = "u5"
        return c

    def _save(self, c=None):
        try:
            self.cfg_path.write_text(json.dumps(c or self.cfg, ensure_ascii=False, indent=2), encoding="utf-8")
        except OSError:
            pass

    @property
    def id(self):
        return self.cfg["id"]

    def set_cfg(self, q):
        """App 設定網頁送來的：on=1 name=.. group=.. sort=u5 peers=a,b"""
        with self.lock:
            c = self.cfg
            if "on" in q:
                c["on"] = str(q["on"]) in ("1", "true", "True")
            if "name" in q:
                c["name"] = str(q["name"]).strip()[:16]
            if "group" in q:
                new = str(q["group"]).strip()[:32]
                if new != c.get("group"):
                    self.peers.clear()               # 換群組：舊群組的人不算了
                c["group"] = new
            if "net" in q:
                c["net"] = str(q["net"]) in ("1", "true", "True")
            if "broker" in q:
                b = str(q["broker"]).strip()
                c["broker"] = b if re.fullmatch(r"[A-Za-z0-9.\-]{0,64}", b) else c.get("broker", "")
            if "sort" in q and q["sort"] in SORTS:
                c["sort"] = q["sort"]
            if "peers" in q:
                items = re.split(r"[\s,;，、]+", str(q["peers"]))
                c["peers"] = [p for p in items if p and re.fullmatch(r"[A-Za-z0-9.\-:]{1,64}", p)][:16]
            if not c["on"]:
                self.peers.clear()
            self._save()
            self.last_send = self.last_net = 0       # 馬上廣播一次
        self.ensure_started()
        self._sync_relay()

    # ---------- 網路 ----------
    def ensure_started(self):
        if self.started or not self.cfg.get("on"):
            return
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            s.bind(("", self.port))
            s.settimeout(1.0)
        except OSError as e:
            self.err = f"UDP {self.port} 開不起來：{e}"
            self.log(f"[排行榜] {self.err}")
            return
        self.sock, self.started, self.err = s, True, ""
        threading.Thread(target=self._recv_loop, daemon=True).start()
        self.log(f"[排行榜] 已開啟：在同一個網路找其他顯示器（UDP {self.port}）")

    # ---------- 跨網路 ----------
    def _sync_relay(self):
        c = self.cfg
        want = bool(c.get("on") and c.get("net") and (c.get("group") or "").strip())
        key = (c.get("group", "").strip(), c.get("broker") or "") if want else None
        if key == self.relay_key:
            return
        if self.relay:
            self.relay.close()
            self.relay = None
        self.relay_key = key
        if want:
            import lb_internet
            self.relay = lb_internet.Relay(key[0], lambda d: self.handle(d, ("net", 0), "net"),
                                           broker=key[1] or lb_internet.DEFAULT_BROKER, log=self.log)
            self.log(f"[排行榜] 跨網路：連到中繼站 {self.relay.broker}")

    def net_state(self):
        c = self.cfg
        if not c.get("net"):
            return ""
        if not (c.get("group") or "").strip():
            return "跨網路要先設定群組密語（朋友填一樣的）"
        return self.relay.state if self.relay else "準備中…"

    def close(self):
        self.stop_ev.set()
        if self.relay:
            self.relay.close()
        if self.sock:
            try:
                self.sock.close()
            except OSError:
                pass

    @staticmethod
    def _local_ips():
        ips = set()
        try:
            ips.update(i for i in socket.gethostbyname_ex(socket.gethostname())[2] if not i.startswith("127."))
        except OSError:
            pass
        try:
            u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            u.connect(("8.8.8.8", 80))
            ips.add(u.getsockname()[0])
            u.close()
        except OSError:
            pass
        return ips

    def _targets(self):
        t = {("255.255.255.255", self.port)}
        for ip in self._local_ips():                      # 每個網卡的 /24 廣播位址（有些路由器只轉這種）
            t.add((ip.rsplit(".", 1)[0] + ".255", self.port))
        for p in self.cfg.get("peers") or []:             # 手動填的室友 IP
            host, _, port = p.partition(":")
            try:
                t.add((socket.gethostbyname(host), int(port) if port.isdigit() else self.port))
            except OSError:
                pass
        now = time.time()
        for addr, at in list(self.learned.items()):
            if now - at < 120:
                t.add(addr)
            else:
                self.learned.pop(addr, None)
        return t

    def _packet(self):
        c, m = self.cfg, self.me
        return json.dumps({"cm": "lb", "v": PROTO, "id": c["id"], "g": group_tag(c.get("group")),
                           "name": (c.get("name") or "").strip()[:16], "u5": m.get("u5"), "uw": m.get("uw"),
                           "td": m.get("td", 0), "lt": m.get("lt"), "eat": 1 if m.get("eat") else 0}, ensure_ascii=False).encode("utf-8")

    def _send(self):
        if not self.sock:
            return
        data = self._packet()
        for addr in self._targets():
            try:
                self.sock.sendto(data, addr)
            except OSError:
                pass                                       # 某張網卡不能廣播：跳過

    def _recv_loop(self):
        while not self.stop_ev.is_set():
            try:
                data, addr = self.sock.recvfrom(2048)
            except socket.timeout:
                continue
            except OSError:
                if self.stop_ev.is_set():
                    return
                time.sleep(1)
                continue
            self.handle(data, addr)

    def handle(self, data, addr, via="lan"):
        """收到一包：檢查格式、群組，記下來（壞掉或不認識的直接丟掉）"""
        if not self.cfg.get("on") or len(data) > 1024:
            return False
        try:
            j = json.loads(data.decode("utf-8"))
        except (UnicodeDecodeError, ValueError):
            return False
        if not isinstance(j, dict) or j.get("cm") != "lb" or j.get("v") != PROTO:
            return False
        pid = str(j.get("id", ""))
        if not re.fullmatch(r"[0-9a-f]{8}", pid) or pid == self.id:
            return False
        if j.get("g", "") != group_tag(self.cfg.get("group")):
            return False
        name = str(j.get("name") or "").strip()[:16]
        name = "".join(ch for ch in name if ch.isprintable())
        row = {"id": pid, "name": name, "u5": _num(j.get("u5"), 0, 100), "uw": _num(j.get("uw"), 0, 100),
               "td": int(_num(j.get("td"), 0, 1e12) or 0), "lt": _num(j.get("lt"), 0, 1e15), "eat": bool(j.get("eat")), "ip": addr[0], "seen": time.time(),
               "via": via}
        with self.lock:
            if pid not in self.peers and len(self.peers) >= MAX_PEERS:
                return False
            old = self.peers.get(pid)
            if old and old.get("via") == "lan" and via == "net" and time.time() - old["seen"] < PEER_TIMEOUT:
                row["via"] = "lan"                            # 同網路也找得到：以區網為主
            if not old:
                self.log(f"[排行榜] 找到 {name or pid}（{'跨網路' if via == 'net' else addr[0]}）")
            self.peers[pid] = row
            if via == "lan":
                self.learned[(addr[0], addr[1])] = time.time()
        return True

    # ---------- 每 2 秒：主程式更新自己的數字 ----------
    def update(self, usage, today, eating, lifetime=None):
        self.me = {"u5": round(usage["u5"], 1) if usage else None, "uw": round(usage["uw"], 1) if usage else None,
                   "td": int(today or 0), "lt": int(lifetime) if lifetime else None, "eat": bool(eating)}
        if not self.cfg.get("on"):
            return
        self.ensure_started()
        if time.time() - self.last_send >= ANNOUNCE_EVERY:
            self.last_send = time.time()
            self._send()
        self._sync_relay()
        if self.relay and time.time() - self.last_net >= NET_EVERY:
            self.last_net = time.time()
            self.relay.publish(self._packet())

    def rows(self):
        """排好名次的完整名單（自己也在裡面）"""
        now = time.time()
        with self.lock:
            for k in [k for k, p in self.peers.items()
                      if now - p["seen"] > (NET_TIMEOUT if p.get("via") == "net" else PEER_TIMEOUT)]:
                self.log(f"[排行榜] {self.peers[k]['name'] or k} 離線了")
                self.peers.pop(k)
            others = [dict(p) for p in self.peers.values()]
        me = dict(self.me, id=self.id, name=(self.cfg.get("name") or "").strip()[:16], me=True)
        allr = others + [me]
        key = self.cfg.get("sort", "u5")
        allr.sort(key=lambda r: (r.get(key) is None, -(r.get(key) or 0), r.get("name") or r["id"]))
        for i, r in enumerate(allr):
            r["rank"] = i + 1
            r.setdefault("me", False)
            r["screen"] = screen_name(r.get("name"), r["id"])
            r.pop("seen", None)
        return allr

    def line(self):
        """送給顯示器的一行：L s=0 n=4 r=名次,名字,5h%,週%,今日token,旗標;...（旗標 1 = 自己、2 = 正在用）
        沒開排行榜：L n=0（顯示器把第 5 頁藏起來）"""
        if not self.cfg.get("on"):
            return "L n=0\n"
        allr = self.rows()
        show = allr[:MAX_ROWS]
        if not any(r["me"] for r in show):              # 自己不在前 5 名：前 4 名＋自己
            show = allr[:MAX_ROWS - 1] + [r for r in allr if r["me"]]

        def pct(v):
            return -1 if v is None else int(round(v))
        items = [f"{r['rank']},{r['screen']},{pct(r.get('u5'))},{pct(r.get('uw'))},{int(r.get('td') or 0)},"
                 f"{(1 if r['me'] else 0) | (2 if r.get('eat') else 0)}" for r in show]
        return f"L s={SORT_CODE[self.cfg['sort']]} n={len(allr)} r=" + ";".join(items) + "\n"

    def status(self):
        """App 設定網頁用"""
        c = self.cfg
        return {"on": bool(c.get("on")), "name": c.get("name", ""), "group": c.get("group", ""), "sort": c.get("sort"),
                "peers": ",".join(c.get("peers") or []), "id": c["id"], "err": self.err, "port": self.port,
                "ips": sorted(self._local_ips()), "net": bool(c.get("net")), "net_state": self.net_state(),
                "rows": self.rows() if c.get("on") else []}


_BOARD = None
_BOARD_LOCK = threading.Lock()


def get_board(base, log=print):
    """整個程式共用一個（主程式重新啟動時不會重複開 UDP port）"""
    global _BOARD
    with _BOARD_LOCK:
        if _BOARD is None:
            port = int(os.environ.get("CLAUDE_METER_LB_PORT", LB_PORT))
            _BOARD = Board(Path(base) / "leaderboard.json", port, log)
        return _BOARD
