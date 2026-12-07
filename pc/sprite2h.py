#!/usr/bin/env python3
"""
sprite2h.py — 把 AI 生成或自己畫的「一排動畫格」圖片轉成 ESP32 用的 RGB565 標頭檔

每個狀態一張圖，圖裡由左到右排好 N 格（預設 4 格），格子寬度要一樣。
輸出格式和 fox_sprites.h 一樣，韌體可以直接換用。

用法：
  pip install pillow
  python sprite2h.py idle.png work.png worry.png sleep.png -o mascot.h
  python sprite2h.py idle.png -o mascot.h --names idle --frames 4 --preview

參數：
  --frames N      每張圖有幾格（預設 4）
  --scale S       auto（預設：角色本體夠小就在螢幕上放大 2 倍）、1 或 2；特效不影響角色大小
  也吃 GIF 動畫：所有影格都保留（最多 12 格），速度照 GIF 本身的設定
  --names a,b,..  每張圖對應的名稱（預設用檔名）。韌體認得：idle work worry sleep look（依狀態），
                  page1 page2 page3（指定某一頁）。加 _2、_3… 就是同一個狀態的花樣，例如 idle_2。
                  沒給的狀態會用小橘狐補上
  --prefix P      陣列名稱前綴（預設 mascot）
  --bg auto|none|#RRGGBB  背景色當成透明（auto = 取四個角的平均色）
  --tol T         背景容許色差（預設 40）
  --colors K      最多幾種顏色，消掉 JPG 雜訊（預設 8）
  --preview       另存一張放大 8 倍的 PNG 給你檢查
  --mode pixel|smooth  pixel（預設）會偵測 AI 圖裡原本的像素格子，逐格取樣，邊緣最銳利
"""
import argparse
import os
import re
import numpy as np
from PIL import Image
import pixgrid

