"""v0.22.1 number23: every man his own number. The owner's takes were drawn as one France man with a 10 on his back, chest and
shorts. This takes that 10 out of every drawing of an outfield atlas and says where the number sits, so the game writes his own.

  in    GameData/Sprites/W98A/<role>.png .json _uv.png _heads.json and the fits of numbers23_fit.py (Saved/n23/fit/<role>.pkl: the affine
        box of the drawn 10 on the back, the chest and the shorts of each drawing)
  out   GameData/Sprites/W98A/<role>_num23.png     the number map: R, G = u, v of the number's box (x * 1.4 - .2; v 0..123 shirt,
                                                   132..255 shorts), B = the cloth's light, A = how much of the texel is cloth in sight
        GameData/Sprites/W98A/<role>_num23_px.png  same layout: the cloth under the old 10 (A = 255 where a texel changes)
        GameData/Sprites/W98A/<role>_num23_uv.png  same layout: its U, V, garment * 16 + source
        GameData/Sprites/W98A/<role>_num23.json    "x,y" of a drawing's rectangle -> [x, y, w, h in the map, offset in the rectangle, number 0/1]
The atlas itself is not touched: without the switch (number23) the game draws the 10 as before.
    python Tools/coupe/numbers23.py [role]"""
import sys, json, pickle, numpy as np, time
from PIL import Image
from multiprocessing import Pool
from scipy.ndimage import gaussian_filter, binary_dilation, binary_opening, label
sys.path.insert(0, __file__.replace("\\", "/").rsplit("/", 1)[0])
from numbers23_fit import load, turned, FIT, W, NP, LIE, D as DN
NOM = dict(b=(12., 13.), c=(6., 5.), s=(6., 5.))           # the fits' boxes, texels
NEW = dict(b=(14.4, 15.6), c=(9.2, 8.), s=(10.4, 8.4))     # the new ones (a fit's own squeeze comes on top: shorts are drawn at .67)
LO = dict(b=.72, c=.80, s=.72)                              # a fit below this is not trusted
LOOP = ("walk", "jog", "run", "sprint", "dribble", "idle", "jockey")
def mat(p): # columns: the box's x and y axis, texels a unit of the fit's box
    c, s = np.cos(p[2]), np.sin(p[2]); sx, sy, sh = p[3:6]
    return np.array([[c * sx - s * sx * sh, -s * sy], [s * sx + c * sx * sh, c * sy]])
def skin(a):
    r, g, b = (a[..., i].astype(int) for i in range(3)); return (r > g + 18) & (r > b + 18)
def keyparts(k):
    d, p = k.split("/", 1); t, n = p.rsplit("_f", 1) if "_f" in p else (p, "0"); return d, t, int(n)
def boxes(js, heads, dr, fits):
    """every drawing's boxes: kind -> (centre, matrix, seen); smoothed along its take"""
    F = js["frames"]; out = {r: {} for r in dr}; seq = {}
    for k, v in F.items():
        r = tuple(int(q) for q in (v[0], v[1], v[3], v[4]))
        if r not in dr or (v[2] > .5) != dr[r]["flip"]: continue
        d, t, n = keyparts(k); seq.setdefault((d, t), {})[n] = (r, k)
    for kind in "bcs":
        res = fits[kind]
        for (d, t), q in seq.items():
            ns = sorted(q); N = ns[-1] + 1; loop = t.startswith(LOOP); D = {}
            for n in ns:
                r, k = q[n]; f = res.get(r); h = heads.get(k); v = F[k]
                if not f or not h: continue
                if v[2] > .5: continue
                nk = np.array(h[2:4], float); D[n] = [np.array(f[1][:2]) - nk, mat(f[1]), (f[0] >= LO[kind] or (kind, d, t, n) in SURE or (d, t, n) in PRONE) and not hidden(kind, d, t, n) and (kind, d, t, n) not in DOUBT, nk, r]
            get = lambda n: D.get(n % N if loop else n)
            good = [n for n in D if D[n][2]]
            if not good: continue
            S = {}
            for n, e in D.items():
                c, M, ok, nk, r = e
                nb = [(dn, get(n + dn)) for dn in (-2, -1, 1, 2)]; nb = [(dn, x) for dn, x in nb if x and x[2]]
                if not ok:
                    # not read: between its neighbours, if both sides (or the next one) are
                    l = [x for dn, x in nb if dn < 0]; g = [x for dn, x in nb if dn > 0]; z = ([l[-1]] if l else []) + ([g[0]] if g else [])
                    if not z or (len(z) < 2 and abs([dn for dn, x in nb if x is z[0]][0]) > (2 if loop else 1)): continue
                    c = sum(x[0] for x in z) / len(z); M = sum(x[1] for x in z) / len(z)
                near = [(dn, x) for dn, x in nb if np.linalg.norm(x[1] - M) < .45 and np.linalg.norm(x[0] - c) < 4.]
                wt = {0: 3., 1: 2., 2: 1.} if loop else {0: 2., 1: 1., 2: 0.}; sw = wt[0]; M2 = M * wt[0]; c2 = c * wt[0] * 2; cw = wt[0] * 2
                for dn, x in near: M2 = M2 + x[1] * wt[abs(dn)]; sw += wt[abs(dn)]; c2 = c2 + x[0] * wt[abs(dn)]; cw += wt[abs(dn)]
                S[n] = (c2 / cw + nk, M2 / sw, ok, r, c + nk, M)
            for n, (c2, M2, ok, r, c0, M0) in S.items():
                if kind in out[r]: continue
                out[r][kind] = dict(c=c2, M=M2, ok=ok, c0=c0, M0=M0, seq=(d, t, n))
    return out, seq
