"""
第一次燒錄：用 USB 線把完整韌體（bootloader＋分割表＋程式）燒進 ESP32，不用 Arduino IDE
  * esptool 打包在 ClaudeMeter.exe 裡（build_app.bat 會裝、會打包）
  * 韌體來源：exe 內附的那一版 / GitHub Releases 最新版 / 自己選的 .bin
  * 之後的更新照舊用 OTA（設定頁「韌體更新」）

可以接受的 .bin：
  * 完整韌體（..._full.bin，從位址 0 開始的合併檔：0x1000 bootloader、0x8000 分割表、0x10000 程式）
  * 只有程式的 .bin（claude_meter_vX.bin / claude_meter.ino.bin）：會配上內附的 bootloader 和分割表
燒錄時預設保留 NVS（WiFi、亮度…設定）；勾「全部清除」才整顆清掉。
"""
import hashlib
import json
import os
import re
import subprocess
import sys
import threading
import urllib.request
from pathlib import Path

ESP_MAGIC = 0xE9
APP_DESC_MAGIC = b"\x32\x54\xcd\xab"      # esp_app_desc_t，程式映像第 32 個位元組開始
PT_MAGIC = b"\xaa\x50"                    # 分割表每一筆的開頭
BOOT_OFF, PT_OFF = 0x1000, 0x8000
DEFAULT_APP_OFF, DEFAULT_OTADATA = 0x10000, (0xE000, 0x2000)
FW_TAG = re.compile(rb"CLAUDEMETER_FW=(v\d+(?:\.\d+)*)")

GITHUB_REPO = "willyggyy/claude_meter"    # app_settings.json 的 "fw_repo" 可以改
DRIVER_URL = {
    "CP210x": "https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers?tab=downloads",
    "CH340": "https://www.wch-ic.com/downloads/CH341SER_EXE.html",
}
USB_CHIPS = {0x10C4: "CP210x", 0x1A86: "CH340", 0x0403: "FTDI", 0x303A: "ESP32 內建 USB"}


# ---------------------------------------------------------------- 讀 .bin
def is_app(data):
    return len(data) > 0x100 and data[0] == ESP_MAGIC and data[32:36] == APP_DESC_MAGIC


def is_full(data):
    return (len(data) > DEFAULT_APP_OFF + 0x100 and data[BOOT_OFF] == ESP_MAGIC
            and data[PT_OFF:PT_OFF + 2] == PT_MAGIC)


def fw_version(data):
    m = FW_TAG.search(data)
    if m:
        return m.group(1).decode()
    return ""


def parse_partitions(pt):
    """回傳 [(label, type, subtype, offset, size)]"""
    out = []
    for i in range(0, min(len(pt), 0xC00), 32):
        e = pt[i:i + 32]
        if len(e) < 32 or e[:2] != PT_MAGIC:
            break
        label = e[12:28].split(b"\0")[0].decode("ascii", "replace")
        out.append((label, e[2], e[3], int.from_bytes(e[4:8], "little"), int.from_bytes(e[8:12], "little")))
    return out


def _trim(b):
    """去掉結尾的 0xFF（燒錄後本來就是 0xFF），長度對齊 4"""
    n = len(b.rstrip(b"\xff"))
    n = (n + 3) & ~3
    return b[:n]


