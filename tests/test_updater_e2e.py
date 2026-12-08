"""App 自己更新：拿 CI 剛打包好的 ClaudeMeter.exe 實際跑一次完整流程（只在 Windows CI 跑）
python tests/test_updater_e2e.py pc/dist/ClaudeMeter.exe

假的 GitHub 說有 v99.0，下載的 exe 就是同一個檔案：
查新版 → 下載 → 新的 exe 自我檢查 → 換檔 → 舊的關掉、新的（--updated）接手 → 刪掉 .old.exe
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

STATUS = "http://127.0.0.1:47812/app/status"
UPD = "http://127.0.0.1:47812/app/update"


def get(url, method="GET", timeout=3):
    req = urllib.request.Request(url, method=method, data=b"" if method == "POST" else None)
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read().decode("utf-8"))


def wait(cond, secs, what):
    t = time.time()
    while time.time() - t < secs:
        try:
            v = cond()
            if v:
                return v
        except Exception:
            pass
        time.sleep(0.5)
    raise AssertionError(f"等不到：{what}")


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    src = Path(sys.argv[1]).resolve()
    data = src.read_bytes()

    class H(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            base = f"http://127.0.0.1:{self.server.server_address[1]}"
            if self.path.endswith("/releases/latest"):
                body = json.dumps({"tag_name": "v99.0", "assets": [{"name": "ClaudeMeter.exe", "size": len(data),
                                   "url": base + "/exe", "browser_download_url": base + "/exe"}]}).encode()
            elif self.path == "/exe":
                body = data
            else:
                self.send_response(404)
                self.end_headers()
                return
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    srv = ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()

    subprocess.run(["taskkill", "/im", "ClaudeMeter.exe", "/f"], capture_output=True)   # 上一步留下來的
    time.sleep(1)
    d = Path(tempfile.mkdtemp())
    exe = d / "ClaudeMeter.exe"
    shutil.copy(src, exe)
    data_dir = d / "data"                       # 設定放 APPDATA（這裡用環境變數指到暫存資料夾）
    data_dir.mkdir()
    (data_dir / "app_settings.json").write_text(json.dumps({
        "first_run": False, "autostart": False, "fw_repo": "me/meter",
        "gh_api": f"http://127.0.0.1:{srv.server_address[1]}"}), encoding="utf-8")
    env = dict(os.environ, CLAUDE_METER_DATA=str(data_dir))
    p = subprocess.Popen([str(exe), "--headless"], cwd=str(d), env=env)
    try:
        s = wait(lambda: get(STATUS), 40, "App 啟動")
        print("App", s["ver"], "啟動")
        get(UPD + "?a=check", "POST")
        u = wait(lambda: (lambda u: u if u["state"] in ("new", "error") else None)(get(UPD)), 30, "查到新版")
        assert u["state"] == "new" and u["ver"] == "v99.0", u
        r = get(UPD + "?a=go", "POST")
        assert r["ok"] == 1, r
        try:
            wait(lambda: p.poll() is not None, 120, "舊的 App 結束")
        except AssertionError:
            print("更新狀態：", get(UPD))
            print("".join(get("http://127.0.0.1:47812/app/log?since=0")["lines"][-25:]))
            print("資料夾：", sorted(x.name for x in d.iterdir()))
            raise          # 下載＋自我檢查＋換檔後舊的會關掉
        print("舊的 App 結束，代碼", p.returncode)
        s2 = wait(lambda: get(STATUS), 60, "新的 App 接手")
        log = get("http://127.0.0.1:47812/app/log?since=0")["lines"]
        assert any("App 已更新" in ln for ln in log), log[-10:]
        wait(lambda: not (d / "ClaudeMeter.old.exe").exists(), 20, "刪掉 ClaudeMeter.old.exe")
        assert exe.read_bytes() == data and not (d / "ClaudeMeter.new.exe").exists()
        print("OK：App 自己更新完整流程（新的", s2["ver"], "已接手）")
    finally:
        subprocess.run(["taskkill", "/im", "ClaudeMeter.exe", "/f"], capture_output=True)
        srv.shutdown()


if __name__ == "__main__":
    main()
