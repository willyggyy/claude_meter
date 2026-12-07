"""
電腦效能（CPU / RAM / GPU 使用率和溫度）→ 顯示器第 5 頁

不用另外裝任何東西（即裝即用）：
  * Windows：直接用系統內建的 API（ctypes 呼叫 kernel32 / pdh / user32），不需要 psutil
      - CPU、RAM 使用率：GetSystemTimes、GlobalMemoryStatusEx
      - GPU 使用率：效能計數器 \\GPU Engine(*)\\Utilization Percentage（跟工作管理員同一個來源，Intel / AMD / NVIDIA 都有）
      - CPU 溫度：效能計數器 \\Thermal Zone Information(*)\\Temperature（ACPI 溫度區，筆電大多有，不用系統管理員）
  * 有 NVIDIA 顯卡：驅動程式內附的 nvml.dll → GPU 溫度、使用率、顯示記憶體
  * 有開 LibreHardwareMonitor 的「Remote Web Server」（預設 port 8085）：改用它的 CPU / GPU 溫度，最準
  * Linux / macOS：有裝 psutil 就用；Linux 沒裝也能從 /proc、/sys 讀

讀不到的項目就不送，顯示器上那一格會顯示 --。

送給顯示器的格式（一行）：
  S cpu=23 ram=61 rmu=98 rmt=160 ct=58 gpu=40 gt=62 vu=3100 vt=8192 gn=RTX_4060
  cpu/ram/gpu = 使用率 %，rmu/rmt = RAM 已用/總共（0.1 GB），ct/gt = CPU/GPU 溫度 °C，vu/vt = 顯示記憶體 MB，gn = 顯示卡名稱（空白換成 _）

自己測：python pcstats.py   （每 2 秒印一次讀到的值）
"""
import json
import os
import re
import sys
import threading
import time
import urllib.request

IS_WIN = os.name == "nt"


# ---------------------------------------------------------------- 小工具
def short_gpu_name(name):
    """「NVIDIA GeForce RTX 4060 Laptop GPU」→「RTX 4060」，螢幕一行放得下"""
    if not name:
        return ""
    s = re.sub(r"\((R|TM|C)\)|®|™", "", name, flags=re.I)
    for w in ("NVIDIA", "GeForce", "AMD", "Intel", "Corporation", "Graphics", "GPU", "Microsoft", "Laptop"):
        s = re.sub(r"\b" + w + r"\b", "", s, flags=re.I)
    s = re.sub(r"\s+", " ", s).strip(" -")
    s = s or name.strip()
    return s[:20]


def token(s):
    """名稱放進一行用空白分隔的資料：空白換底線、只留 ASCII"""
    return re.sub(r"[^A-Za-z0-9.+\-_]", "", s.replace(" ", "_"))[:20]


