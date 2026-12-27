"""v0.31: clean pixel eyes for the sticker portraits.

  python Tools/wc98/ui/portraits_eyes31.py [--out GameData/Portraits31] [--sheet x.png] [names...]

portraits_px.py put all 704 on a 5 px grid with the face on the same lines; each eye came out as the mean of its pixels, a dark smear without
white or pupil (two blind reviewers of v0.30.0 named it first). Each eye is found again on the grid (the darkest pair of patches under the
brows, level, about the face's middle) and drawn in blocks: lid, white, iris with pupil, lower lid. Brow, skin and everything else stay."""
import os, sys, glob, zlib
import numpy as np
from PIL import Image
G, W, H = 5, 56, 84
SRC = 'GameData/Portraits'


def lum(c): return c[..., 0] * .3 + c[..., 1] * .59 + c[..., 2] * .11


def eyes(b):
    """(row, left centre, right centre) of the pupils, in blocks"""
    L = lum(b[..., :3].astype(float)); best = None
    for y in range(33, 37):
        for cx in (27, 27.5, 28, 28.5):
            for d in (4.5, 5, 5.5, 6):
                l, r = int(round(cx - d)), int(round(cx + d))
                # an eye row: dark patch each side, skin under it, skin (the nose) between
                dark = L[y, l - 1:l + 2].mean() + L[y, r - 1:r + 2].mean(); under = L[y + 2, l - 1:l + 2].mean() + L[y + 2, r - 1:r + 2].mean(); nose = L[y, int(cx)]
                s = under - dark + .5 * (2 * nose - dark) - 6 * abs(y - 34) - 5 * abs(cx - 27.75) - 4 * abs(d - 5)
                if best is None or s > best[0]: best = (s, y, l, r)
    return best


def draw(name, a):
    b = a[2::G, 2::G].copy(); s, y, l, r = eyes(b); h = zlib.crc32(name.encode())
    # skin from the cheeks and the forehead, not from the shadow round the eye
    ck = np.concatenate([b[y + 4:y + 6, l - 1:l + 2, :3].reshape(-1, 3), b[y + 4:y + 6, r - 1:r + 2, :3].reshape(-1, 3)]).astype(float); skin = np.median(ck, 0); lk = lum(skin)
    hair = b[14:20, 24:32, :3].reshape(-1, 3).astype(float); lh = lum(np.median(hair, 0)); fair = lk > 135 and lh > 95
    iris = np.array([(96, 60, 34), (74, 46, 28), (62, 40, 26), (110, 78, 40)][h % 4]) if not fair else np.array([(70, 112, 150), (84, 124, 104), (92, 128, 160), (104, 82, 48)][h % 4])
    if lk < 105: iris = np.array([(52, 32, 22), (44, 28, 20)][h % 2])
    white = np.clip(np.array([236, 230, 222]) * (0.74 + 0.16 * min(1, lk / 170)), 0, 255); lid = np.clip(skin * .26, 0, 60); soft = skin * .80; low = skin * .72; crease = skin * .62
    c = b.astype(float)
    for e, sg in ((l, -1), (r, 1)):
        o = [e + sg * k for k in (-2, -1, 0, 1, 2)]          # from the nose out
        for k, x in enumerate(o):
            c[y - 1, x, :3] = lid if k in (1, 2, 3, 4) else crease
            c[y, x, :3] = (soft, white, iris * .55 if k == 2 else white, white, lid)[k]
            c[y + 1, x, :3] = (skin * .9, low, low * .92, low, soft)[k]
            c[y + 2, x, :3] = skin * .5 + c[y + 2, x, :3] * .5 if lum(c[y + 2, x, :3]) < lk * .8 else c[y + 2, x, :3]
        c[y, o[2], :3] = iris * .45; c[y, o[1 if h >> 5 & 1 else 1], :3] = white * .5 + iris * .5   # the iris two blocks wide: pupil and its colour toward the nose
    c = np.clip(np.round(c), 0, 255).astype(np.uint8)
    out = a.copy(); ch = np.any(c != b, -1)
    for yy, xx in zip(*np.nonzero(ch)): out[yy * G:yy * G + G, xx * G:xx * G + G, :3] = c[yy, xx, :3]
    return out, (round(float(s), 1), y, l, r)


if __name__ == '__main__':
    A = sys.argv[1:]; opt = lambda k, d: A[A.index(k) + 1] if k in A else d
    out, sheet = opt('--out', 'GameData/Portraits31'), opt('--sheet', None); names = [x for i, x in enumerate(A) if not x.startswith('--') and (i == 0 or not A[i - 1].startswith('--'))]
    F = [f'{SRC}/{n}.png' for n in names] or sorted(glob.glob(SRC + '/*.png')); os.makedirs(out, exist_ok=True); P = []; R = []
    for f in F:
        n = os.path.basename(f)[:-4]; a = np.array(Image.open(f).convert('RGBA'))
        if a.shape != (420, 280, 4): print('skip', n, a.shape); continue
        o, m = draw(n, a); Image.fromarray(o).save(f'{out}/{n}.png', optimize=True); R.append((m, n)); P.append((a, o))
    R.sort(); print(len(R), 'weakest', [(n, m) for m, n in R[:12]]); print('rows', np.bincount([m[1] for m, _ in R])[30:])
    if sheet:
        c = 6; S = Image.new('RGB', (c * 300, (len(P) + c - 1) // c * 560), (96, 100, 110))
        for i, (a, o) in enumerate(P):
            for k, q in enumerate((a, o)): im = Image.fromarray(q).crop((40, 60, 240, 245)); im = im.resize((292, 270), Image.NEAREST); S.paste(im, (i % c * 300, i // c * 560 + k * 276), im)
        S.save(sheet)
