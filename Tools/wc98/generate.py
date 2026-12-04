"""Draw World Cup 98 takes with PixelLab (one 15-frame job each, 256 canvas, 128 px man).
  python Tools/wc98/generate.py france [category ...] [--only=0,1] [--dry=out_dir] [--seed=0] [--todo=list.json]
Output: ArtWork/wc98/takes/<nation>/<category>/<NN>/f00.png... + meta.json. Finished takes are kept, never paid for twice."""
import os, sys, json, concurrent.futures as cf
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import moves as mv
from base import ROOT, DESC, OUT as BASE
import plclient as pl, c1_motion3 as m3
from PIL import Image, ImageDraw
C = 256; M = 14
def smooth(frames, n):
    """n frames spread so no joint jumps far between two of them (big jumps come back as broken drawings), plus how long
    each one should stay on screen (1 = normal) so the move still plays at its own speed"""
    import numpy as np
    from c1_motion import world
    J = np.array([[c for j in sorted(w) for c in w[j]] for w in map(world, frames)]).reshape(len(frames), -1, 3)
    v = np.sqrt(((J[1:] - J[:-1]) ** 2).sum(2)).max(1); w = v ** .75 + .12
    t = np.concatenate([[0], np.cumsum(w)]); u = np.interp(np.linspace(0, t[-1], n), t, np.arange(len(frames))); out = []
    for x in u:
        i = min(len(frames) - 2, int(x)); a, b, q = frames[i], frames[i + 1], x - i
        f = {k: a.get(k, m3.NEUTRAL.get(k, 0)) * (1 - q) + b.get(k, m3.NEUTRAL.get(k, 0)) * q for k in set(a) | set(b)}
        f["free"] = 1 if a.get("free") and b.get("free") else round(f.get("free", 0)); out.append(f)
    return out, [float(x) for x in np.append(np.diff(u), 1.0)]
def base(nation, role, d):
    f = os.path.join(BASE, nation, role, d); im = Image.open(f + ".png").convert("RGBA")
    if not os.path.exists(f + "_kps.json"): json.dump(pl.estimate_skeleton(im)["keypoints"], open(f + "_kps.json", "w"))
    return im, json.load(open(f + "_kps.json"))
REST = {"player": dict(r_el=14, l_el=14, r_shabd=6, l_shabd=6), "keeper": dict(r_shabd=14, l_shabd=14, r_el=22, l_el=22, r_abd=5, l_abd=5)}
def place(nation, role, frames, d):
    """slide the start figure (never scale it) so every joint of every frame keeps a margin inside the canvas"""
    im, rest = base(nation, role, d)
    for shrink in range(14):
        M = 14 if shrink < 7 else 9
        first, kps, _ = m3.to_kps(rest, REST[role], frames, d)
        P = [first] + kps; xs = [k["x"] * C for f in P for k in f]; ys = [k["y"] * C for f in P for k in f]
        lo, hi = min(xs) - M, max(xs) + M; top, bot = min(ys) - M - 6, max(ys) + M
        if hi - lo <= C and bot - top <= C: break
        frames = [dict(p, side=p.get("side", 0) * .8, fwd=p.get("fwd", 0) * .8, air=p.get("air", 0) * .88) for p in frames]
    else: raise ValueError("does not fit: %d x %d" % (hi - lo, bot - top))
    dx = int(round(C / 2 - (lo + hi) / 2)); dy = int(round(min(C - bot - 4, 200)))            # stand low in the canvas
    sh = lambda F: [dict(k, x=k["x"] + dx / C, y=k["y"] + dy / C) for k in F]
    st = Image.new("RGBA", (C, C), (0, 0, 0, 0)); st.paste(im, (dx, dy)); return st, sh(first), [sh(f) for f in kps], [dx, dy]
def remake(cat, opts):
    """the sideways landing after going over the bar came back broken, so remakes land on the feet"""
    if cat in ("gk_tip_over", "gk_fly_over") and opts.get("end") == "side":
        opts = dict(opts, end="land"); return mv.CATS[cat][2](opts), mv.CATS[cat][3](opts), opts
