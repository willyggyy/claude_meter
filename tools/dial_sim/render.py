"""錶盤主題預覽：在電腦上編譯 dials.h（跟韌體同一份程式），輸出 PNG 和 GIF

用法：
  python render.py --tft "C:/Users/你/Documents/Arduino/libraries/TFT_eSPI" --out preview
需要：g++（Windows 可以用 MSYS2 / MinGW）、Pillow（pip install pillow）
TFT_eSPI 的字型檔不放進存放庫，所以要指到你 Arduino 函式庫裡的 TFT_eSPI 資料夾
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
NAMES = ["經典", "指針", "圓環", "像素風", "復古 VU", "極簡大字"]
SCALE = 3


def build(tft, exe):
    cmd = ["g++", "-O2", "-std=c++17", "-I", str(tft), str(HERE / "sim.cpp"), "-o", str(exe)]
    subprocess.run(cmd, check=True)


def frame(exe, tmp, theme, u5, uw, ms=3000, black=1, frames=1):
    out = Path(tmp) / f"t{theme}_{u5}_{ms}"
    subprocess.run([str(exe), str(theme), str(u5), str(uw), str(out) + ".ppm", str(ms), str(black), str(frames)], check=True)
    if frames == 1:
        return [Image.open(str(out) + ".ppm").convert("RGB")]
    return [Image.open(f"{out}.ppm_{i:03d}.ppm").convert("RGB") for i in range(frames)]


def big(im):
    return im.resize((160 * SCALE, 128 * SCALE), Image.NEAREST)


def font(size):
    for f in ["C:/Windows/Fonts/msjh.ttc", "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
              "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc"]:
        if Path(f).exists():
            return ImageFont.truetype(f, size)
    return ImageFont.load_default()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tft", required=True, help="TFT_eSPI 函式庫資料夾（裡面有 Fonts/）")
    ap.add_argument("--out", default=str(HERE / "preview"))
    ap.add_argument("--u5", type=float, default=73)
    ap.add_argument("--uw", type=float, default=41)
    a = ap.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("sim.exe" if sys.platform == "win32" else "sim")
        build(a.tft, exe)
        # 1) 每個主題一張（三種用量：低、中、高）
        lab = font(26)
        cols, pad, cap = 3, 16, 40
        W, H = 160 * SCALE, 128 * SCALE
        sheet = Image.new("RGB", (cols * (W + pad) + pad, 2 * (H + cap + pad) + pad), (24, 26, 30))
        d = ImageDraw.Draw(sheet)
        for t in range(6):
            im = big(frame(exe, tmp, t, a.u5, a.uw)[0])
            im.save(out / f"dial_{t}.png")
            x, y = pad + (t % cols) * (W + pad), pad + (t // cols) * (H + cap + pad)
            d.text((x, y), f"{t}  {NAMES[t]}", fill=(230, 230, 235), font=lab)
            sheet.paste(im, (x, y + cap))
        sheet.save(out / "dial_themes.png")
        # 2) 高用量（顏色變紅、PEAK 燈）
        row = Image.new("RGB", (cols * (W + pad) + pad, 2 * (H + pad) + pad), (24, 26, 30))
        for t in range(6):
            im = big(frame(exe, tmp, t, 92, 88)[0])
            row.paste(im, (pad + (t % cols) * (W + pad), pad + (t // cols) * (H + pad)))
        row.save(out / "dial_themes_92.png")
        # 3) 動畫：換主題後指針從 0 掃上來（每格 33 ms，約 1.6 秒）
        gif = []
        for t in [1, 4, 2, 3, 5]:
            fr = frame(exe, tmp, t, a.u5, a.uw, ms=0, frames=48)
            gif += [big(f) for f in fr] + [big(fr[-1])] * 12
        gif[0].save(out / "dial_sweep.gif", save_all=True, append_images=gif[1:], duration=33, loop=0, optimize=True)
    print("預覽輸出到", out)


if __name__ == "__main__":
    main()
