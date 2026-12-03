"""Quality test for World Cup 98 takes. Every drawing is compared with the skeleton it was drawn from.
  missing  a limb, the head or the trunk is not there (share of the skeleton with no figure under it)
  ghost    the shins have lost their sock colour (washed-out legs)
  ragged   the outline is frayed or full of pinholes (a drawing that fell apart)
  noshoe   a foot has no dark shoe on it
  ball     light grey/white pixels around a foot, or a loose light blob (loose blobs are erased and reported)
  stray    a detached coloured piece bigger than 40 px
  edge     the figure touches the canvas border
  pop      the figure suddenly changes size between two frames
  python Tools/wc98/qa.py france [--root=dir]   -> ArtWork/wc98/qa_<nation>.json"""
import os, sys, json, glob
import numpy as np
from PIL import Image
from scipy import ndimage as nd
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
BONES = [("LEFT SHOULDER", "RIGHT SHOULDER"), ("NECK", "NOSE"), ("LEFT HIP", "RIGHT HIP"), ("LEFT SHOULDER", "LEFT HIP"), ("RIGHT SHOULDER", "RIGHT HIP"),
         ("LEFT SHOULDER", "LEFT ELBOW"), ("LEFT ELBOW", "LEFT ARM"), ("RIGHT SHOULDER", "RIGHT ELBOW"), ("RIGHT ELBOW", "RIGHT ARM"),
         ("LEFT HIP", "LEFT KNEE"), ("LEFT KNEE", "LEFT LEG"), ("RIGHT HIP", "RIGHT KNEE"), ("RIGHT KNEE", "RIGHT LEG")]
EIGHT = np.ones((3, 3))

def frame(im, kps, role):
    """(cleaned image, loose blobs erased, measurements)"""
    a = np.array(im.convert("RGBA")).astype(int); H, W = a.shape[:2]; m = a[..., 3] > 100; notes = {}
    lab, n = nd.label(m, EIGHT); sizes = nd.sum(m, lab, range(1, n + 1)) if n else []
    erased = stray = 0
    if n > 1:
        big = int(np.argmax(sizes)) + 1
        for c in range(1, n + 1):
            if c == big: continue
            q = lab == c; s = int(sizes[c - 1]); px = a[q][:, :3]; sat = (px.max(1) - px.min(1)).mean()
            if s <= 25 or (sat < 60 and s < 700): a[q] = 0; erased += s > 25
            elif s > 40: stray += s
        m = a[..., 3] > 100
    K = {k["label"]: (k["x"] * W, k["y"] * H) for k in kps}; D = nd.distance_transform_edt(~m); cov = []
    for p, q in BONES:
        P = np.linspace(K[p], K[q], 9).round().astype(int); P[:, 0] = P[:, 0].clip(0, W - 1); P[:, 1] = P[:, 1].clip(0, H - 1)
        cov.append((D[P[:, 1], P[:, 0]] <= 4).mean())
    yy, xx = np.mgrid[:H, :W]; rgb = a[..., :3]; sat = rgb.max(2) - rgb.min(2); lum = rgb.mean(2); ball = 0; ghost = 1.0
    for s in ("LEFT ", "RIGHT "):
        ax, ay = K[s + "LEG"]; kx, ky = K[s + "KNEE"]; near = np.hypot(xx - ax, yy - ay) < 30
        t = np.clip(((xx - kx) * (ax - kx) + (yy - ky) * (ay - ky)) / max(1, (ax - kx) ** 2 + (ay - ky) ** 2), 0, 1)
        shin = np.hypot(xx - kx - t * (ax - kx), yy - ky - t * (ay - ky)); body = np.zeros((H, W), bool)
        for j in ("LEFT HIP", "RIGHT HIP", "LEFT KNEE", "RIGHT KNEE", "LEFT ARM", "RIGHT ARM"): body |= np.hypot(xx - K[j][0], yy - K[j][1]) < (30 if "HIP" in j else 20)
        ball = max(ball, int((m & near & ~body & (shin > 5) & (sat < 45) & (lum > 130)).sum()))
    for s in ("LEFT ", "RIGHT "):
        ax, ay = K[s + "LEG"]; kx, ky = K[s + "KNEE"]; L2 = (ax - kx) ** 2 + (ay - ky) ** 2
        if L2 >= 400:
            t = ((xx - kx) * (ax - kx) + (yy - ky) * (ay - ky)) / L2; w = np.hypot(xx - kx - t * (ax - kx), yy - ky - t * (ay - ky)); z = m & (w < 4) & (t > .25) & (t < .75) & (lum > 85)
            if z.sum() > 20: ghost = min(ghost, float((sat[z] > 60).mean()))
    rag = float((m & ~nd.binary_opening(m, EIGHT)).sum() / max(1, m.sum())); hl, hn = nd.label(nd.binary_fill_holes(m) & ~m)
    holes = int((np.asarray(nd.sum(hl > 0, hl, range(1, hn + 1))) < 30).sum()) if hn else 0
    shoe = min(int((m & (lum < 75) & (np.hypot(xx - K[s + "LEG"][0], yy - K[s + "LEG"][1]) < 15)).sum()) for s in ("LEFT ", "RIGHT "))
    yx = np.where(m); edge = bool(len(yx[0])) and (yx[0].min() == 0 or yx[1].min() == 0 or yx[0].max() == H - 1 or yx[1].max() == W - 1)
    return Image.fromarray(a.astype(np.uint8)), dict(cov=float(np.mean(cov)), worst=float(np.sort(cov)[:3].mean()), ball=ball, ghost=ghost, rag=rag, holes=holes, shoe=shoe, stray=stray, erased=int(erased), edge=bool(edge), area=int(m.sum()))