# ---------------------------------------------------------------- Windows：kernel32 / pdh / user32
if IS_WIN:
    import ctypes
    from ctypes import wintypes as W

    class _FT(ctypes.Structure):
        _fields_ = [("lo", W.DWORD), ("hi", W.DWORD)]

        def v(self):
            return (self.hi << 32) | self.lo

    class _MEMSTAT(ctypes.Structure):
        _fields_ = [("dwLength", W.DWORD), ("dwMemoryLoad", W.DWORD), ("ullTotalPhys", ctypes.c_ulonglong),
                    ("ullAvailPhys", ctypes.c_ulonglong), ("ullTotalPageFile", ctypes.c_ulonglong),
                    ("ullAvailPageFile", ctypes.c_ulonglong), ("ullTotalVirtual", ctypes.c_ulonglong),
                    ("ullAvailVirtual", ctypes.c_ulonglong), ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]

    class _PDH_VAL(ctypes.Structure):
        _fields_ = [("CStatus", W.DWORD), ("doubleValue", ctypes.c_double)]

    class _PDH_ITEM(ctypes.Structure):
        _fields_ = [("szName", ctypes.c_wchar_p), ("FmtValue", _PDH_VAL)]

    class _DISPDEV(ctypes.Structure):
        _fields_ = [("cb", W.DWORD), ("DeviceName", W.WCHAR * 32), ("DeviceString", W.WCHAR * 128),
                    ("StateFlags", W.DWORD), ("DeviceID", W.WCHAR * 128), ("DeviceKey", W.WCHAR * 128)]

    PDH_FMT_DOUBLE, PDH_FMT_NOCAP100, PDH_MORE_DATA = 0x200, 0x8000, 0x800007D2

    class Pdh:
        """一組效能計數器（可以有 * 萬用字元）；collect() 之後 values(name) 拿每個執行個體的值"""

        def __init__(self, paths):
            self.dll = ctypes.WinDLL("pdh")
            self.q = W.HANDLE()
            if self.dll.PdhOpenQueryW(None, 0, ctypes.byref(self.q)):
                raise OSError("PdhOpenQuery 失敗")
            self.c = {}
            for name, path in paths.items():
                h = W.HANDLE()
                # 用英文名稱加計數器：中文版 Windows 也能用
                if self.dll.PdhAddEnglishCounterW(self.q, path, 0, ctypes.byref(h)) == 0:
                    self.c[name] = h
            self.dll.PdhCollectQueryData(self.q)

        def collect(self):
            self.dll.PdhCollectQueryData(self.q)

        def values(self, name):
            h = self.c.get(name)
            if not h:
                return None
            size, count = W.DWORD(0), W.DWORD(0)
            fmt = PDH_FMT_DOUBLE | PDH_FMT_NOCAP100
            r = self.dll.PdhGetFormattedCounterArrayW(h, fmt, ctypes.byref(size), ctypes.byref(count), None)
            if (r & 0xFFFFFFFF) != PDH_MORE_DATA or not size.value:
                return {}
            buf = (ctypes.c_byte * size.value)()
            r = self.dll.PdhGetFormattedCounterArrayW(h, fmt, ctypes.byref(size), ctypes.byref(count), buf)
            if r:
                return {}
            items = ctypes.cast(buf, ctypes.POINTER(_PDH_ITEM))
            out = {}
            for i in range(count.value):
                it = items[i]
                if it.FmtValue.CStatus in (0, 1):            # 有效資料（新的執行個體第一次是 1）
                    out[it.szName] = it.FmtValue.doubleValue
            return out

    def win_gpu_name():
        u = ctypes.WinDLL("user32")
        d = _DISPDEV()
        d.cb = ctypes.sizeof(d)
        first = ""
        i = 0
        while u.EnumDisplayDevicesW(None, i, ctypes.byref(d), 0):
            if d.StateFlags & 4:                             # 主要螢幕接的那張卡
                return d.DeviceString
            first = first or d.DeviceString
            i += 1
        return first


