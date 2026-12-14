"""v0.23.2: the painted shadow under a kneeling man. A few drawings have a flat dark blue or grey dash under the knees; the kit map took it for the
shirt's trim, so it came out yellow, red or green on the grass. It is cut out of the picture and of the map.  shade24.py <role> [apply]"""
import sys, json
sys.path.insert(0, 'Tools/coupe')
import numpy as np, kits2 as K2
from PIL import Image
from scipy.ndimage import label
Image.MAX_IMAGE_PIXELS = None
role = sys.argv[1]; D = 'GameData/Sprites/W98A/' + role
f = json.load(open(D + '.json', encoding='utf-8'))['frames']
a = np.array(Image.open(D + '.png').convert('RGBA')); U = np.array(Image.open(D + '_uv.png')); n = 0; took = {}
for k, v in f.items():
    if not k.split('/')[1].startswith(('celebrate_01', 'celebrate_02')): continue
    x, y, _, w, h = map(int, v[:5]); s = (slice(y, y + h), slice(x, x + w)); c = a[s].astype(int); op = c[..., 3] > 8
    r, g, b = c[..., 0], c[..., 1], c[..., 2]; lo = np.arange(h)[:, None] >= h - 5
    m = op & lo & (b > r + 8) & (b > g + 8) & (b < 175) & (np.maximum(np.maximum(r, g), b) > 45) & (b - np.minimum(r, g) > 16) & (b - np.minimum(r, g) < 110)
    L, q = label(m, structure=np.ones((3, 3)))
    for i in range(1, q + 1):
        z = L == i; ys, xs = np.nonzero(z)
        if z.sum() < 8 or xs.max() - xs.min() < 5 or (xs.max() - xs.min()) < 1.6 * (ys.max() - ys.min()): continue
        if ys.max() < h - 2: continue
        n += int(z.sum()); took[k] = took.get(k, 0) + int(z.sum()); a[s][z] = 0; U[s][z] = 0
print(role, n, len(took), sorted(took.items()))
if len(sys.argv) > 2: Image.fromarray(a).save(sys.argv[2] + '/' + role + '.png'); Image.fromarray(U).save(sys.argv[2] + '/' + role + '_uv.png')