def plan_images(data, base_boot=None, base_pt=None):
    """把一個 .bin 變成要燒的 [(位址, bytes, 說明)]；NVS 不動，otadata 清成 0xFF（開機選第一個程式分割區）"""
    if is_full(data):
        boot = _trim(data[BOOT_OFF:PT_OFF])
        pt = data[PT_OFF:PT_OFF + 0xC00]
    elif is_app(data):
        if not (base_boot and base_pt):
            raise ValueError("這個 .bin 只有程式，缺內附的 bootloader / 分割表：請改用 _full.bin")
        boot, pt = base_boot, base_pt[:0xC00]
    else:
        raise ValueError("這個檔案不是 ESP32 韌體（要選 claude_meter 的 .bin）")
    parts = parse_partitions(pt)
    if not parts:
        raise ValueError("分割表讀不懂")
    app0 = min((p for p in parts if p[1] == 0), key=lambda p: p[3])
    ota = next((p for p in parts if p[1] == 1 and p[2] == 0), None)
    if is_full(data):
        app = _trim(data[app0[3]:app0[3] + app0[4]])
        if not is_app(app):
            raise ValueError(f"完整韌體裡 0x{app0[3]:X} 沒有程式")
    else:
        app = data
    if len(app) > app0[4]:
        raise ValueError(f"程式 {len(app) // 1024} KB 比分割區 {app0[4] // 1024} KB 大，放不進去")
    plan = [(BOOT_OFF, boot, "bootloader"), (PT_OFF, _trim(pt), "分割表")]
    if ota:
        plan.append((ota[3], b"\xff" * ota[4], "otadata"))
    plan.append((app0[3], app, "程式"))
    return plan


def merge_full(app, boot, pt):
    """產生 _full.bin（給 GitHub Releases / 其他燒錄工具用：esptool write-flash 0x0 xxx_full.bin）"""
    plan = plan_images(app, boot, pt)
    end = max(off + len(b) for off, b, _ in plan)
    img = bytearray(b"\xff" * end)
    for off, b, _ in plan:
        img[off:off + len(b)] = b
    return bytes(img)


# ---------------------------------------------------------------- 找序列埠、檢查驅動
def list_ports():
    try:
        import serial.tools.list_ports as lp
    except ImportError:
        return []
    out = []
    for p in lp.comports():
        chip = USB_CHIPS.get(p.vid or -1, "")
        desc = f"{p.description or ''}"
        out.append({"port": p.device, "desc": desc, "chip": chip, "likely": bool(chip) or any(
            k in desc.upper() for k in ("CP210", "CH340", "USB-SERIAL", "UART"))})
    out.sort(key=lambda d: (not d["likely"], d["port"]))
    return out


def driver_problems():
    """Windows：插著 CP210x / CH340 但驅動沒裝好（裝置管理員黃色驚嘆號，例如 code 28）"""
    if os.name != "nt":
        return []
    ps = ("Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -match 'VID_(10C4|1A86)' -and "
          "$_.ConfigManagerErrorCode -ne 0 } | Select-Object Name,DeviceID,ConfigManagerErrorCode | ConvertTo-Json -Compress")
    try:
        r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ps], capture_output=True,
                           timeout=20, creationflags=0x08000000, encoding="utf-8", errors="replace")
        txt = (r.stdout or "").strip()
        if not txt:
            return []
        items = json.loads(txt)
        if isinstance(items, dict):
            items = [items]
    except Exception:
        return []
    out = []
    for it in items:
        dev = (it.get("DeviceID") or "").upper()
        chip = "CP210x" if "VID_10C4" in dev else "CH340"
        out.append({"name": it.get("Name") or chip, "chip": chip, "code": it.get("ConfigManagerErrorCode"),
                    "url": DRIVER_URL[chip]})
    return out


