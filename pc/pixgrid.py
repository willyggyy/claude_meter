"""偵測「被放大過的像素圖」原本的格子大小，逐格取樣還原成乾淨的像素（通用，不限角色）"""
import numpy as np
from PIL import Image

def _edges(a, axis):
    d = np.abs(np.diff(a, axis=axis)).sum(axis=(2, 1 - axis) if axis == 1 else (2, 1))
    return d

def _score(pos, w, s):
    best = (0, 0)
    for o in pos[:80]:
        ph = np.mod(pos - o, s)
        dist = np.minimum(ph, s - ph)
        sc = w[dist <= max(1.5, s * 0.06)].sum() / w.sum()
        if sc > best[0]: best = (sc, float(np.mod(o, s)))
    return best

def detect(img, smin=3.0):
    a = np.asarray(img.convert('RGB'), dtype=np.float32)
    H, W = a.shape[:2]
    res = {}
    for axis, L in ((1, W), (0, H)):
        e = np.abs(np.diff(a, axis=axis)).sum(axis=2).sum(axis=0 if axis == 1 else 1)
        thr = e.max() * 0.25
        pos = np.nonzero(e > thr)[0].astype(np.float32) + 1
        w = e[e > thr]
        # 只保留局部最大值，去掉 JPG 邊緣的重複
        keep = [i for i in range(len(pos)) if not (i > 0 and pos[i] - pos[i-1] <= 2 and w[i-1] >= w[i]) and not (i + 1 < len(pos) and pos[i+1] - pos[i] <= 2 and w[i+1] > w[i])]
        res[axis] = (pos[keep], w[keep], L)
    cands = []
    for s in np.arange(smin, min(W, H) / 6, 0.25):
        sx, ox = _score(*res[1][:2], s)
        sy, oy = _score(*res[0][:2], s)
        cands.append(((sx + sy) / 2, s, ox, oy))
    good = [c for c in cands if c[0] >= 0.85]
    sc, s, ox, oy = max(good, key=lambda c: c[1]) if good else max(cands)
    return s, ox, oy, sc

def sample(img, s, ox, oy):
    a = np.asarray(img.convert('RGB'), dtype=np.float32)
    H, W = a.shape[:2]
    x0 = ox - np.floor(ox / s) * s; y0 = oy - np.floor(oy / s) * s
    xs = np.arange(x0 + s / 2, W, s); ys = np.arange(y0 + s / 2, H, s)
    r = max(1, int(s * 0.2))
    out = np.zeros((len(ys), len(xs), 3), np.uint8)
    for j, cy in enumerate(ys):
        for i, cx in enumerate(xs):
            blk = a[int(cy) - r:int(cy) + r + 1, int(cx) - r:int(cx) + r + 1].reshape(-1, 3)
            out[j, i] = np.median(blk, axis=0)
    # 回傳格子顏色，以及每格中心在原圖的位置（之後對齊用）
    return out, xs, ys

def palette_snap(cells_list, maxc=12, tol=48):
    cols = np.concatenate([c.reshape(-1, 3) for c in cells_list]).astype(int)
    uniq, cnt = np.unique(cols // 4, axis=0, return_counts=True)
    order = np.argsort(-cnt); pal = []
    for k in order:
        c = uniq[k] * 4 + 2
        if all(np.abs(c - p).sum() > tol for p in pal): pal.append(c)
        if len(pal) >= maxc: break
    pal = np.array(pal)
    snapped = []
    for c in cells_list:
        f = c.reshape(-1, 3).astype(int)
        idx = np.abs(f[:, None, :] - pal[None]).sum(2).argmin(1)
        snapped.append(pal[idx].reshape(c.shape).astype(np.uint8))
    return snapped
