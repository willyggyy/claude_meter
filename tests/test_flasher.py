"""用假的 ESP32（tests/fake_esp32.py）測「第一次燒錄」：python tests/test_flasher.py <app.bin> <bootloader.bin> <partitions.bin>
檢查：寫進去的 bootloader / 分割表 / 程式正確、otadata 清成 0xFF、NVS（設定）保留、--erase-all 會清掉 NVS"""
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "pc"))
import flasher as F  # noqa: E402


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


def run(full, erase):
    port, dump = free_port(), Path(tempfile.mkdtemp()) / "flash.bin"
    srv = subprocess.Popen([sys.executable, str(HERE / "fake_esp32.py"), str(port), str(dump)], stdout=subprocess.PIPE, text=True)
    assert srv.stdout.readline().strip() == "ready"
    fl, done = F.Flasher(), []
    assert fl.flash(f"socket://127.0.0.1:{port}", lambda f: (F.plan_images(full), "test"), erase_all=erase,
                    before="no-reset", on_done=lambda: done.append(1))
    t = time.time()
    while not done and time.time() - t < 120:
        time.sleep(0.1)
    srv.terminate()
    srv.wait(5)
    time.sleep(0.3)
    assert fl.st["state"] == "done", fl.st
    return dump.read_bytes()


def main():
    app, boot, pt = (Path(x).read_bytes() for x in sys.argv[1:4])
    full = F.merge_full(app, boot, pt)
    assert F.is_full(full) and F.is_app(app)
    for erase in (False, True):
        d = run(full, erase)
        assert d[0x1000:0x1000 + len(boot)] == boot, "bootloader"
        assert d[0x8000:0x8000 + 0xC00].rstrip(b"\xff") == pt[:0xC00].rstrip(b"\xff"), "partitions"
        assert d[0xE000:0x10000] == b"\xff" * 0x2000, "otadata"
        assert d[0x10000:0x10000 + len(app)] == app, "app"
        assert (d[0x9000:0x9007] == b"\xff" * 7) if erase else (d[0x9000:0x9007] == b"NVSDATA"), "nvs"
        print(f"OK（erase_all={erase}）")
    print("版本標記：", F.fw_version(app) or "（沒有）")


if __name__ == "__main__":
    main()