def hidden(kind, d, t, n):
    """drawings that do not show the number at all (looked at one by one on the contact sheets)"""
    if kind == "b" and t == "volley_01" and n >= 6: return True
    if kind == "b" and t == "header_02" and d == "north" and n in (9, 10, 11): return True
    if kind in "cs" and t == "header_02" and d.startswith("south") and n >= 7: return True
    if kind == "s" and d in ("west", "south-west") and not t.endswith("22") and "22_" not in t: return True   # (drawn facing west: the patch is on the far leg)
    if kind == "s" and t == "volley_01" and d == "south-west" and n >= 7: return True
    if kind in "cs" and t == "celebrate_02" and d == "south-east" and n >= 11 + (kind == "s"): return True
    return False
# read right though the score is low; a back seen in a drawing that faces the camera (he lies on his front); white bits to take off by themselves
SURE = {("b", "north-west", "cross_00", 0), ("b", "north-east", "volley_01", 4)} | {("b", "north-east", "header_02", n) for n in range(10, 15)}
DOUBT = {("b", "north-east", "shot_hard_00", 11)}   # misread; taken from its neighbours
PRONE = {("south-east", "celebrate_02", 13): [69.29, 19.63, 1.16, .75, .47, -.48], ("south-east", "celebrate_02", 14): [65.3, 31.61, 1.2, .75, .51, -.52]}
BITS = {("east", "celebrate_02", 14), ("north-east", "volley_01", 5), ("north-west", "volley_01", 9), ("north-west", "volley_01", 13), ("north", "volley_01", 12), ("north", "volley_01", 13), ("south", "header_02", 14), ("south", "header_02", 13), ("north-east", "shot_hard_00", 10),
        ("south-east", "celebrate_02", 12), ("south", "pass_04", 9)}
# v0.23, a man on the ground (takes LIE): his back may be in sight whichever way he fell, small, upside down or past an arm. Looked at one by
# one: "show" = the number's place set by hand (centre, its width and its height as they lie in the drawing), "plain" = the same for a back seen
# edge on: the old number is taken off and none is written, "read" = the fit is right, "move" = the old one was drawn thin at
# the side of a back seen flat: taken off there, the new one goes here. Any other back of these that faces the camera has none.
LYING = json.load(open(__file__.replace("\\", "/").rsplit("/", 1)[0] + "/numbers23_lying.json")); PLAIN = {keyparts(k) for k in LYING["plain"]}; MOVE = {keyparts(k): v for k, v in LYING["move"].items()}
def byhand(v):
    """a box set by hand (centre, width and height as they lie in the drawing) as one of the fits' boxes"""
    (cx, cy, wx, wy, hx, hy), (nw, nh) = v, NOM["b"]; an = np.arctan2(-hx, hy); a, b = np.cos(an), np.sin(an); x = a * wx + b * wy; y = a * wy - b * wx
    return [cx - .5, cy - .5, an, x / nw, np.hypot(hx, hy) / nh, y / x]
