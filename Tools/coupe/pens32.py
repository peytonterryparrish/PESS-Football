"""v0.32: two more poses for the man who takes the penalty (5 joy, 6 despair), and hair and skin of him and of the keeper as pictures of their own
(greys), so the game can give each man his own (PFLooks). Run after pens31.py.  python Tools/coupe/pens32.py"""
import numpy as np
from PIL import Image
S, O = 'ArtSource/own31', 'GameData/UI/pens31'
g = np.array(Image.open(f'{S}/kj1.png').convert('RGBA')).astype(int); a = g[..., 3] > 200; w = g.shape[1]
def save(q, n, size): Image.fromarray(q.astype(np.uint8)).resize(size, Image.NEAREST).save(f'{O}/{n}.png', optimize=True)
K = .447; meta = []
for i, (l, r_) in enumerate(((0, w // 2), (w // 2, w))):
    m0 = a[:, l:r_]; ys = np.nonzero(m0.sum(1) > 3)[0]; xs = np.nonzero(m0.sum(0) > 3)[0]; c = g[ys[0]:ys[-1] + 1, l + xs[0]:l + xs[-1] + 1]; m = c[..., 3] > 200; r, gg, b = c[..., 0], c[..., 1], c[..., 2]
    part = {'shirt': m & (b > r + 40) & (gg > r + 30), 'shorts': m & (r > gg + 50) & (b > gg + 40), 'socks': m & (gg > r + 35) & (gg > b + 35)}
    lum = np.max(c[..., :3], -1); size = (round(c.shape[1] * K), round(c.shape[0] * K)); base = c.copy(); base[..., 3] = m * 255; save(base, f'kk_{5 + i}', size)
    for n, k in part.items():
        q = np.zeros(c.shape, np.uint8); q[k, :3] = np.clip(lum[k] / np.percentile(lum[k], 80) * 238, 0, 255)[:, None]; q[..., 3] = k * 255; save(q, f'kk{n}_{5 + i}', size)
    foot = np.nonzero(m[-60:].any(0))[0]; meta.append([*size, round(float(foot.mean()) * K)])
print('poses', meta)
def parts(n, i, head):
    c = np.array(Image.open(f'{O}/{n}_{i}.png').convert('RGBA')).astype(int); m = c[..., 3] > 0; r, gg, b = c[..., 0], c[..., 1], c[..., 2]; H, W = m.shape
    warm = m & (r > gg + 8) & (gg >= b - 4) & (r > b + 14); yy, xx = np.mgrid[0:H, 0:W]; hd = (yy >= head[0]) & (yy < head[1]) & (xx >= head[2]) & (xx < head[3])
    hair = warm & hd & (r < 142) & (r > 34); skin = warm & (r >= 60) & ~hair & (gg > r * .26)
    out = {}
    for t, k in (('skin', skin), ('hair', hair)):
        q = np.zeros(c.shape, int); lum = (r * .4 + gg * .45 + b * .15); md = np.percentile(lum[k], 62) if k.any() else 1; q[k, :3] = np.clip(lum[k] / md * 205, 0, 255)[:, None]; q[..., 3] = k * 255; Image.fromarray(q.astype(np.uint8)).save(f'{O}/{n}{t}_{i}.png', optimize=True); out[t] = q
    return c, out
def headbox(n, i):
    c = np.array(Image.open(f'{O}/{n}_{i}.png').convert('RGBA')).astype(int); m = c[..., 3] > 0; r, gg, b = c[..., 0], c[..., 1], c[..., 2]
    h = m & (r > gg + 8) & (r > b + 14) & (r < 120) & (r > 40); H, W = m.shape; best = (0, 0, 0); s = 62 if n == 'kk' else 46
    ii = np.pad(np.cumsum(np.cumsum(h, 0), 1), ((1, 0), (1, 0)))
    for y in range(0, max(1, H - s), 3):
        for x in range(0, max(1, W - s), 3):
            v = ii[y + s, x + s] - ii[y, x + s] - ii[y + s, x] + ii[y, x]
            if v > best[0]: best = (v, y, x)
    p = 8 if n == 'kk' else 5
    return best[1] - p, best[1] + s + (4 if n == 'kk' else 2), best[2] - p, best[2] + s + p
o = Image.new('RGB', (1900, 1500), (60, 120, 60)); x = y = 5
looks = [((244, 190, 150), (225, 190, 110)), ((96, 58, 38), (24, 20, 20)), ((214, 150, 105), (40, 28, 22)), ((240, 180, 140), (150, 60, 24))]
for n, N in (('kk', 7), ('gk', 6)):
    for i in range(N):
        c, q = parts(n, i, headbox(n, i)); im = Image.fromarray(c.astype(np.uint8)); s, h = looks[(i + (n == 'gk')) % 4]
        if x + im.width > 1890: x = 5; y += 490
        o.paste(im, (x, y), im)
        for t, col in (('skin', s), ('hair', h)): z = q[t].copy(); z[..., :3] = z[..., :3] * np.array(col) // 205; z = np.clip(z, 0, 255); z = Image.fromarray(z.astype(np.uint8)); o.paste(z, (x, y), z)
        x += im.width + 10
o.save('D:/PFWork/run7/p32/look.png')
