"""statusline：裝上／拿掉 Claude Code 狀態列、不蓋掉別人的、讀 rate_limits，主程式用它取代用量 API"""
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")       # Windows CI 的主控台是 cp1252，印中文會出錯
tmp = Path(tempfile.mkdtemp())
os.environ["CLAUDE_METER_DATA"] = str(tmp / "data")
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "pc"))
import statusline as SL  # noqa: E402

cdir = tmp / ".claude"
cdir.mkdir()
(cdir / "settings.json").write_text(json.dumps({"model": "opus", "permissions": {"allow": ["Bash"]}}), encoding="utf-8")

# 1. 沒有狀態列 → 裝上，其他設定保留，有備份
assert SL.ensure(cdir, True, log=lambda m: None) == "on"
cfg = json.loads((cdir / "settings.json").read_text(encoding="utf-8"))
assert cfg["model"] == "opus" and cfg["permissions"] == {"allow": ["Bash"]}
assert SL.TAG in cfg["statusLine"]["command"], cfg
assert (cdir / "settings.json.claudemeter.bak").exists()
assert SL.ensure(cdir, True, log=lambda m: None) == "on"           # 再叫一次不會怎樣

# 2. 腳本真的能把 stdin 存成 statusline.json（Linux 用 sh 版）
# 重設時間要在未來：寫死的時間過了以後，主程式會把那一格當成「已重設」歸零
NOW = int(time.time())
payload = {"rate_limits": {"five_hour": {"used_percentage": 35.4, "resets_at": NOW + 3 * 3600},
                           "seven_day": {"used_percentage": 68, "resets_at": NOW + 5 * 86400}}}
r = subprocess.run(cfg["statusLine"]["command"], shell=True, input=json.dumps(payload).encode(), capture_output=True)
print("狀態列輸出：", r.stdout.decode("utf-8", "replace").strip(), r.stderr.decode("utf-8", "replace").strip()[:300])
assert r.returncode == 0
if os.name == "nt":
    assert r.stdout.decode().strip() == "5h 35% | 7d 68%", r.stdout
u = SL.read()
assert u and u["u5"] == 35.4 and u["r5"] == NOW + 3 * 3600 and u["uw"] == 68 and u["src"] == "statusline", u
assert abs(u["at"] - time.time()) < 5

# 3. 沒有 rate_limits（API key 登入、還沒收到回應）→ None
p2 = tmp / "x.json"
p2.write_text(json.dumps({"model": {"id": "x"}}), encoding="utf-8")
assert SL.read(p2) is None

# 4. 關掉 → 只拿掉自己的
assert SL.ensure(cdir, False, log=lambda m: None) == "off"
cfg = json.loads((cdir / "settings.json").read_text(encoding="utf-8"))
assert "statusLine" not in cfg and cfg["model"] == "opus"

# 5. 使用者自己的狀態列：不動
mine = {"type": "command", "command": "~/.claude/my_line.sh"}
cfg["statusLine"] = mine
(cdir / "settings.json").write_text(json.dumps(cfg), encoding="utf-8")
assert SL.ensure(cdir, True, log=lambda m: None) == "other"
assert SL.ensure(cdir, False, log=lambda m: None) == "off"
assert json.loads((cdir / "settings.json").read_text(encoding="utf-8"))["statusLine"] == mine

# 6. 看不懂的 settings.json：不動
(cdir / "settings.json").write_text("{ broken", encoding="utf-8")
assert SL.ensure(cdir, True, log=lambda m: None) == "error"
assert (cdir / "settings.json").read_text(encoding="utf-8") == "{ broken"

# 7. 主程式：狀態列有新資料就用它，不打用量 API
import claude_meter as cm  # noqa: E402
(cdir / "settings.json").write_text("{}", encoding="utf-8")
(cdir / ".credentials.json").write_text("{}", encoding="utf-8")
cm.find_claude_dir = lambda *a, **k: cdir
cm.read_token = lambda: "x"
cm.token_expiry = lambda: time.time() + 9999
cm.find_claude_cli = lambda: None
cm.Lifetime.run = lambda *a: None
calls = []


def fake(tok):
    calls.append(1)
    return {"u5": 1.0, "r5": int(time.time()) + 3600, "uw": 1.0, "rw": int(time.time()) + 86400, "at": int(time.time())}


cm.fetch_usage = fake
cm.save_cache(last_call=time.time(), usage=None)          # 剛問過 API：照理 300 秒內不會再問
SL.SL_FILE.write_text(json.dumps(payload), encoding="utf-8")
os.utime(SL.SL_FILE, None)
stop = threading.Event()
t = threading.Thread(target=cm.main, args=(["--no-usb", "--no-wifi", "--no-pcstats", "--interval", "0.2"], stop))
t.start()
time.sleep(1.5)
u = cm.STATUS.get("usage")
stop.set()
t.join(10)
assert u and u["u5"] == 35.4 and u.get("src") == "statusline", u
assert not calls, "有狀態列資料時不應該打用量 API"
assert SL.TAG in json.loads((cdir / "settings.json").read_text(encoding="utf-8"))["statusLine"]["command"]
print("statusline OK")