def take(d, fix=True):
    m = json.load(open(d + "/meta.json")); kps = json.load(open(d + "/kps.json")); fs = []
    for k in range(m["frames"]):
        f = d + "/f%02d.png" % k; im, r = frame(Image.open(f), kps[k], m["role"]); fs.append(r)
        if fix and r["erased"]: im.save(f)
    A = [r["area"] for r in fs]; bad = {}
    def flag(n, test):
        x = [k for k, r in enumerate(fs) if test(r)]
        if x: bad[n] = x
    flag("missing", lambda r: r["cov"] < .88); flag("ghost", lambda r: r["ghost"] < .35); flag("ball", lambda r: r["ball"] > 34)
    flag("stray", lambda r: r["stray"] > 0); flag("ragged", lambda r: r["rag"] > .012 or r["holes"] > 5); flag("noshoe", lambda r: r["shoe"] < 10); flag("edge", lambda r: r["edge"])
    med = np.median(A); flag("pop", lambda r: r["area"] < .48 * med or r["area"] > 1.6 * med)
    return dict(bad=bad, erased=sum(r["erased"] for r in fs), cov=min(r["cov"] for r in fs), ball=max(r["ball"] for r in fs), ghost=min(r["ghost"] for r in fs))

if __name__ == "__main__":
    nation = sys.argv[1]; root = next((a[7:] for a in sys.argv if a.startswith("--root=")), os.path.join(ROOT, "ArtWork", "wc98", "takes", nation)); out = {}
    from concurrent.futures import ProcessPoolExecutor
    ds = [d for d in sorted(glob.glob(os.path.join(root, "*", "[0-9][0-9]"))) if os.path.exists(d + "/meta.json")]; fix = "--root" not in " ".join(sys.argv)
    with ProcessPoolExecutor(14) as ex:
        for d, r in zip(ds, ex.map(take, ds, [fix] * len(ds), chunksize=8)): out["/".join(d.replace("\\", "/").split("/")[-2:])] = r
    if "--root" not in " ".join(sys.argv): json.dump(out, open(os.path.join(ROOT, "ArtWork", "wc98", "qa_%s.json" % nation), "w"), indent=0)
    b = {k: v for k, v in out.items() if v["bad"]}; print(len(out), "takes,", len(b), "flagged")
    for k, v in (b if "--root" not in " ".join(sys.argv) else out).items(): print(k, v["bad"], "erased", v["erased"], "cov %.2f ball %d ghost %.2f" % (v["cov"], v["ball"], v["ghost"]))
