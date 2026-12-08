"""檢查 web_page.h（顯示器內建）和 pc/settings_page.html（電腦 App）是同一頁。
python tests/test_web_page_sync.py        → 不一樣就失敗
python tests/test_web_page_sync.py --fix  → 用 settings_page.html 重新產生 web_page.h（只改 settings_page.html 就好）"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HTML, HDR = ROOT / "pc" / "settings_page.html", ROOT / "web_page.h"
OPEN, CLOSE = 'static const char WEB_PAGE[] PROGMEM = R"rawliteral(\n', ')rawliteral";\n'


def expected():
    page = HTML.read_text(encoding="utf-8")
    assert page.startswith("<!DOCTYPE html>\n"), "settings_page.html 第一行要是 <!DOCTYPE html>"
    body = page.split("\n", 1)[1]
    assert ")rawliteral" not in body, "網頁裡不能出現 )rawliteral"
    head = HDR.read_text(encoding="utf-8").split(OPEN, 1)[0]
    return head + OPEN + body + ("" if body.endswith("\n") else "\n") + CLOSE


if __name__ == "__main__":
    want = expected()
    if "--fix" in sys.argv:
        HDR.write_text(want, encoding="utf-8", newline="\n")
        print("web_page.h 已更新", len(want.encode()), "bytes")
    elif HDR.read_text(encoding="utf-8") != want:
        sys.exit("web_page.h 和 pc/settings_page.html 不一樣：跑 python tests/test_web_page_sync.py --fix")
    else:
        print("OK：web_page.h 和 settings_page.html 一樣")
