"""v0.31: the penalty shoot-out's pictures, cut from D:/PFWork/run7/pens (made with an image model, see run7/ledger.md).
  python Tools/coupe/pens31.py  -> GameData/UI/pens31/{scene.jpg-like png, gk_0..5.png (kit in greys + a mask), gk.json}
The keeper's kit was drawn in one pure cyan: it becomes grey here (gk_n.png) with its own picture (kit_n.png, white kit on clear), which the
game draws over in each nation's colour. The three light marks on his boots looked like a real maker's: painted out."""
import json, os
import numpy as np
from PIL import Image
S, O = 'ArtSource/own31', 'GameData/UI/pens31'; os.makedirs(O, exist_ok=True)
Image.open(f'{S}/bg1.png').convert('RGB').resize((1920, 1080), Image.LANCZOS).save(f'{O}/scene.png', optimize=True)
g = np.array(Image.open(f'{S}/gk1.png').convert('RGBA')).astype(int); a = g[..., 3] > 128; h, w = a.shape
# the six men: connected pieces, by place
import collections
small = a[::4, ::4]; lab = np.zeros(small.shape, int); n = 0; box = []
for y, x in zip(*np.nonzero(small)):
    if lab[y, x]: continue
    n += 1; q = [(y, x)]; lab[y, x] = n; ys = [y, y]; xs = [x, x]; c = 0
    while q:
        v, u = q.pop(); c += 1; ys = [min(ys[0], v), max(ys[1], v)]; xs = [min(xs[0], u), max(xs[1], u)]
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                p = (v + dy, u + dx)
                if 0 <= p[0] < small.shape[0] and 0 <= p[1] < small.shape[1] and small[p] and not lab[p]: lab[p] = n; q.append(p)
    if c > 1500: box.append((ys[0] * 4, xs[0] * 4, ys[1] * 4 + 4, xs[1] * 4 + 4, n))
assert len(box) == 6, len(box); mid = h / 2; box.sort(key=lambda b: ((b[0] + b[2]) / 2 > mid + 60, b[1])); meta = []
big = np.kron(lab, np.ones((4, 4), int))[:h, :w]
K = 0.5   # the sheet is drawn at twice the size the screen shows
for i, (y0, x0, y1, x1, n) in enumerate(box):
    c = g[y0:y1, x0:x1].copy(); m = (big[y0:y1, x0:x1] == n) & (c[..., 3] > 128)
    r, gg, b = c[..., 0], c[..., 1], c[..., 2]; kit = m & (gg > r + 30) & (b > r + 30); lum = (r * .3 + gg * .59 + b * .11)
    # boots: below the socks, near black with light marks: the marks go dark
    yy = np.arange(c.shape[0])[:, None] + np.zeros(c.shape[:2], int)
    dark = m & (lum < 75) & ~kit; dens = np.array(Image.fromarray((dark * 255).astype(np.uint8)).resize((c.shape[1] // 14, c.shape[0] // 14), Image.BOX).resize((c.shape[1], c.shape[0]), Image.BILINEAR))
    grey = (np.abs(r - gg) < 26) & (np.abs(gg - b) < 26)
    foot = np.zeros(c.shape[:2], bool)
    if i in (0, 1, 2, 5): foot = yy > c.shape[0] * .86
    else: foot[:, :int(c.shape[1] * (.17 if i == 3 else .36))] = True
    mark = m & foot & ~kit & grey & (lum > 60); c[mark, 0:3] = np.stack([lum[mark] * .16 + 14] * 3, -1)
    base = np.zeros(c.shape, np.uint8); base[..., :3] = c[..., :3]; base[..., 3] = m * 255
    kt = np.zeros(c.shape, np.uint8); v = np.clip(lum / 178., 0, 1.25); kt[kit, :3] = np.clip(v[kit] * 246, 0, 255)[:, None]; kt[..., 3] = kit * 255
    size = (max(1, round(c.shape[1] * K)), max(1, round(c.shape[0] * K)))
    for nme, q in (('gk', base), ('kit', kt)): Image.fromarray(q).resize(size, Image.NEAREST).save(f'{O}/{nme}_{i}.png', optimize=True)
    meta.append([i, *size, int(mark.sum())])
print(meta)
o = Image.new('RGB', (1500, 700), (60, 90, 60)); x = 10; y = 10
for i in range(6):
    b, k = Image.open(f'{O}/gk_{i}.png'), Image.open(f'{O}/kit_{i}.png'); q = np.array(k).astype(float); q[..., :3] *= np.array([(.95, .75, .1), (.2, .7, .3), (.85, .2, .2)][i % 3]); 
    if x + b.width > 1490: x = 10; y += 330
    o.paste(b, (x, y), b); kk = Image.fromarray(q.astype(np.uint8)); o.paste(kk, (x, y), kk); x += b.width + 12
o.save('D:/PFWork/run7/cat/gk31.png')

# ---- the taker, from behind: shirt cyan, shorts magenta, socks green -> three pictures to tint, over the man himself
g = np.array(Image.open(f'{S}/kk1.png').convert('RGBA')).astype(int); a = g[..., 3] > 128; cols = a.any(0); xs = np.nonzero(cols)[0]
runs = []; st = xs[0]; pv = xs[0]
for x in xs[1:]:
    if x - pv > 12: runs.append((st, pv)); st = x
    pv = x
runs.append((st, pv)); runs = [r for r in runs if r[1] - r[0] > 80]; assert len(runs) == 5, runs
foot = np.nonzero(a.any(1))[0][-1]; meta = []
for i, (x0, x1) in enumerate(runs):
    ys = np.nonzero(a[:, x0:x1 + 1].any(1))[0]; c = g[ys[0]:foot + 1, x0:x1 + 1]; m = c[..., 3] > 128; r, gg, b = c[..., 0], c[..., 1], c[..., 2]
    part = {'shirt': m & (b > r + 40) & (gg > r + 30), 'shorts': m & (r > gg + 50) & (b > gg + 40), 'socks': m & (gg > r + 35) & (gg > b + 35)}
    lum = np.max(c[..., :3], -1); size = (round(c.shape[1] * .5), round(c.shape[0] * .5)); base = c.astype(np.uint8); base[..., 3] = m * 255; Image.fromarray(base).resize(size, Image.NEAREST).save(f'{O}/kk_{i}.png', optimize=True)
    for n, k in part.items():
        q = np.zeros(c.shape, np.uint8); q[k, :3] = np.clip(lum[k] / np.percentile(lum[k], 80) * 238, 0, 255)[:, None]; q[..., 3] = k * 255; Image.fromarray(q).resize(size, Image.NEAREST).save(f'{O}/kk{n}_{i}.png', optimize=True)
    # where his standing foot is, from the left
    fx = np.nonzero(a[foot - 40:foot + 1, x0:x1 + 1].any(0))[0]; meta.append([*size, round(float(fx.mean()) * .5)])
print('taker', meta)
