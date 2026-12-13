"""v0.22.1 number23, first step: where the drawn 10 lies on the back, the chest and the shorts of every drawing of an outfield atlas.

The drawn number is matched with an affine box (centre, angle clockwise, width, height, shear; texels of the drawing's rectangle):
a score over the box of the standing man's number, started from the neck and the body's axis, then from the neighbouring frames of the
same take. About 4 minutes on 20 cores. The results are kept by the drawing's rectangle and its pixels, so a sheet that only grew
(player_tk23 over player_run22) is measured only where it is new.
    python Tools/coupe/numbers23_fit.py [role]      -> Saved/n23/fit/<role>.pkl   (read by numbers23.py)
PF_W98A=<folder>: the sheets of another folder (one still being made) are read there, and numbers23.py writes there; PF_CORES: how many cores"""
import sys, json, os, pickle, time, hashlib, numpy as np
from PIL import Image
from multiprocessing import Pool
from scipy.ndimage import map_coordinates, binary_dilation, label
from scipy.optimize import minimize
W = os.environ.get("PF_W98A", "GameData/Sprites/W98A").replace("\\", "/").rstrip("/") + "/"; FIT = "Saved/n23/fit/"; NP = int(os.environ.get("PF_CORES", 20))
D = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]
LIE = ("tk23_fall",)   # takes that end on the ground: his back, or his chest, may be in sight whichever way he fell
ANG = lambda a: (a + np.pi) % (2 * np.pi) - np.pi

def load(role):
    Image.MAX_IMAGE_PIXELS = None
    js = json.load(open(W + role + ".json")); q = js.get("anim18", {})
    if "base" in q and "numbers" not in q:   # a sheet that grew from another has that one's turned-round copies, down to its own new rows
        b = json.load(open("GameData/Sprites/W98A/%s.json" % q["base"])).get("anim18", {}).get("numbers")
        if b: q["numbers"] = [b[0], min(b[1], q["new_rows"][0])]
    return (js, np.array(Image.open(W + role + ".png").convert("RGBA")), np.array(Image.open(W + role + "_uv.png")), json.load(open(W + role + "_heads.json"))["frames"])
def drawings(js, heads):
    """rectangle -> the first key that shows it; one that is only shown mirrored has the mirrored facing"""
    out = {}
    for k, v in js["frames"].items():
        if turned(js, v): continue
        r = tuple(int(q) for q in (v[0], v[1], v[3], v[4])); d, p = k.split("/", 1); i = D.index(d); f = v[2] > .5
        if f: i = (8 - i) % 8
        t, n = p.rsplit("_f", 1) if "_f" in p else (p, "0"); e = dict(dir=i, take=t, n=int(n), key=k, flip=f, off=v[5:7], head=heads.get(k))
        if r not in out or (out[r]["flip"] and not f): out[r] = e
    return out
def turned(js, v):
    """v0.18's turned-round copies: the rows player_drib18's atlas had them in"""
    q = js.get("anim18", {}).get("numbers"); return bool(q) and q[0] <= v[1] < q[1]

# ---- the drawn number as signed pictures: +1 its print, -1 the cloth, 0 not known (skin, air)
def chans(a, g, kind):
    rgb = a[..., :3].astype(float); r, gg, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]; op = a[..., 3] > 200; mx = rgb.max(-1); ch = mx - rgb.min(-1); w = np.minimum(r, gg)
    if kind == "back":
        ok = op & ~((r > gg + 18) & (r > b + 18)) & ~((mx < 60) & (ch < 25)); return [np.clip((w - 110) / 110, -1, 1) * ok], ok
    skin = (r > gg + 18) & (r > b + 18) & ~((r > 110) & (gg < r * .42) & (b < r * .42)); red = op & (r > 120) & (gg < r * .42) & (b < r * .45); ok = op & ~skin & ~((mx < 60) & (ch < 25))
    if kind == "chest": return [np.where(red, -1, np.clip((w - 75) / 75, -1, 1)) * ok, np.where(red, 1., -.35) * ok], ok
    d = b - r; f = np.where((d > 55) & (gg > 95) & (gg < 200), 1., np.where(d > 70, -.6, -1.)); ok = (np.isin(g, (3, 5)) | (op & (b > 120) & ~skin & ~red)) & op
    return [f * ok], ok
def warp(C, ok, p, TB):
    cx, cy, an, sx, sy, sh = p; gy, gx = TB["gy"], TB["gx"]; c, s = np.cos(an), np.sin(an); x = gx * sx; y = gy * sy + gx * sx * sh; XY = [cy + s * x + c * y, cx + c * x - s * y]
    return [map_coordinates(f, XY, order=1, cval=0.) for f in C], map_coordinates(ok.astype(float), XY, order=1, cval=0.)
