"""v0.23.2: pixels of the France kit inside a shirt, shorts or sock that no part map took (the belly slide's dark chest bar, pale pixels down the
shorts' side, red specks in the socks) keep France's colour in every other kit. Here each small patch of them that a garment closes round joins that garment.

  python Tools/coupe/uvfill24.py <role> [out folder]     <role>_uv.png (the recolour's map); the drawings are not touched. Prints what it took"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import label, binary_dilation, distance_transform_edt, find_objects, uniform_filter
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import kits2 as K2
Image.MAX_IMAGE_PIXELS = None; S3 = np.ones((3, 3), bool)


ST = None
def lone(u):
    """lone dots of the shorts' side stripe in the middle of the cloth (the back of the shorts): the cloth's own place on the kit"""
    global ST
    if ST is None: ST = np.array(Image.open(os.path.join(K2.KITS, "away23", "norway_away.png")).convert("RGBA"))[..., :3].astype(int)
    g3 = u[..., 2] >> 4 == 3; b = g3 & (np.abs(ST[(40 + (u[..., 1].astype(int) >> 5)).clip(0, 63), u[..., 0].astype(int) >> 2] - np.array([14, 38, 84])).sum(-1) < 60)
    L, n = label(g3 & ~b, structure=S3); d = 0
    if not n or b.sum() < 40: return 0
    _, ix = distance_transform_edt(~b, return_indices=True)
    for i, sl in enumerate(find_objects(L), 1):
        q = tuple(slice(max(0, t.start - 1), t.stop + 1) for t in sl); m = L[q] == i
        if m.sum() > 4: continue
        ring = binary_dilation(m, S3) & ~m
        if b[q][ring].mean() < (.5 if m.sum() == 1 else .8): continue
        Y, X = np.nonzero(m); Y += q[0].start; X += q[1].start
        src = u[Y, X, 2] & 15; u[Y, X, :2] = u[ix[0][Y, X], ix[1][Y, X], :2]; u[Y, X, 2] = 3 * 16 + src; d += len(Y)
    return d


def numbers(role, uv, out):
    """the same for the patches without a number that lie over the drawings (<role>_num23_uv.png)"""
    js = json.load(open(os.path.join(K2.W98, role + ".json")))["frames"]; nj = json.load(open(os.path.join(K2.W98, role + "_num23.json"))); nj = nj["rects"]
    X = np.array(Image.open(os.path.join(K2.W98, role + "_num23_px.png")).convert("RGBA")); PU = np.array(Image.open(os.path.join(K2.W98, role + "_num23_uv.png"))); d = 0; seen = set()
    for k, v in js.items():
        x, y, _, w, h = map(int, v[:5]); q = nj.get("%d,%d" % (x, y))
        if not q or (x, y) in seen: continue
        seen.add((x, y)); mx, my, mw, mh, ox, oy = map(int, q[:6]); z = X[my:my + mh, mx:mx + mw, 3] > 0; u = uv[y:y + h, x:x + w].copy(); u[oy:oy + mh, ox:ox + mw][z] = PU[my:my + mh, mx:mx + mw][z]
        d += lone(u); PU[my:my + mh, mx:mx + mw][z] = u[oy:oy + mh, ox:ox + mw][z]
    Image.fromarray(PU).save(os.path.join(out or K2.W98, role + "_num23_uv.png"), optimize=True); print("number patches", len(seen), "dots", d)


def run(role, out=None, most=45):
    js, a = K2.load(role); p = os.path.join(K2.W98, role + "_uv.png"); U = np.array(Image.open(p)); W = U.copy()
    hd = np.array(Image.open(os.path.join(K2.W98, role + "_head.png"))) > 127
    rects = sorted({tuple(v[:2] + v[3:5]) for v in js["frames"].values()}); took = {}; names = {}
    for k, v in js["frames"].items(): names.setdefault(tuple(v[:2] + v[3:5]), k)
    for r in rects:
        x, y, w, h = r; s = (slice(y, y + h), slice(x, x + w)); c = a[s]; u = W[s]; G = u[..., 2] >> 4; op = c[..., 3] >= 8
        hh, l, ch = K2.kp.hlc(c); hh = np.where(hh < 0, hh + 360, hh)
        skin = (hh >= 8) & (hh <= 42) & (ch >= .36)
        free = op & (G == 0) & ~hd[s] & ~skin
        # his outline round the garment stays as drawn: a pixel beside nothing is not inside anything
        free &= ~binary_dilation(~np.pad(op, 1), np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]], bool))[1:-1, 1:-1]
        L, n = label(free, structure=S3)
        for i, sl in enumerate(find_objects(L), 1):
            m0 = L[sl] == i; sz = int(m0.sum())
            if sz > most: continue
            b = tuple(slice(max(0, q.start - 1), q.stop + 1) for q in sl); m = L[b] == i; ring = binary_dilation(m, S3) & ~m & op[b]
            if not ring.any(): continue
            g = G[b][ring]; cnt = [(g == 1).sum(), (g == 3).sum(), (g == 4).sum()]; gi = (1, 3, 4)[int(np.argmax(cnt))]; fr = max(cnt) / len(g)
            dark = float(l[b][m].mean()) < .16 and float(ch[b][m].mean()) < .12   # black: a fold or a boot
            if fr < (.62 if sz <= 14 else .72) or dark and fr < .85 or gi == 4 and (fr < .8 or sz > 8): continue
            same = G[b] == gi; _, ix = distance_transform_edt(~same, return_indices=True); t = u[b]
            src = K2.own_src(hh[b][m], l[b][m], ch[b][m])
            t[..., 0][m] = t[..., 0][ix[0], ix[1]][m]; t[..., 1][m] = t[..., 1][ix[0], ix[1]][m]; t[..., 2][m] = gi * 16 + src
            if t.shape[-1] > 3: t[..., 3][m] = t[..., 3][ix[0], ix[1]][m]
            took[r] = took.get(r, 0) + sz
        # the pale pink and lilac piping along the hem of France's white shorts and round its blue cuffs: the garment's own edge
        for _ in range(2):
            G = u[..., 2] >> 4; pale = op & (G == 0) & ~hd[s] & ~skin & (l > .40) & (ch < .42); n1, n3, n4 = (uniform_filter((G == q).astype(np.float32), 5, mode="constant") * 25 for q in (1, 3, 4))
            for gi, n in ((1, n1), (3, n3)):
                m = pale & (n >= 7) & (n >= n4 * 3) & (n >= (n3 if gi == 1 else n1)) & (u[..., 2] >> 4 == 0)
                if not m.any(): continue
                _, ix = distance_transform_edt(G != gi, return_indices=True); src = K2.own_src(hh[m], l[m], ch[m])
                u[..., 0][m] = u[..., 0][ix[0], ix[1]][m]; u[..., 1][m] = u[..., 1][ix[0], ix[1]][m]; u[..., 2][m] = gi * 16 + src; took[r] = took.get(r, 0) + int(m.sum())
    dots = 0
    for r in rects: x, y, w, h = r; dots += lone(W[y:y + h, x:x + w])
    print("dots on the shorts", dots)
    n = sum(took.values()); print(role, len(took), "of", len(rects), "drawings,", n, "pixels")
    by = {}
    for r, k in took.items(): t = names[r].split("/")[1].rsplit("_f", 1)[0]; by[t] = by.get(t, 0) + k
    print(sorted(by.items(), key=lambda q: -q[1])[:30])
    o = os.path.join(out or K2.W98, role + "_uv.png"); Image.fromarray(W).save(o, optimize=True); json.dump(sorted([(k, names[r]) for r, k in took.items()], reverse=True), open(os.path.join(out or "Saved/r3/uv", role + "_took.json"), "w"))
    return W


if __name__ == "__main__":
    W = run(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
    if os.path.exists(os.path.join(K2.W98, sys.argv[1] + "_num23_uv.png")): numbers(sys.argv[1], W, sys.argv[2] if len(sys.argv) > 2 else None)