# ---------------------------------------------------------------- NVIDIA：nvml（驅動程式內附）
class Nvml:
    def __init__(self):
        import ctypes
        self.C = ctypes
        lib = None
        if IS_WIN:
            cands = [os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "nvml.dll"),
                     os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "NVIDIA Corporation", "NVSMI", "nvml.dll")]
            for c in cands:
                if os.path.exists(c):
                    lib = ctypes.CDLL(c)
                    break
        else:
            for c in ("libnvidia-ml.so.1", "libnvidia-ml.so"):
                try:
                    lib = ctypes.CDLL(c)
                    break
                except OSError:
                    pass
        if not lib or lib.nvmlInit_v2() != 0:
            raise OSError("沒有 NVIDIA 顯卡驅動")
        self.lib = lib
        n = ctypes.c_uint(0)
        if lib.nvmlDeviceGetCount_v2(ctypes.byref(n)) != 0 or n.value == 0:
            raise OSError("沒有 NVIDIA 顯卡")
        self.h = ctypes.c_void_p()
        if lib.nvmlDeviceGetHandleByIndex_v2(0, ctypes.byref(self.h)) != 0:
            raise OSError("讀不到 NVIDIA 顯卡")
        buf = ctypes.create_string_buffer(96)
        self.name = buf.value.decode(errors="replace") if lib.nvmlDeviceGetName(self.h, buf, 96) == 0 else "NVIDIA"

    def read(self):
        C, lib, out = self.C, self.lib, {}

        class Util(C.Structure):
            _fields_ = [("gpu", C.c_uint), ("memory", C.c_uint)]

        class Mem(C.Structure):
            _fields_ = [("total", C.c_ulonglong), ("free", C.c_ulonglong), ("used", C.c_ulonglong)]
        u, t, m = Util(), C.c_uint(0), Mem()
        if lib.nvmlDeviceGetUtilizationRates(self.h, C.byref(u)) == 0:
            out["gpu"] = float(u.gpu)
        if lib.nvmlDeviceGetTemperature(self.h, 0, C.byref(t)) == 0:
            out["gt"] = float(t.value)
        if lib.nvmlDeviceGetMemoryInfo(self.h, C.byref(m)) == 0 and m.total:
            out["vu"], out["vt"] = m.used // 1048576, m.total // 1048576
        return out


# ---------------------------------------------------------------- LibreHardwareMonitor（有開 Remote Web Server 才會用）
LHM_URL = "http://127.0.0.1:8085/data.json"


def _num(v):
    m = re.match(r"\s*(-?[\d.,]+)", str(v or ""))
    return float(m.group(1).replace(",", ".")) if m else None


def parse_lhm(tree):
    """從 LibreHardwareMonitor 的 data.json 找 CPU、GPU 溫度"""
    cpu, gpu = [], []

    def walk(n, hw):
        img = (n.get("ImageURL") or "").lower()
        txt = n.get("Text") or ""
        if any(k in img for k in ("cpu", "nvidia", "ati", "amd", "intel")) and n.get("Children"):
            hw = ("gpu" if any(k in img for k in ("nvidia", "ati")) or re.search(r"GPU|Radeon|GeForce|Graphics|Arc", txt)
                  else "cpu" if "cpu" in img else hw)
        val = n.get("Value") or ""
        if "°C" in val and hw:
            v = _num(val)
            if v is not None and 0 < v < 125:
                (cpu if hw == "cpu" else gpu).append((txt, v))
        for ch in n.get("Children") or []:
            walk(ch, hw)
    walk(tree, None)

    def pick(lst, prefer):
        for p in prefer:
            for t, v in lst:
                if re.search(p, t, re.I):
                    return v
        return max((v for _, v in lst), default=None)
    return pick(cpu, [r"package", r"tctl|tdie", r"core.*(max|average)"]), pick(gpu, [r"gpu core", r"^core", r"hot ?spot"])