def score(p, C, ok, TB, ax):
    """minus the likeness; ax: the body's axis as an angle and the neck"""
    if not (TB["sx"][0] < p[3] < TB["sx"][1] and TB["sy"][0] < p[4] < TB["sy"][1] and abs(p[5]) < TB["sh"]): return 9.
    if ax is not None:
        if abs(ANG(p[2] - ax[0])) > TB["turn"]: return 8.
        if TB["below"] and -(p[0] - ax[1]) * np.sin(ax[0]) + (p[1] - ax[2]) * np.cos(ax[0]) < TB["below"]: return 7.
    fs, o = warp(C, ok, p, TB); w = TB["wt"]; wc = (o * TB["core"]).sum() / TB["core"].sum()
    if wc < TB["see"]: return 5.
    n = sum(k * (f * t * w).sum() / np.sqrt(((f * f * w).sum() + 1e-3) * ((t * t * o * w).sum() + 1e-3)) for f, t, k in zip(fs, TB["t"], TB["k"]))
    return -n * (.5 + .5 * wc) + .06 * abs(p[5]) + (TB["pen"] * abs(ANG(p[2] - ax[0])) if ax else 0.)   # (an arm across it, or a plain patch, says little of its turn)
STEP = (1.5, 1.5, .15, -.12, -.1, .12)
def refine(p, *A, fn=None):
    m = minimize(fn or score, p, args=A, method="Nelder-Mead", options=dict(maxiter=400, xatol=.02, fatol=1e-4, initial_simplex=np.array([p] + [[p[j] + (d if j == i else 0) for j in range(6)] for i, d in enumerate(STEP)])))
    return float(m.fun), [float(v) for v in m.x]
# ---- the back: the whole plate counts alike; first from the neck along the body, then from its neighbours and from every white patch of the shirt
def bscore(p, f0, ok, TB, ax):
    if ax is not None and abs(ANG(p[2] - ax)) > .85: return 8.
    if not (.3 < p[3] < 1.3 and .4 < p[4] < 1.25 and abs(p[5]) < 1.2): return 9.
    (f,), o = warp([f0], ok, p, TB); t = TB["t"][0]; wc = (o * (t > 0)).sum() / (t > 0).sum()
    if wc < .35: return 5.
    return -(f * t).sum() / np.sqrt(((f * f).sum() + 1e-6) * ((t * t * o).sum() + 1e-6)) * (.55 + .45 * wc) + .03 * abs(p[5])
def bscore1(p, f0, ok, TB, ax):
    if not (.3 < p[3] < 1.35 and .45 < p[4] < 1.35 and abs(p[5]) < .9): return 9.
    (f,), o = warp([f0], ok, p, TB); t = TB["t"][0]; cov = o.mean()
    if cov < .25: return 5.
    return -(f * t).sum() / np.sqrt(((f * f).sum() + 1e-6) * ((t * t * o).sum() + 1e-6)) * (.6 + .4 * cov) + .03 * abs(p[5])
def settle(fn, cand, n, da, *A):
    cand.sort(key=lambda q: q[0]); done = []; best = None
    for s0, p in cand:
        if any(np.hypot(p[0] - q[0], p[1] - q[1]) < 2 and abs(p[2] - q[2]) < da for q in done): continue
        done.append(p); b = refine(p, *A, fn=fn)
        if best is None or b[0] < best[0]: best = b
        if len(done) >= n: break
    return best
def baxis(g, h):
    z = np.isin(g, (1, 5))
    if h is None or (g == 3).sum() <= 20 or z.sum() <= 20: return None
    s = np.argwhere(z)[:, ::-1].mean(0); t = np.argwhere(g == 3)[:, ::-1].mean(0); d = t - s; e = t - np.array(h[2:4], float); d = d / np.linalg.norm(d) + e / max(np.linalg.norm(e), 1); return float(np.arctan2(-d[0], d[1]))
def back1(job):
    r, a, g, h, TB, dr = job
    if h is None or np.isin(g, (1, 5)).sum() < 40: return r, None
    (f0,), ok = chans(a, g, "back"); nk = np.array(h[2:4], float); ss = np.argwhere(np.isin(g, (1, 5)))[:, ::-1].mean(0); t = np.argwhere(g == 3)[:, ::-1]
    ax = [v for v in ([t.mean(0) - nk] if len(t) > 20 else []) + [ss - nk]]; an0 = [np.arctan2(-v[0], v[1]) for v in ax]; cand = []
    for an in sorted({round(x + d, 2) for x in an0 for d in (-.5, -.25, 0, .25, .5)}):
        for sx in (1.,) if dr == 4 else (.65, .85, 1.):
            for di in (12, 15, 18):
                for ox in (-6, -3, 0, 3, 6): b = nk + di * np.array([-np.sin(an), np.cos(an)]) + ox * np.array([np.cos(an), np.sin(an)]); p = [b[0], b[1], an, sx, 1., 0.]; cand.append((bscore1(p, f0, ok, TB, None), p))
    b = settle(bscore1, cand, 4, .2, f0, ok, TB, None); ax = baxis(g, h); return r, (-b[0], b[1]) if ax is None or abs(ANG(b[1][2] - ax)) < .85 else None   # (a number across his back is a misreading: the 0 alone in sight)
