"""App 自己更新（pc/updater.py）：用假的 GitHub 伺服器測查版本、下載（私人 repo 轉址不能帶 token）、換檔"""
import hashlib
import json
import os
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pc"))
import updater as U  # noqa: E402

EXE_BYTES = b"MZ" + os.urandom(300_000)
SEEN = []


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        base = f"http://127.0.0.1:{self.server.server_address[1]}"
        SEEN.append((self.path, self.headers.get("Authorization")))
        if self.path == "/repos/me/meter/releases/latest":
            body = json.dumps({"tag_name": "v9.1", "html_url": base + "/rel", "body": "notes", "assets": [
                {"name": "claude_meter_v9.1_full.bin", "url": base + "/x", "browser_download_url": base + "/x"},
                {"name": "ClaudeMeter.exe", "size": len(EXE_BYTES), "url": base + "/api/asset/1",
                 "digest": "sha256:" + hashlib.sha256(EXE_BYTES).hexdigest(),
                 "browser_download_url": base + "/dl/ClaudeMeter.exe"}]}).encode()
            return self._send(200, body, "application/json")
        if self.path == "/repos/me/empty/releases/latest":
            return self._send(200, b'{"tag_name":"v1.0","assets":[]}', "application/json")
        if self.path == "/api/asset/1":                    # 私人 repo：API 網址轉址到簽好名的網址
            self.send_response(302)
            self.send_header("Location", base + "/signed/ClaudeMeter.exe")
            self.end_headers()
            return
        if self.path in ("/dl/ClaudeMeter.exe", "/signed/ClaudeMeter.exe"):
            if self.path.startswith("/signed") and self.headers.get("Authorization"):
                return self._send(400, b"only one auth", "text/plain")
            return self._send(200, EXE_BYTES, "application/octet-stream")
        if self.path == "/dl/bad.exe":
            return self._send(200, b"<html>not an exe</html>", "text/html")
        self._send(404, b"{}", "application/json")

    def _send(self, code, body, ctype):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    assert U.newer("v1.23", "v1.22") and U.newer("v1.100", "v1.99") and U.newer("v2.0", "v1.99")
    assert not U.newer("v1.22", "v1.22") and not U.newer("v1.21", "v1.22") and not U.newer("", "v1.22")
    assert not U.newer("nightly", "v1.22")

    srv = ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{srv.server_address[1]}"
    U.API = base

    r = U.latest_app("me/meter")
    assert r["ver"] == "v9.1" and r["url"].endswith("/dl/ClaudeMeter.exe") and r["size"] == len(EXE_BYTES), r
    r2 = U.latest_app("me/meter", token="t0k")
    assert r2["url"].endswith("/api/asset/1"), r2
    try:
        U.latest_app("me/empty")
        raise AssertionError("沒有 exe 應該要丟錯")
    except RuntimeError as e:
        assert "ClaudeMeter.exe" in str(e)

    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        prog = []
        new = U.download(r["url"], d / "ClaudeMeter.new.exe", progress=lambda a, b: prog.append((a, b)))
        assert new.read_bytes() == EXE_BYTES and prog[-1] == (len(EXE_BYTES), len(EXE_BYTES))
        # 私人 repo：token 只送給 API，轉址後的網址不能帶
        SEEN.clear()
        U.download(r2["url"], d / "p.exe", token="t0k")
        assert SEEN[0] == ("/api/asset/1", "Bearer t0k") and SEEN[1] == ("/signed/ClaudeMeter.exe", None), SEEN
        assert (d / "p.exe").read_bytes() == EXE_BYTES
        # 下載到網頁（不是 exe）：不能留下檔案
        try:
            U.download(base + "/dl/bad.exe", d / "bad.exe")
            raise AssertionError("不是 exe 應該要丟錯")
        except RuntimeError:
            assert not (d / "bad.exe").exists() and not (d / "bad.part").exists()
        # GitHub 給的 SHA-256：對得上才留；對不上要丟錯、不留檔案
        assert r["sha256"] == hashlib.sha256(EXE_BYTES).hexdigest(), r
        U.download(r["url"], d / "h.exe", sha256=r["sha256"])
        try:
            U.download(r["url"], d / "h2.exe", sha256="0" * 64)
            raise AssertionError("雜湊不符應該要丟錯")
        except RuntimeError:
            assert not (d / "h2.exe").exists() and not (d / "h2.part").exists()
        # 不是 GitHub（也不是設定的 API）的網址：不下載
        try:
            U.download("https://evil.example/ClaudeMeter.exe", d / "e.exe")
            raise AssertionError("不是 GitHub 的網址應該要丟錯")
        except RuntimeError:
            pass
        # 換檔：舊的變 .old.exe，新的變 ClaudeMeter.exe；cleanup 刪掉 .old
        (d / "ClaudeMeter.exe").write_bytes(b"MZold")
        U.swap(d, new)
        assert (d / "ClaudeMeter.exe").read_bytes() == EXE_BYTES and (d / "ClaudeMeter.old.exe").read_bytes() == b"MZold"
        assert not new.exists()
        U.cleanup(d)
        assert not (d / "ClaudeMeter.old.exe").exists() and (d / "ClaudeMeter.exe").exists()
    srv.shutdown()
    print("OK：App 更新（查版本、下載、雜湊、私人 repo token、換檔）")


if __name__ == "__main__":
    main()