def lying(fits, dr):
    for r, e in dr.items():
        d, t, n = k = DN[e["dir"]], e["take"], e["n"]; q = "%s/%s_f%02d" % k; v = LYING["show"].get(q) or LYING["plain"].get(q); north = d.startswith("north")
        if v: fits["b"][r] = (1., byhand(v))
        elif q in LYING["read"]: fits["b"][r] = (1., fits["b"][r][1])
        elif t.startswith(LIE) and (not north or fits["b"].get(r, (0,))[0] < .6): fits["b"].pop(r, None)
        if t.startswith(LIE) and (north or (d == "south-east" and t == "tk23_fall_R" and 1 < n < 7)): fits["c"].pop(r, None)
        if care(e) > 1 and (d.endswith("east") or d == "south"): fits["s"].pop(r, None)
def care(e):
    """0: a drawing of the first sheet; 1, 2: one of the tackles (his seam between shirt and shorts is left alone); 2: no number on his shorts in sight, nothing to take off them; 3: it lies on
    a raised thigh, too flat to write on: taken off"""
    d, t, n = DN[e["dir"]], e["take"], e["n"]
    if not t.startswith("tk23_"): return 0
    if d == "east" and t == "tk23_poke_R" and 2 < n < 7: return 3
    return 2 if d.startswith("north") or d in ("west", "south-west") or (t.startswith(LIE) and (d == "south" and (n > 1 if "fall_" in t else n < 6) or d == "east" and t == "tk23_fall_R" and n > 5 or d == "south-east" and t == "tk23_fall_R" and 2 < n < 8)) else 1
def inside(c, M, w, h, hw, hh):
    """box coordinates of every texel of a w x h rectangle, -1..1 inside the box of half size hw, hh (fit units)"""
    I = np.linalg.inv(M); y, x = np.mgrid[0:h, 0:w]; dx, dy = x - c[0], y - c[1]
    return (I[0, 0] * dx + I[0, 1] * dy) / hw, (I[1, 0] * dx + I[1, 1] * dy) / hh
def fill(v, good, hole):
    """values of the hole carried on from the good texels: the plane through those near it, and what is left of them smoothed"""
    y, x = np.nonzero(good); A = np.c_[np.ones(len(x)), x, y]
    k, *_ = np.linalg.lstsq(A, v[good], rcond=None); Y, X = np.mgrid[0:v.shape[0], 0:v.shape[1]]
    pl = k[0] + k[1] * X[..., None] + k[2] * Y[..., None]; r = np.where(good[..., None], v - pl, 0.); num = 0.; den = 1e-6
    for s, w in ((1.2, 1.), (2.5, .02), (6., .0005)):
        g = gaussian_filter(good.astype(float), s); num = num + w * np.stack([gaussian_filter(r[..., i], s) for i in range(v.shape[-1])], -1); den = den + w * g
    return np.where(hole[..., None], pl + num / den[..., None] if np.ndim(den) else pl, v)
def specks(m, cloth, op, n0, size):
    """the small pieces of m that lie in the cloth"""
    o = np.zeros_like(m); lab, c = label(m, np.ones((3, 3)))
    for i in range(1, c + 1):
        q = lab == i; y, x = np.nonzero(q); ring = binary_dilation(q, iterations=2) & ~q & op
        if q.sum() >= n0 and np.ptp(y) <= size and np.ptp(x) <= size and ring.any() and cloth[ring].mean() > (.3 if size < 20 else .75): o |= q
    return o