def back2(job):
    r, a, g, h, TB, starts = job; (f0,), ok = chans(a, g, "back"); ax = baxis(g, h); z = np.isin(g, (1, 5))
    A = (f0, ok, TB, ax); best = None
    for p in starts:
        b = refine(list(p), *A, fn=bscore)
        if best is None or b[0] < best[0]: best = b
    if best is None or best[0] > -.85:
        lab, n = label(binary_dilation((f0 > .2) & binary_dilation(z, np.ones((3, 3))), np.ones((3, 3)))); c = []
        for i in range(1, n + 1):
            y, x = np.nonzero((lab == i) & (f0 > .2))
            if len(x) >= 6: c.append((len(x), x.mean(), y.mean()))
        c.sort(reverse=True); cand = []
        for _, x, y in c[:5]:
            for an in np.arange(-np.pi, np.pi, .3):
                for sx in (.5, .8, 1.):
                    for sy in (.6, 1.):
                        for ox in (-3, 0, 3): q = [x + ox * np.cos(an), y + ox * np.sin(an), an, sx, sy, 0.]; cand.append((bscore(q, *A), q))
        if cand:
            b = settle(bscore, cand, 6, .35, *A)
            if best is None or b[0] < best[0]: best = b
    return r, best and (-best[0], best[1])
def axis(g, h, kind):
    nk = np.array(h[2:4], float); s = np.argwhere(np.isin(g, (1, 5)))[:, ::-1]; t = np.argwhere(g == 3)[:, ::-1]
    v = t.mean(0) - nk if len(t) > 20 else s.mean(0) - nk if len(s) > 30 else np.array([0., 1.])
    return float(np.arctan2(-v[0], v[1])), nk[0], nk[1]
def fit(job):
    r, a, g, h, kind, TB, starts, wide = job
    if h is None: return r, None
    C, ok = chans(a, g, kind); ax = axis(g, h, kind); A = (C, ok, TB, ax); best = None
    for p in starts:
        b = refine(list(p), *A)
        if best is None or b[0] < best[0]: best = b
    if wide and (best is None or best[0] > -.82):
        z = np.argwhere(np.isin(g, (1, 5)) if kind != "shorts" else g == 3)[:, ::-1]
        if len(z) < 30: return r, None
        (x0, y0), (x1, y1) = z.min(0), z.max(0); cand = []
        for x in np.arange(x0 + 2, x1 - 1, 2.):
            for y in np.arange(y0 + 2, y1 - 1, 2.):
                if not ok[int(y), int(x)]: continue
                for d in (-.6, -.3, 0, .3, .6):
                    for sx in (.6, 1.): p = [x, y, ax[0] + d, sx, 1., 0.]; cand.append((score(p, *A), p))
        cand.sort(key=lambda q: q[0]); done = []
        for s0, p in cand:
            if any(np.hypot(p[0] - q[0], p[1] - q[1]) < 2.5 and abs(p[2] - q[2]) < .25 for q in done): continue
            done.append(p); b = refine(p, *A)
            if best is None or b[0] < best[0]: best = b
            if len(done) >= 5: break
    if best is None: return r, None
    return r, (float(-best[0]), best[1])
def template(a, g, js, key, kind, box, m, **lim):
    """the standing man's number: box = its corners in that drawing, m = the cloth round it that counts too"""
    x, y, f, w, h = map(int, js["frames"][key][:5]); C, ok = chans(a[y:y + h, x:x + w], g[y:y + h, x:x + w], kind); x0, y0, x1, y1 = box; cx, cy = (x0 + x1) / 2, (y0 + y1) / 2; l, t, rr, bt = m
    gy, gx = np.meshgrid(np.arange(y0 - t, y1 + bt + .1) - cy, np.arange(x0 - l, x1 + rr + .1) - cx, indexing="ij"); T = [map_coordinates(c, [gy + cy, gx + cx], order=1) for c in C]
    core = ((abs(gx) <= (x1 - x0) / 2 + .5) & (abs(gy) <= (y1 - y0) / 2 + .5)).astype(float)
    if kind == "shorts": T = [np.where(core > 0, 1., -1.)]   # a light blue patch on white
    return dict(gy=gy, gx=gx, t=T, core=core, wt=.4 + .6 * core, **lim)