# ---------------------------------------------------------------- 主體
class PcStats:
    def __init__(self, period=2.0):
        self.period = period
        self.wanted = time.time()
        self.data = {}
        self.at = 0
        self.lock = threading.Lock()
        self.notes = []
        self._prev_cpu = None
        self._pdh = None
        self._nv = None
        self._gname = ""
        self._lhm_next = 0
        self._lhm_ok = False
        self._psutil = None
        self._setup()

    def _setup(self):
        try:
            import psutil                                    # 有裝就用（Linux / macOS 比較完整）
            self._psutil = psutil
            psutil.cpu_percent(None)
        except Exception:
            pass
        if IS_WIN:
            try:
                self._pdh = Pdh({"gpu": r"\GPU Engine(*)\Utilization Percentage",
                                 "vram": r"\GPU Adapter Memory(*)\Dedicated Usage",
                                 "tz": r"\Thermal Zone Information(*)\Temperature"})
            except Exception as e:
                self.notes.append(f"效能計數器不能用（{e}）")
            try:
                self._gname = win_gpu_name()
            except Exception:
                pass
        try:
            self._nv = Nvml()
            self._gname = self._nv.name
        except Exception:
            self._nv = None

    # ---- CPU / RAM ----
    def _cpu_ram(self, out):
        if IS_WIN:
            i, k, u = _FT(), _FT(), _FT()
            if ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(i), ctypes.byref(k), ctypes.byref(u)):
                cur = (i.v(), k.v() + u.v())                 # kernel 時間裡面包含 idle
                if self._prev_cpu:
                    di, dt = cur[0] - self._prev_cpu[0], cur[1] - self._prev_cpu[1]
                    if dt > 0:
                        out["cpu"] = max(0.0, min(100.0, 100.0 * (dt - di) / dt))
                self._prev_cpu = cur
            m = _MEMSTAT()
            m.dwLength = ctypes.sizeof(m)
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)) and m.ullTotalPhys:
                used = m.ullTotalPhys - m.ullAvailPhys
                out["ram"] = 100.0 * used / m.ullTotalPhys
                out["rmu"], out["rmt"] = used / 2 ** 30, m.ullTotalPhys / 2 ** 30
            return
        if self._psutil:
            out["cpu"] = self._psutil.cpu_percent(None)
            vm = self._psutil.virtual_memory()
            out["ram"], out["rmu"], out["rmt"] = vm.percent, (vm.total - vm.available) / 2 ** 30, vm.total / 2 ** 30
            return
        try:                                                 # Linux 沒裝 psutil
            with open("/proc/stat") as f:
                v = [int(x) for x in f.readline().split()[1:]]
            cur = (v[3] + (v[4] if len(v) > 4 else 0), sum(v))
            if self._prev_cpu and cur[1] > self._prev_cpu[1]:
                out["cpu"] = 100.0 * (1 - (cur[0] - self._prev_cpu[0]) / (cur[1] - self._prev_cpu[1]))
            self._prev_cpu = cur
            mi = {}
            with open("/proc/meminfo") as f:
                for ln in f:
                    k, _, rest = ln.partition(":")
                    mi[k] = int(rest.split()[0]) * 1024
            tot, av = mi.get("MemTotal"), mi.get("MemAvailable")
            if tot and av is not None:
                out["ram"], out["rmu"], out["rmt"] = 100.0 * (tot - av) / tot, (tot - av) / 2 ** 30, tot / 2 ** 30
        except Exception:
            pass

    # ---- Windows 效能計數器：GPU 使用率、顯示記憶體、溫度區 ----
    def _pdh_read(self, out):
        p = self._pdh
        p.collect()
        eng = p.values("gpu")
        if eng:
            # 跟工作管理員一樣：同一張卡、同一個引擎，把每個程式加起來；再取最忙的那個引擎
            per = {}
            for name, v in eng.items():
                m = re.search(r"luid_(0x[0-9a-fA-F]+_0x[0-9a-fA-F]+).*?eng_(\d+)", name)
                key = (m.group(1), m.group(2)) if m else name
                per[key] = per.get(key, 0.0) + v
            out["gpu"] = max(0.0, min(100.0, max(per.values())))
        vr = p.values("vram")
        if vr:
            out["vu"] = int(max(vr.values()) // 1048576)
        tz = p.values("tz")
        if tz:
            c = [k - 273.15 for k in tz.values() if 273.15 < k < 273.15 + 125]
            if c:
                out["ct"] = max(c)

    def _linux_temp(self, out):
        if self._psutil and hasattr(self._psutil, "sensors_temperatures"):
            try:
                t = self._psutil.sensors_temperatures()
                for key in ("coretemp", "k10temp", "zenpower", "cpu_thermal", "acpitz"):
                    if t.get(key):
                        out["ct"] = max(x.current for x in t[key])
                        return
            except Exception:
                pass
        try:
            best = None
            for z in sorted(os.listdir("/sys/class/thermal")):
                if not z.startswith("thermal_zone"):
                    continue
                with open(f"/sys/class/thermal/{z}/temp") as f:
                    v = int(f.read().strip()) / 1000
                if 0 < v < 125:
                    best = v if best is None else max(best, v)
            if best is not None:
                out["ct"] = best
        except Exception:
            pass

    def _lhm(self, out):
        if time.time() < self._lhm_next:
            return
        try:
            with urllib.request.urlopen(LHM_URL, timeout=0.5) as r:
                ct, gt = parse_lhm(json.loads(r.read().decode("utf-8", "replace")))
            if ct is not None:
                out["ct"] = ct
            if gt is not None:
                out["gt"] = gt
            if not self._lhm_ok:
                self._lhm_ok = True
                print("電腦效能：找到 LibreHardwareMonitor，溫度改用它的數字")
        except Exception:
            self._lhm_ok = False
            self._lhm_next = time.time() + 30                # 沒開：30 秒後再看一次

    def sample(self):
        out = {}
        try:
            self._cpu_ram(out)
        except Exception:
            pass
        if self._pdh:
            try:
                self._pdh_read(out)
            except Exception:
                pass
        elif not IS_WIN:
            self._linux_temp(out)
        if self._nv:
            try:
                out.update(self._nv.read())                  # NVIDIA：使用率、溫度、顯示記憶體都比較準
            except Exception:
                pass
        self._lhm(out)
        if self._gname:
            out["gn"] = short_gpu_name(self._gname)
        with self.lock:
            self.data, self.at = out, time.time()
        return out

    def run(self):
        while True:
            if time.time() - self.wanted < 10:           # 沒人要資料（App 關掉電腦效能）就不讀，GPU 可以省電
                self.sample()
            time.sleep(self.period)

    def snapshot(self):
        self.wanted = time.time()
        with self.lock:
            return dict(self.data) if time.time() - self.at < 10 else {}

    def line(self):
        return build_stats_line(self.snapshot())


_shared = None
_shared_lock = threading.Lock()


def shared():
    """整個程式共用一個（App 重新啟動背景程式時不會多開讀取執行緒）"""
    global _shared
    with _shared_lock:
        if _shared is None:
            _shared = PcStats()
            threading.Thread(target=_shared.run, daemon=True).start()
        return _shared


def build_stats_line(d):
    if not d:
        return ""
    p = []
    for k in ("cpu", "ram", "gpu", "ct", "gt"):
        if d.get(k) is not None:
            p.append(f"{k}={d[k]:.0f}")
    if d.get("rmt"):
        p.append(f"rmu={d['rmu'] * 10:.0f}")
        p.append(f"rmt={d['rmt'] * 10:.0f}")
    if d.get("vu") is not None:
        p.append(f"vu={int(d['vu'])}")
    if d.get("vt"):
        p.append(f"vt={int(d['vt'])}")
    if d.get("gn"):
        p.append("gn=" + token(d["gn"]))
    return ("S " + " ".join(p) + "\n") if p else ""


def demo_stats(t):
    import math
    return {"cpu": 35 + 30 * math.sin(t / 7), "ram": 62 + 5 * math.sin(t / 30), "rmu": 9.9, "rmt": 16.0,
            "ct": 58 + 12 * math.sin(t / 9), "gpu": 45 + 40 * math.sin(t / 5), "gt": 61 + 10 * math.sin(t / 11),
            "vu": 3100, "vt": 8192, "gn": "RTX 4060 Laptop"}


if __name__ == "__main__":
    s = PcStats()
    for n in s.notes:
        print(n)
    print("GPU：", s._gname or "（讀不到名稱）", "｜NVIDIA nvml：", "有" if s._nv else "沒有")
    try:
        while True:
            s.sample()
            print(s.line().strip() or "（什麼都讀不到）")
            sys.stdout.flush()
            time.sleep(2)
    except KeyboardInterrupt:
        pass
