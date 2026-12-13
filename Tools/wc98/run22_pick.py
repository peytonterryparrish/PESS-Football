"""v0.21.3: one clean, even stride for every pace and facing out of everything drawn for it (Tools/wc98/run22.py): the facing itself, its
second and third drawing (_s1, _s2), and the opposite side's drawings mirrored half a cycle on (his left foot where the other had his right).
The chain of 24 is chosen whole: neighbouring drawings must follow on from each other, a broken drawing (no boots, a loose bit, grain) is
dear, and so is changing from one set to another. Writes ArtWork/wc98/takes/france/run22_pick/<pace>/<facing>/, which run22_atlas.py packs.

  python Tools/wc98/run22_pick.py [paces]"""
import os, sys, json
import numpy as np
from PIL import Image, ImageOps
from scipy.ndimage import label, shift
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
for p in (HERE, os.path.join(ROOT, "Tools", "coupe"), os.path.join(ROOT, "Tools", "pixellab")): sys.path.insert(0, p)
import run22 as R
OUT = os.path.join(os.path.dirname(R.OUT), "run22_pick"); N = R.N
TW = {"west": "east", "north-west": "north-east", "south-west": "south-east", "east": "west", "north-east": "north-west", "south-east": "south-west", "north": "north", "south": "south"}


def mirror_kps(k):
    sw = lambda l: l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT")
    return [dict(p, x=1 - p["x"], label=sw(p["label"])) for p in k]


def hip(k): L = {p["label"]: p for p in k}; return np.array([(L["LEFT HIP"]["x"] + L["RIGHT HIP"]["x"]) * 128, (L["LEFT HIP"]["y"] + L["RIGHT HIP"]["y"]) * 128])


def stats(im):
    a = np.array(im).astype(float); m = a[..., 3] > 128; l = a[..., :3].mean(-1); g = np.abs(l[1:-1, 1:-1] * 4 - l[:-2, 1:-1] - l[2:, 1:-1] - l[1:-1, :-2] - l[1:-1, 2:])
    mm = m[1:-1, 1:-1] & m[:-2, 1:-1] & m[2:, 1:-1] & m[1:-1, :-2] & m[1:-1, 2:]; ys = np.nonzero(m.any(1))[0]; low = np.zeros_like(m); low[ys.max() - int((ys.max() - ys.min()) * .45):] = 1
    s = np.sort(np.bincount(label(a[..., 3] > 40, np.ones((3, 3)))[0].ravel())[1:])[::-1]
    return np.array([g[mm].mean(), (m & low & (a[..., :3].max(-1) < 70)).sum(), m.sum(), s[1:].sum()])


def load(d, flip):
    if not os.path.exists(d + "/meta.json") or not os.path.exists(d + "/f%02d.png" % (N - 1)): return None
    k = json.load(open(d + "/kps.json")); F = [Image.open(d + "/f%02d.png" % i).convert("RGBA") for i in range(N)]; st = np.array([stats(f) for f in F]); med = np.median(st, 0); bad = []
    for i in range(N):
        r = np.median(st[[(i + j) % N for j in (-2, -1, 1, 2)]], 0)
        bad.append(.5 * (st[i, 0] > r[0] * 1.18) + .6 * (st[i, 1] < r[1] * .45) + .25 * (st[i, 1] < r[1] * .6) + .4 * (abs(st[i, 2] / r[2] - 1) > .14) + .5 * (st[i, 3] > 25))
    if flip: F = [ImageOps.mirror(F[(i + N // 2) % N]) for i in range(N)]; k = [mirror_kps(k[(i + N // 2) % N]) for i in range(N)]; bad = [bad[(i + N // 2) % N] for i in range(N)]
    return F, k, bad


def sil(im, at):
    a = np.array(im)[..., 3] > 100; o = np.zeros((170, 170), bool); x0, y0 = int(round(at[0])) - 85, int(round(at[1])) - 85
    ys, xs = np.nonzero(a); y, x = ys - y0, xs - x0; ok = (y >= 0) & (y < 170) & (x >= 0) & (x < 170); o[y[ok], x[ok]] = 1; return o


def pick(pace, face):
    src = []
    for nm, f, fl in [("own" + s, face + s, 0) for s in ("", "_s1", "_s2")] + [("twin" + s, TW[face] + s, 1) for s in ("", "_s1", "_s2")]:
        L = load(os.path.join(R.OUT, pace, f), fl)
        if L: src.append((nm, *L))
    if not src: return None
    own = src[0]; S = [[sil(F[i], hip(k[i])) for i in range(N)] for _, F, k, _ in src]; K = len(src)
    iou = lambda a, b: (a & b).sum() / (a | b).sum()
    # step cost i -> i+1 between sources a and b; far below the stride's own median is a jump
    C = np.array([[[1 - iou(S[a][i], S[b][(i + 1) % N]) for b in range(K)] for a in range(K)] for i in range(N)]); med = np.median([C[i, a, a] for i in range(N) for a in range(K)])
    J = np.maximum(0, C - med * 1.15) ** 1.0 * 4 + C * .3; sw = .22 * (1 - np.eye(K)); bad = np.array([s[3] for s in src])   # K, N
    fl = np.array([.02 if s[0].startswith("twin") else 0 for s in src])
    best = None
    for s0 in range(K):
        D = np.full(K, 1e9); D[s0] = bad[s0, 0]; P = []
        for i in range(N):
            M = D[:, None] + J[i] + sw + (bad[:, (i + 1) % N] + fl)[None] * (i < N - 1); P.append(M.argmin(0)); D = M.min(0)
        c = D[s0]
        if best is None or c < best[0]:
            q = [s0]
            for i in range(N - 1, 0, -1): q.append(P[i][q[-1]])
            best = (c, q[:1] * 0 + [s0] + q[1:][::-1]) if False else (c, None, s0, P)
    c, _, s0, P = best; q = [s0]
    for i in range(N - 1, -1, -1): q.append(P[i][q[-1]])
    q = q[::-1][:N]; q[0] = s0
    d = os.path.join(OUT, pace, face); os.makedirs(d, exist_ok=True); ks = []
    for i, a in enumerate(q):
        F, k = src[a][1][i], src[a][2][i]; dx, dy = np.round(hip(own[2][i]) - hip(k)).astype(int)
        if dx or dy: o = Image.new("RGBA", F.size); o.paste(F, (int(dx), int(dy))); F = o
        F.save(d + "/f%02d.png" % i); ks.append(own[2][i])
    json.dump(ks, open(d + "/kps.json", "w")); m = json.load(open(os.path.join(R.OUT, pace, face, "meta.json"))); m["picked"] = [src[a][0] for a in q]; json.dump(m, open(d + "/meta.json", "w"), indent=1)
    step = [C[i, q[i], q[(i + 1) % N]] for i in range(N)]; runs = [];
    for a in q:
        if runs and runs[-1][0] == src[a][0]: runs[-1][1] += 1
        else: runs.append([src[a][0], 1])
    return "%-8s %-11s cost %.2f  worst step %.2f (median %.2f)  bad %.1f  %s" % (pace, face, c, 1 - max(step), 1 - med, sum(bad[a, i] for i, a in enumerate(q)), " ".join("%s*%d" % tuple(r) for r in runs))


if __name__ == "__main__":
    for p in sys.argv[1:] or list(R.P):
        for f in R.FACES:
            r = pick(p, f); print(r or "%s %s missing" % (p, f), flush=True)