KINDS = dict(
    back=((3, 4, 5), "north/idle_01_f01", (17, 21, 28, 34), (2, 2, 2, 2), dict(k=(1.,), sx=(.3, 1.3), sy=(.4, 1.3), sh=1., turn=1.35, below=0, see=.35)),
    chest=((0, 1, 7), "south/idle_01_f01", (17, 28, 23, 32), (4, 5, 4, 3), dict(k=(.5, .5), sx=(.35, 1.35), sy=(.45, 1.35), sh=.5, turn=.5, pen=.10, below=11, see=.4)),
    shorts=((0, 1, 2, 6, 7), "south/idle_01_f01", (10, 51, 15, 55), (2, 2, 2, 2), dict(k=(1.,), sx=(.5, 1.5), sy=(.6, 1.5), sh=.35, turn=.75, pen=.12, below=0, see=.4)))
def main(role):
    t0 = time.time(); js, a, u, heads = load(role); g = u[..., 2] >> 4; dr = drawings(js, heads); cut = lambda X, r: X[r[1]:r[1] + r[3], r[0]:r[0] + r[2]]; out = FIT + role + ".pkl"; os.makedirs(FIT, exist_ok=True)
    sig = {r: hashlib.md5(cut(a, r).tobytes() + np.array(dr[r]["head"][2:4] if dr[r]["head"] else [0, 0], float).tobytes()).hexdigest() for r in dr}; old = {}
    for f in os.listdir(FIT):
        if f.endswith(".pkl"):
            P = pickle.load(open(FIT + f, "rb"))
            if isinstance(P, dict) and "sig" in P:
                for r, s in P["sig"].items(): old[s] = {k: P[k].get(r) for k in KINDS}
    fits = {}
    with Pool(NP) as P:
        for kind, (dirs, key, box, m, lim) in KINDS.items():
            TB = template(a, g, js, key, kind, box, m, **lim); rs = [r for r, e in dr.items() if e["dir"] in dirs or (kind != "shorts" and e["take"].startswith(LIE))]; res = {r: old[sig[r]][kind] for r in rs if old.get(sig[r], {}).get(kind)}; new = [r for r in rs if r not in res]; seq = {}
            for r in rs: e = dr[r]; seq.setdefault((e["dir"], e["take"]), {})[e["n"]] = r
            def near(r, lo, reach):
                e = dr[r]; q = seq[(e["dir"], e["take"])]; st = []
                for d in [k * i for i in range(1, reach + 1) for k in (1, -1)]:
                    r2 = q.get(e["n"] + d)
                    if r2 is None or not res.get(r2) or res[r2][0] < lo or not e["head"] or not dr[r2]["head"]: continue
                    p = list(res[r2][1]); p[0] += e["head"][2] - dr[r2]["head"][2]; p[1] += e["head"][3] - dr[r2]["head"][3]; st.append(p)
                return st[:4]
            def better(it): 
                for r, v in it:
                    if v and (res.get(r) is None or v[0] > res[r][0] + .005): res[r] = v
            if kind == "back":
                res.update(P.imap_unordered(back1, [(r, cut(a, r), cut(g, r), dr[r]["head"], TB, dr[r]["dir"]) for r in new], 16))
                for it in range(4):
                    J = [(r, cut(a, r), cut(g, r), dr[r]["head"], TB, near(r, .85 if it < 2 else .75, 3) + ([res[r][1]] if res[r] and it else [])) for r in new if res[r] is None or res[r][0] < .86]; N = list(P.imap_unordered(back2, J, 8))
                    if it == 0: res.update((r, v) for r, v in N if v)   # (the first score is a little kinder)
                    else: better(N)
            else:
                job = lambda r, st, wide: (r, cut(a, r), cut(g, r), dr[r]["head"], kind, TB, st, wide); res.update(P.imap_unordered(fit, [job(r, [], True) for r in new], 8))
                for it in range(3): J = [(r, near(r, .7, 2) + ([res[r][1]] if res[r] else [])) for r in new if not (res[r] and res[r][0] > .85)]; better(P.imap_unordered(fit, [job(r, st, True) for r, st in J if st], 8))
            fits[kind] = res; s = np.array([v[0] if v else 0 for v in res.values()]); print(role, kind, len(rs), "drawings,", len(new), "new; likeness", np.percentile(s, [5, 25, 50, 75]).round(2), "%.0f s" % (time.time() - t0), flush=True)
    pickle.dump(dict(role=role, sig=sig, dr=dr, **fits), open(out, "wb")); print(out)
if __name__ == "__main__": main(sys.argv[1] if len(sys.argv) > 1 else "player_run22")
