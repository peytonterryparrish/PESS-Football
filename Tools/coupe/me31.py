"""v0.31: you in the card shop, as real as the people round you (they were photographs, you a match sprite).
  python Tools/coupe/me31.py -> GameData/UI/store29/Images/me31_*.png (not committed: that folder is the shop's own)
From ArtSource/own31/me: walk.png (eight steps, seven of which make a round), stand.png (front, back, reaching up, a pack in his hands, talking).
The shirt was drawn in one pure cyan: grey here, with a picture of its own (me31k_*) that the game draws over it in your kit's colour."""
import numpy as np
from PIL import Image
S, O = 'ArtSource/own31/me/', 'GameData/UI/store29/Images/'; TALL = 490   # picture pixels, head to foot (four to three design units)

def men(f):
    g = np.array(Image.open(f).convert('RGBA')).astype(float); q = g[::4, ::4, 3] > 100; lab = np.zeros(q.shape, int); R = []; n = 0
    for y, x in zip(*np.nonzero(q)):
        if lab[y, x]: continue
        n += 1; st = [(y, x)]; lab[y, x] = n; c = 0
        while st:
            v, u = st.pop(); c += 1
            for p in ((v + 1, u), (v - 1, u), (v, u + 1), (v, u - 1)):
                if 0 <= p[0] < q.shape[0] and 0 <= p[1] < q.shape[1] and q[p] and not lab[p]: lab[p] = n; st.append(p)
        if c > 1500: xs = np.nonzero((lab == n).any(0))[0]; R.append((xs[0] * 4, xs[-1] * 4 + 3, n))
    # every man on a picture of his own: nothing of his neighbour in it
    big = np.kron(lab, np.ones((4, 4), int)); big = np.pad(big, ((0, max(0, g.shape[0] - big.shape[0])), (0, max(0, g.shape[1] - big.shape[1]))))[:g.shape[0], :g.shape[1]]; M = []
    for x0, x1, k in sorted(R):
        m = big == k; e = m.copy()
        for _ in range(5): e[1:] |= e[:-1].copy(); e[:-1] |= e[1:].copy(); e[:, 1:] |= e[:, :-1].copy(); e[:, :-1] |= e[:, 1:].copy()
        h = g.copy(); h[~(e & ((big == k) | (big == 0))), 3] = 0; M.append((x0, x1, h))
    return g, g[..., 3] > 100, M


def split(c):
    r, g, b, al = [c[..., i] for i in range(4)]; kit = (b > r + 28) & (g > r + 38) & (al > 8); L = r * .3 + g * .59 + b * .11
    base = c.copy(); base[kit, :3] = L[kit][:, None]; k = np.zeros_like(c); k[..., :3] = np.clip(L / 142. * 240, 0, 255)[..., None]; k[..., 3] = kit * al
    return base, k, kit

def put(c, k, foot, mid, W, H):
    out = []
    for q in (c, k):
        im = Image.fromarray(np.clip(q, 0, 255).astype(np.uint8)); im = im.resize((round(im.width * k_), round(im.height * k_)), Image.LANCZOS); o = Image.new('RGBA', (W, H)); o.paste(im, (round(W / 2 - mid * k_), round(H - foot * k_))); out.append(o)
    return out

g, a, R = men(S + 'walk.png'); print('walk', len(R)); assert len(R) == 8
ys = np.nonzero(a.any(1))[0]; k_ = TALL / (ys[-1] - ys[0]); W, H = 290, TALL + 8; A, B = Image.new('RGBA', (W * 7, H)), Image.new('RGBA', (W * 7, H))
for n, i in enumerate((0, 1, 2, 3, 4, 6, 5)):
    x0, x1, h = R[i]; c = h[ys[0]:ys[-1] + 1, max(0, x0 - 4):x1 + 5]; b, k, kit = split(c); mid = np.nonzero(kit)[1].mean(); foot = np.nonzero((c[..., 3] > 100).any(1))[0][-1] + 1
    p, q = put(b, k, foot, mid, W, H); A.paste(p, (n * W, 0)); B.paste(q, (n * W, 0))
A.save(O + 'me31_walk.png', optimize=True); B.save(O + 'me31k_walk.png', optimize=True)
g, a, R = men(S + 'stand.png'); print('stand', len(R)); assert len(R) == 5
x0, x1, h = R[0]; y = np.nonzero(a[:, x0:x1].any(1))[0]; k_ = TALL / (y[-1] - y[0])
for i, (x0, x1, h) in enumerate(R):
    y = np.nonzero((h[..., 3] > 100).any(1))[0]; c = h[y[0]:y[-1] + 1, max(0, x0 - 4):x1 + 5]; b, k, kit = split(c); W, H = 370, 660 if i == 2 else TALL + 12
    p, q = put(b, k, c.shape[0], np.nonzero(kit)[1].mean(), W, H); p.save(f'{O}me31_{i}.png', optimize=True); q.save(f'{O}me31k_{i}.png', optimize=True)
