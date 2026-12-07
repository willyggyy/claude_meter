"""排行榜測試：兩台「電腦」在本機用不同 UDP port 互相找到、排名、群組密語、送給顯示器的格式

python tests/test_leaderboard.py
"""
import json
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "pc"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import leaderboard as L  # noqa: E402


def make(tmp, name, port, peer_port, group=""):
    b = L.Board(Path(tmp) / f"{name}.json", port, log=lambda *a: None)
    b.set_cfg({"on": "1", "name": name, "group": group, "peers": f"127.0.0.1:{peer_port}"})
    return b


def wait_for(cond, t=5):
    end = time.time() + t
    while time.time() < end:
        if cond():
            return True
        time.sleep(0.05)
    return False


def main():
    with tempfile.TemporaryDirectory() as tmp:
        a = make(tmp, "Alice", 47931, 47932)
        b = make(tmp, "陳小明", 47932, 47931)
        a.update({"u5": 42.3, "uw": 10}, 1000, False)
        b.update({"u5": 77.8, "uw": 55}, 250000, True)
        assert wait_for(lambda: len(a.rows()) == 2 and len(b.rows()) == 2), "兩台互相找不到"
        ra = a.rows()
        assert [r["name"] for r in ra] == ["陳小明", "Alice"], ra       # 依 5 小時排序
        assert ra[1]["me"] and not ra[0]["me"]
        line = a.line()
        print("送給顯示器：", line.strip())
        assert line.startswith("L s=0 n=2 r=1,P-"), line          # 中文暱稱 → 螢幕用 P-編號
        assert line.strip().endswith("2,Alice,42,10,1000,1"), line
        assert ",78,55,250000,2;" in line, line                    # 正在用 → 旗標 2
        line.encode("ascii")                                       # 顯示器那條線一定要是 ASCII

        # 換排序
        a.set_cfg({"sort": "td"})
        assert a.line().startswith("L s=2 ")

        # 群組密語不一樣：看不到彼此
        a.set_cfg({"group": "302寢"})
        time.sleep(0.3)
        a.last_send = 0
        a.update({"u5": 42.3, "uw": 10}, 1000, False)
        b.last_send = 0
        b.update({"u5": 77.8, "uw": 55}, 250000, True)
        time.sleep(0.6)
        assert len(a.rows()) == 1, a.rows()

        # 壞掉的封包、自己的封包、太大的封包都丟掉
        addr = ("127.0.0.1", 1)
        assert not a.handle(b"not json", addr)
        assert not a.handle(json.dumps({"cm": "lb", "v": 1, "id": a.id, "g": L.group_tag("302寢")}).encode(), addr)
        assert not a.handle(b"x" * 2000, addr)
        assert a.handle(json.dumps({"cm": "lb", "v": 1, "id": "deadbeef", "g": L.group_tag("302寢"), "name": "Bob",
                                    "u5": 999, "uw": "nan", "td": -5}).encode(), addr)
        bob = [r for r in a.rows() if r["id"] == "deadbeef"][0]
        assert bob["u5"] == 100 and bob["uw"] is None and bob["td"] == 0, bob

        # 關掉：送 L n=0，顯示器把第 5 頁收起來
        a.set_cfg({"on": "0"})
        assert a.line() == "L n=0\n"
        st = a.status()
        assert st["on"] is False and st["rows"] == []

        # 設定有存起來
        saved = json.loads((Path(tmp) / "Alice.json").read_text(encoding="utf-8"))
        assert saved["group"] == "302寢" and saved["sort"] == "td" and saved["on"] is False

        # 自己不在前 5 名：送前 4 名＋自己
        c = L.Board(Path(tmp) / "c.json", 47933, log=lambda *a: None)
        c.cfg["on"] = True
        c.me = {"u5": 1, "uw": 1, "td": 0, "eat": False}
        for i in range(7):
            c.handle(json.dumps({"cm": "lb", "v": 1, "id": f"0000000{i}", "g": "", "name": f"p{i}", "u5": 50 + i}).encode(), addr)
        items = c.line().strip().split("r=")[1].split(";")
        assert len(items) == 5 and items[-1].startswith("8,") and items[-1].endswith(",1"), items
        a.close(), b.close(), c.close()
    assert L.screen_name("Willy Fan!", "abcdef12") == "Willy_Fan"
    print("排行榜測試通過（同一個網路）")
    test_internet()


def test_internet():
    """跨網路：兩台不在同一個網路（UDP 互相收不到），透過中繼站找到彼此；一台走 TCP、一台走 WebSocket"""
    import lb_internet as N
    from fake_mqtt import FakeBroker
    # 加解密
    k = N.derive("302寢")
    blob = N.seal(k, b'{"x":1}')
    assert N.open_sealed(k, blob) == b'{"x":1}'
    assert N.open_sealed(N.derive("別的密語"), blob) is None              # 密語不一樣：解不開
    assert N.open_sealed(k, blob[:-1] + bytes([blob[-1] ^ 1])) is None   # 被改過：丟掉
    assert k[2] != N.derive("別的密語")[2] and "302" not in k[2]          # 頻道名稱看不出密語

    br = FakeBroker()
    orig = N.Relay.__init__

    def init(self, secret, on_message, broker=N.DEFAULT_BROKER, transports=N.TRANSPORTS, log=print, _mode=[]):
        mode = _mode.pop(0) if _mode else "tcp"
        orig(self, secret, on_message, broker="127.0.0.1", transports=((mode, br.port),), log=log)
    init.__defaults__ = (N.DEFAULT_BROKER, N.TRANSPORTS, print, ["tcp", "ws"])
    N.Relay.__init__ = init
    try:
        with tempfile.TemporaryDirectory() as tmp:
            a = L.Board(Path(tmp) / "a.json", 47951, log=lambda *x: None)
            b = L.Board(Path(tmp) / "b.json", 47952, log=lambda *x: None)
            a.set_cfg({"on": "1", "name": "Home", "group": "好朋友", "net": "1"})
            b.set_cfg({"on": "1", "name": "Dorm", "group": "好朋友", "net": "1"})
            assert wait_for(lambda: a.relay.connected and b.relay.connected), (a.net_state(), b.net_state())
            for _ in range(60):
                a.last_net = b.last_net = 0
                a.update({"u5": 20, "uw": 5}, 10, False)
                b.update({"u5": 60, "uw": 30}, 99, True)
                if len(a.rows()) == 2 and len(b.rows()) == 2:
                    break
                time.sleep(0.1)
            ra = a.rows()
            assert [r["name"] for r in ra] == ["Dorm", "Home"] and ra[0]["via"] == "net", ra
            assert br.published and all(b"Dorm" not in p and b"Home" not in p for _, p in br.published)   # 中繼站看不到內容
            assert "已連上" in a.status()["net_state"]
            # 沒有密語不能開跨網路
            a.set_cfg({"group": ""})
            assert a.relay is None and "密語" in a.net_state()
            a.close(), b.close()
    finally:
        N.Relay.__init__ = orig
        br.close()
    print("排行榜測試通過（跨網路：TCP＋WebSocket）")


if __name__ == "__main__":
    main()