def drawing(job):
    r, a, u, bx, bits, new = job; h, w = a.shape[:2]; g = (u[..., 2] >> 4).astype(int); src = u[..., 2] & 15; a0 = a
    a = a.copy(); u = u.copy(); rgb = a[..., :3].astype(float); R, G, B = rgb[..., 0], rgb[..., 1], rgb[..., 2]; op = a[..., 3] > 127; sk = skin(a)
    red = (R > 120) & (G < R * .42) & (B < R * .45); blue = (np.minimum(R, G) < 62) & (B > 110) & ~red   # France's shirt as drawn
    ch = np.zeros((h, w), bool); was = {}
    if "b" in bx:   # feet of the old figures that the UV map calls shorts, in the middle of the shirt: shirt
        lab, c = label(g == 3, np.ones((3, 3)))
        for i in range(1, c + 1):
            q = lab == i
            if q.sum() > 40: continue
            ring = binary_dilation(q) & ~q & op
            if ring.any() and np.isin(g[ring], (1, 5)).mean() > .8: g[q] = 5
    plain = "b" in bx and bx["b"]["seq"] in PLAIN; seam = binary_dilation(binary_opening((g == 3) & (np.minimum(R, G) > 130), np.ones((3, 3))) if plain else g == 3, np.ones((3, 3)), iterations=1 if plain else 2) if new else np.zeros_like(ch)
    # ---- the old 10 off the shirt
    for kd in "bc":
        if kd not in bx: continue
        b = bx[kd]; nw, nh = NOM[kd]; gr = 2. if kd == "b" else 1.6
        for c, M in ((b["c0"], b["M0"]),):
            p, q = inside(c, M, w, h, 1., 1.); z = (abs(p) <= nw / 2 + gr / max(.5, np.linalg.norm(M[:, 0]))) & (abs(q) <= nh / 2 + gr) & ~seam
            tor = np.isin(g, (1, 5)) | ((g == 0) & op & ~sk & (B > 90)) | (plain & (g == 3))
            m = z & tor & op & ~blue & ~red & (~sk | np.isin(g, (1, 5)))
            m |= z & tor & op & (g == 5); m |= binary_dilation(m) & z & tor & op & ~red & ~sk
            ch |= m; was[kd] = int(m.sum())
            if kd == "b":   # what of it lies a little beside the box: white pieces on the shirt round it
                far = (abs(p) <= nw * .8 + 2) & (abs(q) <= nh * .8 + 1) & ~seam; e = far & ~ch & op & (g != 3) & (np.minimum(R, G) > 88) & (abs(R - G) < 45) & ~sk & ~red & (np.isin(g, (1, 5)) | (B > 90))
                ch |= binary_dilation(specks(e, ((g == 1) & blue) | ch, op, 1, 14), np.ones((3, 3))) & (specks(e, ((g == 1) & blue) | ch, op, 1, 14) | (np.isin(g, (1, 5)) & ~blue & ~sk & ~red)) & far
    if bits: ch |= binary_dilation(specks(op & (np.minimum(R, G) > 100) & (abs(R - G) < 45) & np.isin(g, (1, 5)), (g == 1) & blue, op, 3, 99), np.ones((3, 3))) & np.isin(g, (1, 5)) & ~red
    if ch.any():
        ys, xs = np.nonzero(ch); near = np.zeros_like(ch); near[max(0, ys.min() - 5):ys.max() + 6, max(0, xs.min() - 5):xs.max() + 6] = True
        good = near & (g == 1) & (src == 0) & blue & ~ch & op
        if good.sum() < 12: good = (g == 1) & (src == 0) & ~ch & op & ~red
        if good.sum() >= 6:
            a[..., :3][ch] = np.clip(fill(rgb, good, ch), 0, 255)[ch].round().astype(np.uint8)
            gu = near & (g == 1) & ~ch & op
            if gu.sum() < 12: gu = good
            back = np.cos(u[..., 0][gu] / 128. * np.pi).mean() > 0; U = u[..., 0].astype(float)
            if back: U = (U + 128) % 256 - 128                           # the seam of U runs down the back
            V = np.stack([U, u[..., 1].astype(float)], -1); V = fill(V, gu, ch); uu = V[..., 0].round().astype(int)
            uu = (uu % 256) if back else np.clip(uu, 0, 255)
            u[..., 0][ch] = uu[ch]; u[..., 1][ch] = np.clip(V[..., 1], 0, 255).round().astype(int)[ch]; u[..., 2][ch] = 16
    # ---- and off the shorts: the light blue patch, wherever it is (the darker blue is the stripe down the side)
    d_ = B - R; leg = np.isin(g, (3, 5)) | ((g == 2) & (B > 192) & (G > 84)); patch = leg & op & (d_ > 48) & (G > 84) & (G < 205) & ~sk; chs = np.zeros_like(ch)
    if new > 1: patch[:] = False
    if "s" in bx:
        b = bx["s"]; p, q = inside(b["c0"], b["M0"], w, h, 1., 1.); z = (abs(p) <= 3 + 2.2) & (abs(q) <= 2.5 + 2.2)
        soft = leg & op & (d_ > 22) & (G > 80) & ~sk; chs = z & soft & ~((d_ > 120) & (G < 88)); chs = (binary_dilation(chs & patch, iterations=2) & chs) | (z & patch); was["s"] = int((z & patch).sum())
    chs |= binary_dilation(specks(patch & ~ch & ((B > 192) | (G > 110)), op & (g != 1) & ~ch & (np.minimum(R, G) > 170), op & ~sk, 2, 9), np.ones((3, 3))) & leg & ~ch & op & (d_ > 22) & ~sk & ~((d_ > 100) & (G < 90) & (B < 192))
    if new == 1 and "s" in bx:   # what of the patch the UV map calls shirt
        z = (abs(p) <= 6) & (abs(q) <= 5.5) & op & ~sk & (g != 4) & binary_dilation(g == 3, iterations=2); e = z & (d_ > 48) & (G > 108) & (B > 185) & (R < 150); chs |= binary_dilation(e, np.ones((3, 3))) & z & (d_ > 22) & (G > 92)
    if new == 3: chs = binary_dilation(op & (R < 150) & (G > 140) & (B > 232) & binary_dilation(g == 3, iterations=3), np.ones((3, 3))) & op & (d_ > 18) & (G > 95) & ~sk   # (the UV map calls the patch shirt)
    if chs.any():
        ys, xs = np.nonzero(chs); near = np.zeros_like(ch); near[max(0, ys.min() - 5):ys.max() + 6, max(0, xs.min() - 5):xs.max() + 6] = True
        good = near & (g == 3) & (src == 1) & (np.minimum(R, G) > 150) & ~chs & op
        if good.sum() < 8: good = (g == 3) & (np.minimum(R, G) > 150) & ~chs & op
        if good.sum() >= 6:
            a[..., :3][chs] = np.clip(fill(rgb, good, chs), 150, 255)[chs].round().astype(np.uint8)
            gu = near & (g == 3) & ~chs & op; gu = gu if gu.sum() >= 8 else good; V = fill(u[..., :2].astype(float), gu, chs)
            u[..., :2][chs] = np.clip(V, 0, 255).round().astype(np.uint8)[chs]; u[..., 2][chs] = 3 * 16 + 1
            ch |= chs
    # ---- the new number: bigger, held inside the cloth's outline
    g2 = (u[..., 2] >> 4).astype(int); B2 = {}
    for kd, b in bx.items():
        if was.get(kd, 0) < dict(b=7, c=4, s=9 if b["seq"][0] in ("west", "south-west") else 4)[kd]: continue   # none of the old one in sight here: none of the new one
        if kd == "b" and b["seq"] in PLAIN: continue
        hw, hh = NEW[kd][0] / 2, NEW[kd][1] / 2; c, M = b["c"].copy(), b["M"].copy()
        if kd == "b" and b["seq"] in MOVE: p = byhand(MOVE[b["seq"]]); c, M = np.array(p[:2]), mat(p)
        if kd == "c": c = c + M[:, 1] * (NEW[kd][1] - NOM[kd][1]) / 2 * .8   # its top stays under the chest band
        # as tall as on every other drawing, unless he bends
        L = np.linalg.norm(M[:, 1]); M[:, 1] *= np.clip(max(L, .9) / L, 1., 1.25)
        cloth = np.isin(g2, (3,) if kd == "s" else (1,)); other = (g2 == 2) | ((g2 == 0) & op) | (g2 == 5)
        gx, gy = np.meshgrid(np.linspace(-1, 1, 15), np.linspace(-.9, .9, 9)); best = None
        def air(t, k, ty=0.):
            X = c[0] + M[0, 0] * (gx * hw * k + t) + M[0, 1] * (gy * hh + ty); Y = c[1] + M[1, 0] * (gx * hw * k + t) + M[1, 1] * (gy * hh + ty)
            xi, yi = X.round().astype(int), Y.round().astype(int); ok = (xi >= 0) & (yi >= 0) & (xi < w) & (yi < h); v = np.zeros(X.shape); s = np.zeros(X.shape)
            v[ok] = op[yi[ok], xi[ok]]; s[ok] = cloth[yi[ok], xi[ok]]; return 1 - v.mean(), s.mean()
        wse, wt, tys = (4., .10, (0., -1., -2.)) if kd == "s" else (.6, .12, (0.,)) if kd == "c" else (1.2, .12, (0., 1., 2., -1.))
        for ty in tys:
            for k in (1., .92, .84, .76, .68, .6):
                for t in np.arange(-6, 6.1, .5) if kd == "s" else np.arange(-4, 4.1, .5):
                    ar, se = air(t, k, ty); sc = ar * 14 + (1 - k) * 1.6 + (abs(t) + abs(ty) * 1.5) * wt - se * wse
                    if best is None or sc < best[0] - 1e-9: best = (sc, t, k, ar, se, ty)
        B2[kd] = dict(c=c, M=M, t=best[1], k=best[2], y=best[5], seen=best[4], ok=b["ok"], seq=b["seq"])
    return r, a[..., :3], u, ch, B2
