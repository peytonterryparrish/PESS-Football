"""Leave out single bad drawings instead of whole takes. PixelLab draws in chunks and the drawing at a chunk border (4/5, 9/10)
is sometimes frayed or a cross-fade of two poses; the drawing before it simply stays on screen longer, so the move keeps its speed.
  python Tools/wc98/trim.py france   -> ArtWork/wc98/trim_<nation>.json {"cat/NN": {"skip": [...], "ok": bool}}   (run after qa.py)"""
import os, sys, json, numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from concurrent.futures import ProcessPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); W = os.path.abspath(os.path.join(HERE, "..", "..", "ArtWork", "wc98"))
def fades(d, n):
    """per drawing: pixels in colours that the clean drawings of this take never use (cross-fades)"""
    A = [np.array(Image.open(d + "/f%02d.png" % k).convert("RGBA")).astype(int) for k in range(n)]; out = []
    P = [np.unique(a[a[..., 3] > 100][:, :3] // 6, axis=0) * 6 + 3 for a in A]
    for k in range(n):
        ref = cKDTree(np.concatenate([P[j] for j in range(n) if abs(j - k) > 0 and j not in (4, 5, 9, 10, 3, 8)])); a = A[k]; m = a[..., 3] > 100
        x = np.zeros(m.shape, bool); x[m] = ref.query(a[m][:, :3])[0] > 11; out.append(int(nd.binary_opening(x, np.ones((2, 2))).sum()))
    return out
def one(args):
    key, bad, d = args; m = json.load(open(d + "/meta.json")); n = m["frames"]; f = fades(d, n); skip = set(); ok = True
    for name, fr in bad.items():
        fr = [k for k in fr if not (name in ("noshoe", "missing") and k < 2)]       # the first drawings lag behind the skeleton, they are fine
        if name in ("ball", "edge") or len(fr) > 2: ok = False
        skip |= set(fr)
    edge = (4, 5, 9, 10) if "getup" not in m["cat"] else (3, 4, 8, 9)             # chunk borders (the get-up is drawn backwards)
    for k in edge if not m["loop"] else ():
        near = np.median([f[j] for j in range(max(0, k - 2), min(n, k + 3)) if j != k])
        if f[k] > 40 and f[k] > 1.6 * near + 12 and k - 1 not in skip and k + 1 not in skip: skip.add(k)
    skip |= {"cross/15": {1}, "cross/16": {10}}.get(key, set())                   # seen by eye
    if len(skip) > 3 or any(k + 1 in skip and k + 2 in skip for k in skip): ok = False
    if m["cat"] == "throw_in": skip.add(0)                                         # blurred hands on the way up
    return key, dict(skip=sorted(skip), ok=ok, fade=max(f))
if __name__ == "__main__":
    nat = sys.argv[1]; q = json.load(open(W + "/qa_%s.json" % nat))
    with ProcessPoolExecutor(14) as ex: r = dict(ex.map(one, [(k, v["bad"], "%s/takes/%s/%s" % (W, nat, k)) for k, v in q.items()], chunksize=8))
    json.dump(r, open(W + "/trim_%s.json" % nat, "w")); import collections
    print(len(r), "takes; with a drawing left out:", sum(bool(v["skip"]) for v in r.values()), "by position:", sorted(collections.Counter(k for v in r.values() for k in v["skip"]).items())); print("rejected:", {k: q[k]["bad"] for k, v in r.items() if not v["ok"]})