# ---------------------------------------------------------------- GitHub Releases
def latest_release(repo, timeout=15):
    """回傳 (版本, 檔名, 下載網址)，優先 _full.bin"""
    req = urllib.request.Request(f"https://api.github.com/repos/{repo}/releases/latest",
                                 headers={"Accept": "application/vnd.github+json", "User-Agent": "ClaudeMeter"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        j = json.loads(r.read().decode("utf-8"))
    assets = [a for a in j.get("assets", []) if a.get("name", "").lower().endswith(".bin")]
    pick = next((a for a in assets if "_full" in a["name"].lower()), None) or \
        next((a for a in assets if a["name"].lower().startswith("claude_meter")), None)
    if not pick:
        raise RuntimeError(f"{j.get('tag_name', '最新版')} 裡沒有 .bin 檔")
    d = str(pick.get("digest") or "")
    sha = d[7:].lower() if re.fullmatch(r"sha256:[0-9a-fA-F]{64}", d) else ""
    return j.get("tag_name", ""), pick["name"], pick["browser_download_url"], sha


def download(url, dst, progress=None, timeout=60, sha256=""):
    """只從 GitHub 下載；sha256（GitHub 給的雜湊）有的話一定要對得上"""
    if not url.startswith("https://github.com/"):
        raise RuntimeError("下載網址不是 GitHub，不下載")
    req = urllib.request.Request(url, headers={"User-Agent": "ClaudeMeter", "Accept": "application/octet-stream"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        total = int(r.headers.get("Content-Length") or 0)
        buf = bytearray()
        while True:
            b = r.read(65536)
            if not b:
                break
            buf += b
            if progress:
                progress(len(buf), total)
    if sha256 and hashlib.sha256(buf).hexdigest() != sha256:
        raise RuntimeError("下載到的韌體跟 GitHub 上的不一樣（SHA-256 不符），不燒錄")
    Path(dst).parent.mkdir(parents=True, exist_ok=True)
    Path(dst).write_bytes(bytes(buf))
    return bytes(buf)


# ---------------------------------------------------------------- 呼叫 esptool（打包在 exe 裡）
def esptool_version():
    import esptool
    return esptool.__version__


def make_logger(on_line, on_progress):
    from esp_pylib.logger import EspLogBase

    class L(EspLogBase):
        def _out(self, *a, **k):
            s = (k.get("sep") or " ").join(str(x) for x in a).strip()
            if s:
                on_line(s)

        def print(self, *a, **k):
            self._out(*a, **k)

        def err(self, *a, suggestion=None):
            self._out(*a)
            if suggestion:
                on_line(str(suggestion))

        def warn(self, *a, suggestion=None):
            self._out("注意：", *a)

        def note(self, *a):
            self._out(*a)

        def hint(self, *a):
            self._out(*a)

        def debug(self, *a):
            pass

        def set_verbosity(self, mode):
            pass

        def progress_bar(self, cur_iter, total_iters, prefix="", suffix="", bar_length=30):
            on_progress(cur_iter, total_iters, prefix)
    return L()


def run_esptool(args, on_line, on_progress):
    """在這個程序裡直接跑 esptool（不另開視窗）；失敗會丟出例外"""
    import esptool
    from esp_pylib.logger import EspLog
    old = EspLog.instance
    EspLog.set_logger(make_logger(on_line, on_progress))
    try:
        esptool.main(args)
    except SystemExit as e:
        if e.code not in (0, None):
            raise RuntimeError(f"esptool 結束代碼 {e.code}")
    finally:
        if old is not None:
            EspLog.instance = old
        else:
            EspLog._reset()


def explain(err):
    """把 esptool 的英文錯誤翻成要怎麼做"""
    s = str(err)
    low = s.lower()
    if "could not open" in low or "busy" in low or "access is denied" in low or "permissionerror" in low:
        return "打不開序列埠：USB 線是不是鬆了？或是 Arduino IDE 的序列埠監控視窗還開著（關掉它），再按一次。"
    if "failed to connect" in low or "no serial data received" in low or "wrong boot mode" in low:
        return ("連不上 ESP32 的燒錄模式：按住板子上的 BOOT 鍵，再按一次「開始燒錄」，看到進度開始跑再放開。"
                "還是不行就換一條 USB 線（有些線只能充電不能傳資料）。")
    if "timed out" in low or "timeout" in low:
        return "傳到一半沒有回應：換一個 USB 孔或換線，再試一次（不會弄壞板子）。"
    return s


class Flasher:
    """背景燒錄：state = idle / prepare / download / ota / flashing / done / error"""

    def __init__(self):
        self.lock = threading.Lock()
        self.st = {"state": "idle", "msg": "", "pct": 0, "lines": [], "ver": "", "port": ""}

    def busy(self):
        return self.st["state"] in ("prepare", "download", "ota", "flashing")

    def say(self, t):
        self.st["lines"].append(t)
        del self.st["lines"][:-200]
        print(f"[燒錄] {t}")

    def flash(self, port, plan, erase_all=False, baud=460800, before="default-reset", on_done=None, try_ota=None):
        """plan = plan_images(...) 的結果，或是在背景執行緒裡才呼叫的函式（可以先下載）：fn(flasher) -> (plan, 版本)
        port = 函式也可以（燒錄前一刻才決定用哪個埠）；回傳 True 表示開始了"""
        if not self.lock.acquire(blocking=False):
            return False
        self.st.update(state="prepare", msg="準備中…", pct=0, port="", lines=[], ver="")
        threading.Thread(target=self._run, args=(port, plan, erase_all, baud, before, on_done, try_ota), daemon=True).start()
        return True

    def _run(self, port, plan, erase_all, baud, before, on_done, try_ota=None):
        import tempfile
        st = self.st
        tmp = None
        try:
            if callable(plan):
                plan, st["ver"] = plan(self)
            # 先試 OTA（顯示器連得上、分割表有 OTA 空間）：成功就不用動 USB；不行再用 USB 完整燒錄
            if try_ota and try_ota(self, plan, st["ver"]):
                self.lock.release()
                return
            if callable(port):
                port = port()
            st.update(state="flashing", msg=f"連接 {port}…", pct=0, port=port)
        except Exception as e:
            st.update(state="error", msg=str(e))
            self.say(f"失敗：{e}")
            self.lock.release()
            if on_done:
                try:
                    on_done()
                except Exception:
                    pass
            return
        tmp = Path(tempfile.mkdtemp(prefix="claude_meter_flash_"))
        sizes = [len(b) for _, b, _ in plan]
        total = sum(sizes) or 1
        seen = {"idx": -1}

        def on_progress(cur, tot, prefix):
            if not tot:
                return
            if "writing" not in (prefix or "").lower() and "wrote" not in (prefix or "").lower():
                return                                  # 只算寫入的進度
            i = min(max(seen["idx"], 0), len(sizes) - 1)     # 第幾個檔案：看 esptool 的「Writing '<n>_xxx.bin'」那一行
            done = sum(sizes[:i]) + sizes[i] * cur / tot
            st["pct"] = max(st["pct"], min(99, int(done * 100 / total)))
            st["msg"] = f"寫入中 {st['pct']}%（{plan[i][2]}）"

        def on_line(t):
            self.say(t)
            low = t.lower()
            m = re.search(r"[\\/](\d+)_[0-9a-f]+\.bin", t)
            if low.startswith("writing") and m:
                seen["idx"] = int(m.group(1))
            if low.startswith("connecting"):
                st["msg"] = f"連接 {port}…（沒反應的話按住板子上的 BOOT 鍵）"
            elif "chip type" in low or "detecting chip" in low:
                st["msg"] = "找到 ESP32，準備燒錄…"
            elif "erasing flash" in low or "chip erase" in low:
                st["msg"] = "清除整顆 flash 中（大約 10～20 秒）…"
        try:
            args = ["--chip", "esp32", "--port", port, "--baud", str(baud), "--before", before,
                    "--after", "hard-reset", "write-flash", "--flash-mode", "keep", "--flash-freq", "keep",
                    "--flash-size", "keep"]
            if erase_all:
                args.append("--erase-all")
            for n, (off, b, name) in enumerate(plan):
                f = tmp / f"{n}_{off:x}.bin"
                f.write_bytes(b)
                args += [f"0x{off:x}", str(f)]
            self.say(f"燒錄 {port}：" + "、".join(f"{name} @0x{off:X}（{len(b) // 1024} KB）" for off, b, name in plan))
            try:
                run_esptool(args, on_line, on_progress)
            except Exception as e:
                low = str(e).lower()
                if baud > 115200 and not ("could not open" in low or "failed to connect" in low or "busy" in low):
                    self.say(f"{e}；改用比較慢的 115200 再試一次")
                    st.update(pct=0, msg="改用慢速重試…")
                    seen.update(idx=-1)
                    args[args.index("--baud") + 1] = "115200"
                    run_esptool(args, on_line, on_progress)
                else:
                    raise
            st.update(state="done", pct=100, msg="燒錄完成！顯示器正在重新開機，之後可以直接用 OTA 更新。")
            self.say("完成")
        except Exception as e:
            st.update(state="error", msg=explain(e))
            self.say(f"失敗：{e}")
        finally:
            for f in tmp.glob("*"):
                try:
                    f.unlink()
                except OSError:
                    pass
            try:
                tmp.rmdir()
            except OSError:
                pass
            self.lock.release()
            if on_done:
                try:
                    on_done()
                except Exception:
                    pass


def selftest():
    """build_app.bat 打包完會跑：確認 exe 裡的 esptool 和 ESP32 燒錄小程式都在"""
    import esptool
    from esptool.loader import StubFlasher
    from esptool.targets import ESP32ROM
    StubFlasher(ESP32ROM)                     # 讀得到 stub 檔才算 OK
    return f"esptool {esptool.__version__} OK"


def find_bundle_source(sketch):
    """build_app.bat 用：找要內附進 exe 的韌體（firmware 資料夾最新的 _full.bin，或 Arduino IDE 匯出的 build 資料夾）"""
    sketch = Path(sketch)
    fw = sorted((sketch / "firmware").glob("claude_meter_v*_full.bin"), key=lambda p: p.stat().st_mtime, reverse=True)
    cands = []
    if fw:
        cands.append((fw[0].stat().st_mtime, fw[0].read_bytes(), fw[0].name))
    bd = sketch / "build" / "esp32.esp32.esp32"
    app, boot, pt = (bd / f"claude_meter.ino{x}.bin" for x in ("", ".bootloader", ".partitions"))
    if app.exists() and boot.exists() and pt.exists():
        cands.append((app.stat().st_mtime, merge_full(app.read_bytes(), boot.read_bytes(), pt.read_bytes()), "build"))
    if not cands:
        return None, ""
    _, data, src = max(cands, key=lambda c: c[0])
    return data, src


def make_bundle(sketch, out_dir, want_ver=""):
    """把韌體放進 out_dir/claude_meter_<版本>_full.bin（給 pyinstaller 打包）；回傳說明文字"""
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    for f in out_dir.glob("*.bin"):
        f.unlink()
    data, src = find_bundle_source(sketch)
    if not data:
        return "沒有找到編譯好的韌體：exe 裡不會內附韌體（還是可以從 GitHub 下載或自己選 .bin）"
    ver = fw_version(data) or "unknown"
    (out_dir / f"claude_meter_{ver}_full.bin").write_bytes(data)
    msg = f"內附韌體 {ver}（來源：{src}，{len(data) // 1024} KB）"
    if want_ver and ver != want_ver:
        msg += f"\n注意：App 是 {want_ver}，內附的韌體是 {ver}。先在 App 的開發者選項按「只輸出 .bin」編出 {want_ver}，再打包一次。"
    return msg


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--bundle":         # build_app.bat：python flasher.py --bundle .. firmware_bundle v1.18
        want = sys.argv[4] if len(sys.argv) > 4 else ""
        if not want:                                            # 沒給就讀 App 的版本號
            m = re.search(r'^VERSION = "([^"]+)"', (Path(__file__).parent / "claude_meter_app.pyw").read_text(encoding="utf-8"), re.M)
            want = m.group(1) if m else ""
        print(make_bundle(sys.argv[2], sys.argv[3], want))
    elif len(sys.argv) > 1 and sys.argv[1] == "--merge":         # 開發者用：python flasher.py --merge app.bin boot.bin pt.bin out_full.bin
        a, b, p, o = (Path(x) for x in sys.argv[2:6])
        Path(o).write_bytes(merge_full(a.read_bytes(), b.read_bytes(), p.read_bytes()))
        print(f"已輸出 {o}")
    else:
        print(selftest())
