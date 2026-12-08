"""電腦效能（第 6 頁）：送出的格式、顯示卡名稱縮短、LibreHardwareMonitor 解析、實際讀一次本機"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pc"))
import pcstats as P  # noqa: E402


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")   # Windows 主控台預設 cp1252，印中文會出錯
    assert P.build_stats_line({}) == ""
    line = P.build_stats_line(P.demo_stats(0))
    assert line.startswith("S ") and line.endswith("\n") and len(line) < 200, line
    kv = dict(t.split("=") for t in line.split()[1:])
    assert kv["rmt"] == "160" and kv["gn"] == "RTX_4060_Laptop", kv
    assert line.isascii()
    # 只有 CPU / RAM（沒有 GPU 的電腦）
    assert P.build_stats_line({"cpu": 12.4, "ram": 40.6}) == "S cpu=12 ram=41\n"
    # 名稱：太長、有 ® ™、有空白
    assert P.short_gpu_name("NVIDIA GeForce RTX 4060 Laptop GPU") == "RTX 4060"
    assert P.short_gpu_name("Intel(R) Iris(R) Xe Graphics") == "Iris Xe"
    assert P.short_gpu_name("AMD Radeon(TM) Graphics") == "Radeon"
    assert P.token("中文 卡 X") == "__X"
    tree = {"Children": [{"Text": "PC", "Children": [
        {"Text": "Intel Core i7", "ImageURL": "images_icon/cpu.png", "Children": [{"Text": "Temperatures", "Children": [
            {"Text": "CPU Core #1", "Value": "55.0 °C"}, {"Text": "CPU Package", "Value": "61.0 °C"}]}]},
        {"Text": "NVIDIA GeForce RTX 4060", "ImageURL": "images_icon/nvidia.png", "Children": [{"Text": "Temperatures", "Children": [
            {"Text": "GPU Core", "Value": "48,0 °C"}, {"Text": "GPU Hot Spot", "Value": "57.0 °C"}]}]}]}]}
    assert P.parse_lhm(tree) == (61.0, 48.0), P.parse_lhm(tree)
    # 本機實際讀兩次（第一次 CPU 還沒有差值），什麼都讀不到也不能當掉
    s = P.PcStats()
    s.sample()
    d = s.sample()
    print("本機：", P.build_stats_line(d).strip() or "（讀不到）")
    assert "ram" in d, d
    print("OK")


if __name__ == "__main__":
    main()