def one(nation, cat, i, seed=0, face=None):
    """face: draw the same take facing another way, into <take>/<face>/ (the take's own facing stays in <take>/)"""
    role, label, fn, w, o, lp, dt = mv.CATS[cat]; d = os.path.join(ROOT, "ArtWork", "wc98", "takes", nation, cat, "%02d" % i)
    if face and face != mv.facing(cat): d = os.path.join(d, face)
    else: face = None
    if os.path.exists(d + "/meta.json"): return cat, i, "kept"
    frames, words, opts, far = mv.takes(cat)[i]
    if seed and remake(cat, opts): frames, words, opts = remake(cat, opts)
    words = mv.clean_words(words)
    if seed and role == "keeper" and (face or mv.facing(cat)).startswith("south"): words = "seen from the front, " + words[:740] + ", chest and face turned towards the viewer the whole time, his back is never seen"
    face = face or mv.facing(cat); hold = None
    if hasattr(mv, "face_words"): words = mv.face_words(cat, face, words)      # round 5: which side of him the viewer sees
    if seed and face.startswith("north") and role == "player":       # some first drawings facing away turned round to show the face
        words = "seen from behind, his back and the number 10 toward the viewer the whole time, his face is never seen, " + words[:760]
    if not lp: frames, hold = smooth(frames, 14); frames = frames + [dict(frames[-1])]   # the 15th drawing often breaks: it repeats the pose and is dropped
    st, first, kps, off = place(nation, role, frames, face)
    ims, _ = pl.pose_frames(st, first, kps, DESC[nation][role], words[:900], face, seed=1998 + i * 31 + seed * 977, tag="wc98_%s_%s_%02d%s" % (nation, cat, i, "_" + face if face != mv.facing(cat) else ""))
    ims = [pl.lone(im, 25) for im in ims][:len(kps)]
    if not lp: ims, kps = ims[:14], kps[:14]
    if cat in mv.REVERSED: ims = ims[::-1]; kps = kps[::-1]; hold = hold[::-1]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(cat=cat, role=role, label=label, take=i, frames=len(ims), loop=lp, dt=dt, hold=hold, facing=face, words=words, opts=opts, nearest=far, offset=off, seed=seed), open(d + "/meta.json", "w"), indent=1)
    return cat, i, len(ims)
B = [("LEFT SHOULDER", "RIGHT SHOULDER"), ("LEFT HIP", "RIGHT HIP"), ("LEFT SHOULDER", "LEFT HIP"), ("RIGHT SHOULDER", "RIGHT HIP"), ("LEFT SHOULDER", "LEFT ELBOW"), ("LEFT ELBOW", "LEFT ARM"),
     ("RIGHT SHOULDER", "RIGHT ELBOW"), ("RIGHT ELBOW", "RIGHT ARM"), ("LEFT HIP", "LEFT KNEE"), ("LEFT KNEE", "LEFT LEG"), ("RIGHT HIP", "RIGHT KNEE"), ("RIGHT KNEE", "RIGHT LEG")]
def stick(kps, z):
    r = Image.new("RGB", (z * len(kps), z), (40, 40, 40)); dr = ImageDraw.Draw(r)
    for f, k in enumerate(kps):
        q = {p["label"]: p for p in k}; dr.rectangle((f * z, 0, f * z + z - 1, z - 1), outline=(80, 80, 80))
        for a, b in B: dr.line((f * z + q[a]["x"] * z, q[a]["y"] * z, f * z + q[b]["x"] * z, q[b]["y"] * z), fill=(255, 80, 80) if "RIGHT" in a and "RIGHT" in b else (80, 150, 255) if "LEFT" in a and "LEFT" in b else (220, 220, 220), width=2)
        n = q["NOSE"]; dr.ellipse((f * z + n["x"] * z - 3, n["y"] * z - 3, f * z + n["x"] * z + 3, n["y"] * z + 3), outline=(255, 255, 0))
    return r
if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv if a.startswith("--") and "=" in a)
    nation, cats = av[0], av[1:] or list(mv.CATS); todo = json.load(open(op["todo"])) if "todo" in op else None; only = [int(x) for x in op["only"].split(",")] if "only" in op else list(range(mv.N))
    if "dry" in op:
        for c in cats:
            rows = [stick(place(nation, mv.CATS[c][0], mv.takes(c)[i][0] if mv.CATS[c][5] else smooth(mv.takes(c)[i][0], 14)[0], mv.facing(c))[2], 96) for i in only]
            o = Image.new("RGB", (max(r.width for r in rows), 96 * len(rows)));
            for j, r in enumerate(rows): o.paste(r, (0, 96 * j))
            o.save(os.path.join(op["dry"], c + ".png"))
        sys.exit()
    for r in {(mv.CATS[c][0], mv.facing(c)) for c in cats}: base(nation, *r)
    for c in cats: [mv.clean_words(t[1]) for t in mv.takes(c)]          # every prompt is checked before anything is paid for
    if "faces" in op:                                                   # {"cat/NN": ["north", ...]}: other facings of chosen takes
        fj = json.load(open(op["faces"])); jobs = [(nation, k.split("/")[0], int(k.split("/")[1]), int(op.get("seed", 0)), f) for k, fs in fj.items() for f in fs]
        for r in {(mv.CATS[j[1]][0], j[4]) for j in jobs}: base(nation, *r)
    else: jobs = [(nation, c, i, int(op.get("seed", 0))) for i in only for c in cats if todo is None or "%s/%02d" % (c, i) in todo]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "18"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
