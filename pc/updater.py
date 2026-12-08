"""App 自己更新：從 GitHub Releases 下載新的 ClaudeMeter.exe，換掉自己再重開。

流程（只有打包成 exe 才會換；用 .pyw 原始碼跑的只會提示有新版）：
  1. latest_app() 查 releases/latest，找 ClaudeMeter.exe
  2. download() 存成 ClaudeMeter.new.exe，跑一次 --selftest 確定新的 exe 能開
  3. swap()：Windows 可以改名正在執行的 exe → 舊的改成 ClaudeMeter.old.exe，新的改成 ClaudeMeter.exe
  4. 開新的 exe（帶 --updated，會等舊的關掉再接手），舊的結束；新的啟動後刪掉 .old.exe
私人存放庫：app_settings.json 放 "gh_token"（GitHub 只能讀這個 repo 的 fine-grained token）。
"""
import hashlib
import json
import re
import urllib.request
from pathlib import Path

EXE = "ClaudeMeter.exe"
API = "https://api.github.com"      # 測試時換成假的伺服器


def ver_tuple(v):
    """'v1.22' → (1, 22)；看不懂就 ()"""
    m = re.match(r"v?(\d+(?:\.\d+)*)", (v or "").strip())
    return tuple(int(x) for x in m.group(1).split(".")) if m else ()


def newer(remote, local):
    r, l = ver_tuple(remote), ver_tuple(local)
    return bool(r) and r > l


def _headers(token="", raw=False):
    h = {"User-Agent": "ClaudeMeter", "Accept": "application/octet-stream" if raw else "application/vnd.github+json"}
    if token:
        h["Authorization"] = "Bearer " + token
    return h


class _NoAuthRedirect(urllib.request.HTTPRedirectHandler):
    """私人 repo 的檔案會轉址到另一個網域（已經簽好名），不能把 token 帶過去"""
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        new = super().redirect_request(req, fp, code, msg, headers, newurl)
        if new is not None:
            new.remove_header("Authorization")
        return new


def _open(url, token="", raw=False, timeout=20):
    opener = urllib.request.build_opener(_NoAuthRedirect)
    return opener.open(urllib.request.Request(url, headers=_headers(token, raw)), timeout=timeout)


def latest_app(repo, token="", timeout=15):
    """回傳 {"ver", "url", "size", "notes", "page"}；那一版沒有 exe 會丟 RuntimeError"""
    with _open(f"{API}/repos/{repo}/releases/latest", token, timeout=timeout) as r:
        j = json.loads(r.read().decode("utf-8"))
    a = next((a for a in j.get("assets", []) if a.get("name", "").lower() == EXE.lower()), None)
    if not a:
        raise RuntimeError(f"{j.get('tag_name', '最新版')} 裡沒有 {EXE}")
    return {"ver": j.get("tag_name", ""), "size": a.get("size", 0), "page": j.get("html_url", ""),
            "url": a["url"] if token else a["browser_download_url"],      # 私人 repo 要走 API 網址＋token
            "notes": (j.get("body") or "")[:1500], "sha256": sha256_of(a)}


def sha256_of(asset):
    """GitHub 給每個 Release 檔案的 SHA-256（"digest": "sha256:..."）；舊的 Release 沒有就回傳空字串"""
    d = str(asset.get("digest") or "")
    return d[7:].lower() if re.fullmatch(r"sha256:[0-9a-fA-F]{64}", d) else ""


def trusted_url(url):
    """只從 GitHub（或測試用的假伺服器）下載"""
    return url.startswith(("https://github.com/", "https://api.github.com/")) or url.startswith(API.rstrip("/") + "/")


def download(url, dst, token="", progress=None, timeout=60, sha256=""):
    """sha256：GitHub 給的雜湊，有的話下載完一定要對得上才用"""
    if not trusted_url(url):
        raise RuntimeError("下載網址不是 GitHub，不下載")
    dst = Path(dst)
    tmp = dst.with_suffix(".part")
    h = hashlib.sha256()
    with _open(url, token, raw=True, timeout=timeout) as r, open(tmp, "wb") as f:
        total, done = int(r.headers.get("Content-Length") or 0), 0
        while True:
            b = r.read(256 * 1024)
            if not b:
                break
            f.write(b)
            h.update(b)
            done += len(b)
            if progress:
                progress(done, total)
    if total and done != total:
        tmp.unlink(missing_ok=True)
        raise RuntimeError(f"下載不完整（{done}/{total} bytes）")
    if sha256 and h.hexdigest() != sha256.lower():
        tmp.unlink(missing_ok=True)
        raise RuntimeError("下載到的檔案跟 GitHub 上的不一樣（SHA-256 不符），不更新")
    with open(tmp, "rb") as f:
        head = f.read(2)
    if head != b"MZ":                                 # 先關檔再刪（Windows 不能刪開著的檔案）
        tmp.unlink(missing_ok=True)
        raise RuntimeError("下載到的不是 exe")
    tmp.replace(dst)
    return dst


def swap(base, new):
    """把 new 換成 base/ClaudeMeter.exe；舊的留成 ClaudeMeter.old.exe（新的開起來再刪）"""
    base = Path(base)
    cur, old = base / EXE, base / "ClaudeMeter.old.exe"
    old.unlink(missing_ok=True)
    if cur.exists():
        cur.replace(old)
    try:
        Path(new).replace(cur)
    except OSError:
        if old.exists() and not cur.exists():
            old.replace(cur)                          # 換失敗：把舊的放回去
        raise
    return cur


def cleanup(base):
    for n in ("ClaudeMeter.old.exe", "ClaudeMeter.new.exe", "ClaudeMeter.new.part"):
        try:
            (Path(base) / n).unlink(missing_ok=True)
        except OSError:
            pass
