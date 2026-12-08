"""appdata：資料放在 CLAUDE_METER_DATA，第一次會把舊資料夾的設定複製過來，只做一次、不覆蓋"""
import importlib
import json
import os
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "pc"))

tmp = Path(tempfile.mkdtemp())
old, new, other = tmp / "old_pc", tmp / "data", tmp / "downloads"
old.mkdir()
other.mkdir()
(old / "app_settings.json").write_text(json.dumps({"bri": 85}), encoding="utf-8")
(old / "lifetime.json").write_text("{}", encoding="utf-8")
(old / "webview_data").mkdir()
(old / "webview_data" / "x").write_text("1", encoding="utf-8")
(other / "app_settings.json").write_text(json.dumps({"bri": 10}), encoding="utf-8")

os.environ["CLAUDE_METER_DATA"] = str(new)
import appdata  # noqa: E402
importlib.reload(appdata)
assert appdata.DATA == new and new.is_dir(), appdata.DATA

msgs = []
done = appdata.migrate([None, old, other], log=msgs.append)
assert set(done) == {"app_settings.json", "lifetime.json", "webview_data\\"}, done
assert json.loads((new / "app_settings.json").read_text())["bri"] == 85      # 第一個找到的資料夾為準
assert (new / "webview_data" / "x").exists()
assert (old / "app_settings.json").exists()                                  # 舊檔不刪
assert msgs and str(old.resolve()) in msgs[0]

(new / "app_settings.json").write_text(json.dumps({"bri": 50}), encoding="utf-8")
assert appdata.migrate([old]) == []                                          # 只做一次
assert json.loads((new / "app_settings.json").read_text())["bri"] == 50

# claude_meter 的快取路徑跟著 DATA 走
import claude_meter  # noqa: E402
assert claude_meter.CACHE.parent == new and claude_meter.LIFETIME.parent == new
print("appdata OK")