def place(job):
    """the number map of one drawing from its settled boxes"""
    r, a, u, al, ch, bx = job; h, w = al.shape; g = u[..., 2] >> 4; op = al > 127; m = np.zeros((h, w, 4), np.uint8); cov = np.zeros((h, w)); best = np.full((h, w), 1e9); nb = 0; ext = []
    for kd, b in bx.items():
        hw, hh = NEW[kd][0] / 2 * b["k"], NEW[kd][1] / 2; c = b["c"] + b["M"][:, 0] * b["t"] + b["M"][:, 1] * b["y"]; cloth = (g == (3 if kd == "s" else 1)) & op
        p, q = inside(c, b["M"], w, h, hw, hh); z = (abs(p) <= 1.25) & (abs(q) <= 1.25); A = np.where(z & cloth, al / 255., 0.)
        core = (abs(p) <= 1) & (abs(q) <= 1)
        if (core & cloth).sum() < .22 * 4 * hw * hh * abs(np.linalg.det(b["M"])): continue   # next to nothing of it in sight
        uu = np.clip(((p / 2 + .5) + .2) / 1.4, 0, 1) * 255; vv = np.clip(((q / 2 + .5) + .2) / 1.4, 0, 1) * 123 + (132 if kd == "s" else 0); dist = np.maximum(abs(p), abs(q)) * hh
        L = (.299 * a[..., 0] + .587 * a[..., 1] + .114 * a[..., 2]) / 255.; K = np.where(g == 3, L / .945, np.where(u[..., 2] == 17, L / .945, L / .25)); K = np.where(cloth, K, 1.); K = gaussian_filter(K, .8)
        t = dist < best; best = np.where(t, dist, best); m[..., 0] = np.where(t, uu.round(), m[..., 0]); m[..., 1] = np.where(t, vv.round(), m[..., 1]); m[..., 2] = np.where(t, np.clip(K * 128, 1, 255).round(), m[..., 2])   # (never 0 inside: the game's mips tell a drawing's own texels by it)
        cov = np.maximum(cov, A); ys, xs = np.nonzero(A > 0); nb += 1
        if len(xs): ext.append((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    m[..., 3] = (cov * 255).round(); ys, xs = np.nonzero(ch)
    if len(xs): ext.append((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    if not ext: return r, None
    e = np.array(ext); x0, y0, x1, y1 = max(0, e[:, 0].min() - 1), max(0, e[:, 1].min() - 1), min(w, e[:, 2].max() + 1), min(h, e[:, 3].max() + 1)
    return r, (int(x0), int(y0), int(x1), int(y1), int(nb > 0), m[y0:y1, x0:x1], a[y0:y1, x0:x1], u[y0:y1, x0:x1], ch[y0:y1, x0:x1])
def settle(B, js):
    """the shifts and squeezes of a take's drawings, evened out"""
    S = {}
    for r, bx in B.items():
        for kd, b in bx.items(): d, t, n = b["seq"]; S.setdefault((kd, d, t), {})[n] = b
    for (kd, d, t), q in S.items():
        N = max(q) + 1; loop = t.startswith(LOOP)
        for key in ("t", "k", "y"):
            v = {n: b[key] for n, b in q.items()}
            for _ in range(2):
                o = {}
                for n in v:
                    nb = [v[m] for m in (((n - 1) % N, (n + 1) % N) if loop else (n - 1, n + 1)) if m in v]; mean = (2 * v[n] + sum(nb)) / (2 + len(nb)); o[n] = min(mean, v[n] + .06) if key == "k" else mean
                v = o
            for n, b in q.items(): b[key] = v[n]
def main(role):
    t0 = time.time(); js, A, UV, heads = load(role); F = js["frames"]; P = pickle.load(open(FIT + role + ".pkl", "rb")); dr = P["dr"]; fits = dict(b=P["back"], c=P["chest"], s=P["shorts"])
    for r, e in dr.items():
        if (DN[e["dir"]], e["take"], e["n"]) in PRONE: fits["b"][r] = (1., PRONE[DN[e["dir"]], e["take"], e["n"]])
    lying(fits, dr); bx, seq = boxes(js, heads, dr, fits)
    # the turned-round copies (v0.18: a drawing that is shown mirrored, its 10 turned round beforehand) have their original's boxes
    twin = {}
    for k, v in F.items():
        if not turned(js, v): continue
        d, p = k.split("/", 1); o = F[{"north-west": "north-east", "south-west": "south-east", "west": "east"}[d] + "/" + p]; r = tuple(int(q) for q in (v[0], v[1], v[3], v[4])); ro = tuple(int(q) for q in (o[0], o[1], o[3], o[4]))
        if r in twin: continue
        assert r[2:] == ro[2:], k; twin[r] = ro; bx[r] = {}
        for kd, b in bx.get(ro, {}).items():
            bx[r][kd] = dict(b, seq=(d,) + b["seq"][1:])
    cut = lambda X, r: X[r[1]:r[1] + r[3], r[0]:r[0] + r[2]]
    jobs = [(r, cut(A, r), cut(UV, r), b, r in dr and (DN[dr[r]["dir"]], dr[r]["take"], dr[r]["n"]) in BITS, care(dr[r]) if r in dr else 0) for r, b in bx.items()]
    with Pool(NP) as P:
        res = {q[0]: q[1:] for q in P.imap_unordered(drawing, jobs, 16)}; B = {r: v[3] for r, v in res.items()}; settle(B, js)
        pl = dict(P.imap_unordered(place, [(r, res[r][0], res[r][1], cut(A, r)[..., 3], res[r][2], B[r]) for r in res], 16))
    print(len(jobs), "drawings", {k: sum(k in b for b in B.values()) for k in "bcs"}, "with a number", sum(bool(v and v[4]) for v in pl.values()), "changed", sum(bool(v) for v in pl.values()), "%.0f s" % (time.time() - t0))
    # ---- packed on shelves
    W2 = 2048; it = sorted(((v[3] - v[1], v[2] - v[0], r) for r, v in pl.items() if v), reverse=True); x = y = sh = 0; pos = {}
    for h, w, r in it:
        if x + w + 2 > W2: x = 0; y += sh; sh = 0
        if sh == 0: sh = (h + 2 + 1) // 2 * 2
        pos[r] = (x, y); x += (w + 2 + 1) // 2 * 2
    H2 = (y + sh + 63) // 64 * 64; M = np.zeros((H2, W2, 4), np.uint8); X = np.zeros((H2, W2, 4), np.uint8); U = np.zeros((H2, W2, 3), np.uint8); J = {}
    for h, w, r in it:
        x0, y0, x1, y1, nb, m, a, u, c = pl[r]; x, y = pos[r]; M[y:y + h, x:x + w] = m
        X[y:y + h, x:x + w, :3][c] = a[c]; X[y:y + h, x:x + w, 3][c] = 255; U[y:y + h, x:x + w][c] = u[c]; J["%d,%d" % r[:2]] = [x, y, w, h, x0, y0, nb]
    Image.fromarray(M).save(W + role + "_num23.png"); Image.fromarray(X).save(W + role + "_num23_px.png"); Image.fromarray(U).save(W + role + "_num23_uv.png")
    json.dump(dict(size=[W2, H2], rects=J), open(W + role + "_num23.json", "w"), separators=(",", ":")); pickle.dump((B, bx, dr, seq), open(FIT + role + ".boxes", "wb"))
    print("map", W2, H2, "%.0f s" % (time.time() - t0))
if __name__ == "__main__": main(sys.argv[1] if len(sys.argv) > 1 else "player_run22")
