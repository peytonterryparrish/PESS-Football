"""v0.26 weather26: the game's own weather sheets made from the bought Fab textures (EasyFog, EasyAtmos, UltraVolumetrics).
In: a folder of textures exported from the packs. Out: PakData/fx26/*.png (inside the pak only, never in git).
Everything is brought down to the game's pixel and to a few hard steps of alpha, so it sits with the drawn weather."""
import sys, os
import numpy as np
from PIL import Image
src, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
B = np.array([[0,32,8,40,2,34,10,42],[48,16,56,24,50,18,58,26],[12,44,4,36,14,46,6,38],[60,28,52,20,62,30,54,22],[3,35,11,43,1,33,9,41],[51,19,59,27,49,17,57,25],[15,47,7,39,13,45,5,37],[63,31,55,23,61,29,53,21]]) / 64.0
def load(n, w=None, h=None, ch=0):
    a = Image.open(os.path.join(src, n + '.tga')); a = a.convert('RGB').split()[ch]
    if w: a = a.resize((w, h), Image.BOX if w <= a.width else Image.BICUBIC)
    return np.asarray(a, np.float32) / 255.0
def steps(a, n, dither=1.0):
    h, w = a.shape; t = np.tile(B, (h // 8 + 1, w // 8 + 1))[:h, :w]
    return np.clip(np.floor(a * n + 0.5 + (t - 0.5) * dither), 0, n) / n
def save(name, a, col=(255, 255, 255)):
    h, w = a.shape; o = np.zeros((h, w, 4), np.uint8); o[..., :3] = col; o[..., 3] = np.clip(a * 255 + .5, 0, 255); Image.fromarray(o).save(os.path.join(out, name + '.png'), optimize=True); print(name, w, h, 'mean %.2f' % a.mean())
def edge(a, m=10):   # nothing touches the frame
    h, w = a.shape; y = np.minimum(np.arange(h), np.arange(h)[::-1]) / m; x = np.minimum(np.arange(w), np.arange(w)[::-1]) / m
    return a * np.clip(y, 0, 1)[:, None] * np.clip(x, 0, 1)[None]
# eight banks of fog, 320 x 160 each, two across
at = np.zeros((640, 640), np.float32)
for i, n in enumerate(['02', '03', '04', '06', '08', '01', '07', '03']):
    a = load('T_mountainFog_%s_mask' % n)
    ys, xs = np.where(a > 0.03); a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    a = np.asarray(Image.fromarray((a * 255).astype(np.uint8)).resize((304, 144), Image.BOX), np.float32) / 255
    if i == 7: a = a[:, ::-1] * (0.6 + 0.4 * load('T_smoothCloudsNoise_02_D', 304, 144))
    c = np.zeros((160, 320), np.float32); c[8:152, 8:312] = np.clip(a * 1.1, 0, 1)
    at[i // 2 * 160:i // 2 * 160 + 160, i % 2 * 320:i % 2 * 320 + 320] = steps(edge(c), 10, 0.8)
save('banks', at)
# the haze: a wrapping cloud noise for fog, rain curtains and what drifts through the light
def wrap(a, m):   # crossfade the borders so it tiles
    h, w = a.shape; b = np.roll(np.roll(a, h // 2, 0), w // 2, 1)
    yy = np.abs(np.linspace(-1, 1, h))[:, None]; xx = np.abs(np.linspace(-1, 1, w))[None]; k = np.clip((np.maximum(yy, xx) - (1 - m)) / m, 0, 1); k = k * k * (3 - 2 * k)
    return a * (1 - k) + b * k
a = wrap(load('T_smoothCloudsNoise_02_D', 512, 512), .35); a = np.clip((a - np.percentile(a, 8)) / (np.percentile(a, 97) - np.percentile(a, 8)), 0, 1); save('haze', steps(a, 12, 0.9)); g = (steps(0.6 + 0.4 * a, 20, 0.9) * 255).astype(np.uint8); Image.fromarray(np.dstack([g, g, g, np.full_like(g, 255)])).save(os.path.join(out, 'glow.png'))   # (glow: for light that is added)
a = wrap(load('T_Smoke', 512, 512), .3); a = np.clip((a - np.percentile(a, 25)) / (np.percentile(a, 99) - np.percentile(a, 25)), 0, 1); save('wisps', steps(a, 10, 0.9))
# a puff of smoke in 16 steps (from the 64-frame book), 64 x 64
f = load('T_flipbookSmoke_01'); at = np.zeros((256, 256), np.float32)
for i in range(16):
    k = i * 4; c = f[k // 8 * 256:k // 8 * 256 + 256, k % 8 * 256:k % 8 * 256 + 256]; c = c.reshape(64, 4, 64, 4).mean((1, 3)); at[i // 4 * 64:i // 4 * 64 + 64, i % 4 * 64:i % 4 * 64 + 64] = steps(edge(np.clip(c * 1.25, 0, 1), 4), 6, 0.8)
save('puff', at)
# leaves in three autumn colours: eight steps of a turn, 16 x 16 (a drawn shape: two arcs and a rib)
sh = Image.new('RGBA', (128, 48)); cols = [(204, 124, 38), (176, 66, 32), (146, 140, 48)]
yy, xx = np.mgrid[0:64, 0:64]; X, Y = (xx - 31.5) / 4, (yy - 31.5) / 4
for c, col in enumerate(cols):
    for p in range(8):
        an = p * np.pi / 4 + 0.35; u = X * np.cos(an) + Y * np.sin(an); v = -X * np.sin(an) + Y * np.cos(an); fold = 0.35 + 0.65 * abs(np.cos(p * np.pi / 3))
        m = np.abs(v) < 2.9 * fold * np.clip(1 - (u / 5.6) ** 2, 0, 1); d = np.where(np.abs(v) < 0.45, 0.62, np.where(v > 0, 0.82, 1.12))
        a = m.reshape(16, 4, 16, 4).mean((1, 3)) > 0.4; k = np.where(m, d, 0).reshape(16, 4, 16, 4).sum((1, 3)) / np.maximum(1, m.reshape(16, 4, 16, 4).sum((1, 3)))
        q = np.zeros((16, 16, 4), np.uint8); q[..., :3] = np.clip(np.array(col)[None, None] * k[..., None], 0, 255); q[..., 3] = a * 255; sh.paste(Image.fromarray(q), (p * 16, c * 16))
sh.save(os.path.join(out, 'leaves.png'))