TRANS = 0xF81F
MAX_FRAMES = 12


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def bg_color(im, mode):
    if mode == "none":
        return None
    if mode.startswith("#"):
        return tuple(int(mode[i:i + 2], 16) for i in (1, 3, 5))
    w, h = im.size
    pts = [im.getpixel(p)[:3] for p in [(1, 1), (w - 2, 1), (1, h - 2), (w - 2, h - 2)]]
    return tuple(sum(c[i] for c in pts) // 4 for i in range(3))


def content_box(im, bg, tol):
    """找出整排圖裡非背景的範圍，讓每一格都用同一個框（保留上下跳動）"""
    w, h = im.size
    px = im.load()
    xs, ys = [], []
    for y in range(0, h, max(1, h // 256)):
        for x in range(0, w, max(1, w // 1024)):
            p = px[x, y]
            if p[3] < 128:
                continue
            if bg and sum(abs(p[i] - bg[i]) for i in range(3)) <= tol:
                continue
            xs.append(x); ys.append(y)
    if not ys:
        return 0, h
    return min(ys), max(ys) + 1


def convert_strip(path, frames, size, bgmode, tol, colors):
    im = Image.open(path).convert("RGBA")
    bg = bg_color(im, bgmode)
    W, H = im.size
    fw = W / frames
    y0, y1 = content_box(im, bg, tol)
    out = []
    for f in range(frames):
        cell = im.crop((round(f * fw), 0, round((f + 1) * fw), H))
        # 每格裁成正方形：寬度 = 格寬，高度用整排共同的內容範圍置中
        cw = cell.size[0]
        side = max(cw, y1 - y0)
        cy = (y0 + y1) / 2
        top = int(round(cy - side / 2))
        sq = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        sq.paste(cell.crop((0, max(0, top), cw, min(H, top + side))), ((side - cw) // 2, max(0, -top)))
        small = sq.resize((size, size), Image.BOX)
        if colors:
            rgb = small.convert("RGB").quantize(colors=colors, method=Image.Quantize.MEDIANCUT).convert("RGB")
            alpha = small.getchannel("A")
            small = rgb.convert("RGBA"); small.putalpha(alpha)
        # 背景變透明
        px = small.load()
        for y in range(size):
            for x in range(size):
                p = px[x, y]
                if p[3] < 128 or (bg and sum(abs(p[i] - bg[i]) for i in range(3)) <= tol):
                    px[x, y] = (0, 0, 0, 0)
                else:
                    px[x, y] = p[:3] + (255,)
        out.append(small)
    return out


def load_cells(path, frames):
    """回傳 (每格圖片 list, 每格毫秒 或 0)。GIF 動畫用它自己的影格，一般圖由左到右切 frames 格"""
    im = Image.open(path)
    if getattr(im, "is_animated", False) and im.n_frames > 1:
        n = im.n_frames
        idx = list(range(n)) if n <= MAX_FRAMES else [round(i * (n - 1) / (MAX_FRAMES - 1)) for i in range(MAX_FRAMES)]
        cells, durs = [], []
        for i in idx:
            im.seek(i)
            fr = im.convert("RGBA")
            bg = Image.new("RGBA", fr.size, (255, 255, 255, 255))   # GIF 透明處當白底，之後會被去背
            bg.alpha_composite(fr)
            cells.append(bg.convert("RGB"))
            durs.append(im.info.get("duration", 100) or 100)
        ms = int(sum(durs) / len(durs) * (n / len(idx)))
        return cells, max(40, min(ms, 2000))
    im = im.convert("RGBA")
    flat = Image.new("RGBA", im.size, (255, 255, 255, 255)); flat.alpha_composite(im)
    im = flat.convert("RGB")
    W, H = im.size
    fw = W / frames
    return [im.crop((round(f * fw), 0, round((f + 1) * fw), H)) for f in range(frames)], 0


def keep_mask(sg, bg, tol):
    """只去掉「從圖片邊緣連過來的背景色」，角色身上跟背景同色的地方（例如白色肚子）會留著"""
    H, W = sg.shape[:2]
    if bg is None:
        return np.ones((H, W), bool)
    like = np.abs(sg.astype(int) - bg).sum(2) <= tol
    out = np.zeros((H, W), bool)
    stack = [(y, x) for y in range(H) for x in (0, W - 1)] + [(y, x) for x in range(W) for y in (0, H - 1)]
    while stack:
        y, x = stack.pop()
        if 0 <= y < H and 0 <= x < W and like[y, x] and not out[y, x]:
            out[y, x] = True
            stack += [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
    return ~out


def largest_part(m):
    """找出最大的一塊（角色本體），其他分開的小塊當成特效"""
    H, W = m.shape
    seen = np.zeros_like(m)
    best = None
    for y0 in range(H):
        for x0 in range(W):
            if not m[y0, x0] or seen[y0, x0]:
                continue
            comp, stack = [], [(y0, x0)]
            seen[y0, x0] = True
            while stack:
                y, x = stack.pop()
                comp.append((y, x))
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        yy, xx = y + dy, x + dx
                        if 0 <= yy < H and 0 <= xx < W and m[yy, xx] and not seen[yy, xx]:
                            seen[yy, xx] = True
                            stack.append((yy, xx))
            if best is None or len(comp) > len(best):
                best = comp
    return best or []


# 螢幕上吉祥物可以畫的區域（像素）：x 104~159、y 16~66；本體中心固定在 x=140
AREA_X0, AREA_X1, AREA_Y0, AREA_Y1 = 104, 160, 16, 67
BODY_CX = 132   # 要跟 meter.cpp 的 BODY_CX 一樣
BODY_BOTTOM_MIN, BODY_BOTTOM_MAX = 51, 66   # 沒有特效時本體底部在 51（跟小橘狐同位置），頭上有特效就往下移，最多到 66
BODY_MAX_PX = 40


def analyze_pixel(cells, bgmode, tol, colors):
    """像素圖模式：偵測原本的格子，逐格取樣；分出角色本體和特效，用本體對齊每一格"""
    dets = [pixgrid.detect(c) for c in cells]
    s = float(np.median([d[0] for d in dets]))
    grids = [pixgrid.sample(c, s, d[1], d[2]) for c, d in zip(cells, dets)]
    snapped = pixgrid.palette_snap([g for g, _, _ in grids], maxc=max(colors, 2) if colors else 32)
    border = np.concatenate([np.concatenate([g[0], g[-1], g[:, 0], g[:, -1]]) for g in snapped])
    if bgmode == "none":
        bg = None
    elif bgmode.startswith("#"):
        bg = np.array([int(bgmode[i:i + 2], 16) for i in (1, 3, 5)])
    else:
        u, cnt = np.unique(border, axis=0, return_counts=True); bg = u[cnt.argmax()]
    items = []
    for (g, xs, ys), sg in zip(grids, snapped):
        m = keep_mask(sg, bg, tol)
        body = largest_part(m)
        if not body:
            items.append(None); continue
        by = [p[0] for p in body]; bx = [p[1] for p in body]
        items.append(dict(px=sg, m=m, bw=max(bx) - min(bx) + 1, bh=max(by) - min(by) + 1,
                          cx=(min(bx) + max(bx) + 1) // 2, bottom=max(by) + 1,
                          bottom_px=ys[max(by)] + s / 2))
    valid = [it for it in items if it]
    base = max(it["bottom_px"] for it in valid)
    for it in valid:
        it["dy"] = int(round((it["bottom_px"] - base) / s))     # 保留上下跳動
    bw = max(it["bw"] for it in valid); bh = max(it["bh"] for it in valid)
    return items, bw, bh, s


def render_pixel_all(item_lists, bw, bh, scale_opt):
    """所有動作共用同一個畫布：以「本體底部中心」為錨點，本體不縮；
    頭上有特效就把本體往下挪，還放不下的特效才裁掉"""
    k = 1
    if scale_opt == "2" or (scale_opt == "auto" and bw * 2 <= BODY_MAX_PX and bh * 2 <= BODY_MAX_PX):
        sc = 2
    else:
        sc = 1
        k = max(1, int(np.ceil(max(bw, bh) / BODY_MAX_PX)))
        if k > 1:
            print(f"  角色本體 {bw}x{bh} 太大，每 {k} 格取 1 格")
    pts_lists = []
    for items in item_lists:
        pts_all = []
        for it in items:
            pts = []
            if it:
                Hh, Ww = it["m"].shape
                for j in range(Hh):
                    for i in range(Ww):
                        if it["m"][j, i]:
                            dx, dy = i - it["cx"], j - it["bottom"] + it["dy"]
                            if dx % k == 0 and dy % k == 0:
                                pts.append((dx // k, dy // k, tuple(int(v) for v in it["px"][j, i])))
            pts_all.append(pts)
        pts_lists.append(pts_all)
    up_need = max((-dy for pl in pts_lists for pts in pl for _, dy, _ in pts), default=0)
    by = min(max(AREA_Y0 + up_need * sc, BODY_BOTTOM_MIN), BODY_BOTTOM_MAX)
    L, R = (BODY_CX - AREA_X0) // sc, (AREA_X1 - BODY_CX) // sc
    U, D = (by - AREA_Y0) // sc, (AREA_Y1 - by) // sc
    W, H = L + R, U + D
    clipped = 0
    outs = []
    for pl in pts_lists:
        out = []
        for pts in pl:
            fr = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            for dx, dy, col in pts:
                X, Y = L + dx, U + dy
                if 0 <= X < W and 0 <= Y < H:
                    fr.putpixel((X, Y), col + (255,))
                else:
                    clipped += 1
            out.append(fr)
        outs.append(out)
    if by > BODY_BOTTOM_MIN:
        print(f"頭上有特效：本體往下挪 {by - BODY_BOTTOM_MIN} 像素騰出空間")
    if clipped:
        print(f"有 {clipped} 個特效像素超出螢幕上的範圍，已裁掉（角色本體大小不受影響）")
    return outs, (W, H, sc, L, U, by, bh // k)


def render_smooth(cells, bgmode, tol, colors, size):
    tmp = Image.new("RGB", (sum(c.size[0] for c in cells), max(c.size[1] for c in cells)))
    x = 0
    for c in cells:
        tmp.paste(c, (x, 0)); x += c.size[0]
    p = "/tmp/_strip.png" if os.name != "nt" else os.path.join(os.environ.get("TEMP", "."), "_strip.png")
    tmp.save(p)
    return convert_strip(p, len(cells), size, bgmode, tol, colors)


def main():
    ap = argparse.ArgumentParser(description="一排動畫格 → RGB565 標頭檔")
    ap.add_argument("images", nargs="*")
    ap.add_argument("--folder", help="用這個資料夾裡全部的圖（png/gif/jpg/webp）")
    ap.add_argument("-o", "--out", default="mascot.h")
    ap.add_argument("--frames", type=int, default=4)
    ap.add_argument("--scale", default="auto", help="auto（預設：本體夠小就放大 2 倍）/ 1 / 2")
    ap.add_argument("--names", default=None)
    ap.add_argument("--prefix", default="mascot")
    ap.add_argument("--bg", default="auto")
    ap.add_argument("--tol", type=int, default=40)
    ap.add_argument("--colors", type=int, default=8)
    ap.add_argument("--preview", action="store_true")
    ap.add_argument("--mode", default="pixel", choices=["pixel", "smooth"],
                    help="pixel = 偵測像素格子逐格取樣（預設，最清楚）；smooth = 舊的面積平均縮放")
    a = ap.parse_args()
    if a.folder:
        exts = (".png", ".gif", ".jpg", ".jpeg", ".webp")
        a.images = sorted(os.path.join(a.folder, f) for f in os.listdir(a.folder) if f.lower().endswith(exts))
        if not a.images:
            print(f"{a.folder} 資料夾裡沒有圖片。把圖拖到 make_mascot.bat 上就會放進去；")
            print("想換回小橘狐的話請雙擊 use_fox.bat。")
            raise SystemExit(1)
        print("使用的圖片：" + "、".join(os.path.basename(p) for p in a.images))
    if not a.images:
        ap.error("請給圖片檔，或用 --folder 指定資料夾")

    VALID = ["idle", "work", "worry", "sleep", "look", "page1", "page2", "page3"]
    NAME_RE = re.compile(r"^(idle|work|worry|sleep|look|page[123])(?:[_-](\d+))?$")
    if a.names:
        raw = a.names.split(",")
    else:
        raw = [os.path.splitext(os.path.basename(p))[0].lower() for p in a.images]
    # 檔名 = 狀態 + 可選的花樣編號：idle.gif 是主動作，idle_2.gif、idle_3.gif 是偶爾出現的花樣
    parsed, order = [], iter(n for n in VALID[:5] if not any(r.startswith(n) for r in raw))
    for i, r in enumerate(raw):
        m = NAME_RE.match(r)
        if m:
            parsed.append((m.group(1), int(m.group(2) or 1)))
        else:
            parsed.append((next(order, "idle"), 1))
    names = [f"{b}_{k}" for b, k in parsed]
    P = a.prefix.upper()
    # 第一輪：分析每張圖
    states = []
    for path, name in zip(a.images, names):
        cells, ms = load_cells(path, a.frames)
        st = dict(name=name, path=path, cells=cells, ms=ms)
        if a.mode == "pixel":
            st["items"], st["bw"], st["bh"], s = analyze_pixel(cells, a.bg, a.tol, a.colors)
            print(f"{name}: {os.path.basename(path)} → {len(cells)} 格，原圖每像素 {s:.1f} px，角色本體 {st['bw']}x{st['bh']}"
                  + (f"，每格 {ms} ms" if ms else ""))
        states.append(st)
    if a.mode == "pixel":
        bw = max(st["bw"] for st in states); bh = max(st["bh"] for st in states)
        print(f"角色本體最大 {bw}x{bh} 格" + ("，螢幕上放大 2 倍" if bw * 2 <= BODY_MAX_PX and bh * 2 <= BODY_MAX_PX else "，螢幕上原尺寸"))
    rows = []
    if a.mode == "pixel":
        outs, geo = render_pixel_all([st["items"] for st in states], bw, bh, a.scale)
    else:
        outs = [render_smooth(st["cells"], a.bg, a.tol, a.colors, 32) for st in states]
        geo = (32, 32, 1, 16, 32, 51, 32)
    for st, frames in zip(states, outs):
        st["frames"] = frames
        st["n"] = len(frames)
        rows.append(frames)
    W, H, sc, AX, AY, BY, BH = geo
    lines = [
        f"// 由 sprite2h.py 產生：{len(states)} 段動作，每格 {W}x{H}，螢幕上放大 {sc} 倍，RGB565，0xF81F = 透明",
        "#pragma once", "#include <stdint.h>",
        "#ifndef SPRITE_CLIP_DEFINED", "#define SPRITE_CLIP_DEFINED",
        "struct SpriteClip { const uint16_t *data; uint8_t frames; uint16_t ms; };", "#endif",
        f"#define {P}_FORMAT 3",
        f"#define {P}_W {W}", f"#define {P}_H {H}", f"#define {P}_SCALE {sc}",
        f"#define {P}_AX {AX}   // 角色本體底部中心在畫布裡的位置",
        f"#define {P}_AY {AY}",
        f"#define {P}_BY {BY}   // 本體底部在螢幕上的 y 座標",
        f"#define {P}_BH {BH}   // 本體高度（格）",
        f"#define {P}_TRANSPARENT 0xF81F", "",
    ]
    for st in states:
        lines.append(f"static const uint16_t {a.prefix}_{st['name']}_f[{st['n']}][{P}_W*{P}_H] = {{")
        for fr in st["frames"]:
            data = fr.get_flattened_data() if hasattr(fr, "get_flattened_data") else fr.getdata()
            vals = [TRANS if p[3] == 0 else rgb565(*p[:3]) for p in data]
            lines.append("  {" + ",".join(f"0x{v:04X}" for v in vals) + "},")
        lines.append("};\n")
    # 每個狀態一張片段表：編號最小的是主動作，其他是花樣
    groups = {}
    for st in states:
        b, k = st["name"].rsplit("_", 1)
        groups.setdefault(b, []).append((int(k), st))
    for b, lst in groups.items():
        lst.sort(key=lambda t: t[0])
        lines.append(f"#define {P}_HAS_{b.upper()} 1")
        clips = ", ".join(f"{{ &{a.prefix}_{st['name']}_f[0][0], {st['n']}, {st['ms']} }}" for _, st in lst)
        lines.append(f"static const SpriteClip {a.prefix}_{b}_clips[] = {{ {clips} }};")
        print(f"  {b}: 主動作 + {len(lst) - 1} 段花樣")
    cols = max(len(r) for r in rows)
    sheet = Image.new("RGBA", (W * cols, H * len(rows)), (0, 0, 0, 0))
    for si, r in enumerate(rows):
        for fi, fr in enumerate(r):
            sheet.paste(fr, (fi * W, si * H))
    open(a.out, "w").write("\n".join(lines))
    sheet_path = a.out.rsplit(".", 1)[0] + "_sheet.png"
    sheet.save(sheet_path)
    print(f"已輸出 {a.out} 和 {sheet_path}（可以直接丟進預覽頁測試）")
    if a.preview:
        big = sheet.resize((sheet.width * 8, sheet.height * 8), Image.NEAREST)
        bgimg = Image.new("RGBA", big.size, (11, 13, 16, 255)); bgimg.alpha_composite(big)
        p = a.out.rsplit(".", 1)[0] + "_preview.png"
        bgimg.save(p); print(f"放大預覽：{p}")


if __name__ == "__main__":
    main()
