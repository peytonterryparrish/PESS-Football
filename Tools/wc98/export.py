"""Engine-ready export of the takes the owner marked Best (ArtWork/wc98/approved_<nation>.json).
  python Tools/wc98/export.py france   -> ArtWork/wc98/approved/<nation>/<cat>/<NN>/<facing>/fNN.png + ArtWork/wc98/approved/<nation>/approved.json
Each facing is either drawn (its own PixelLab drawing, tested by qa.py/faces_qa.py, bad single drawings left out) or "mirror_of" another
facing (a left-right flip, used only where the move has no footedness) or "borrowed_from" the nearest good facing (its "dir" points at
that facing's frames) when every drawing of that direction failed the test, so every player take has all 8 directions; "missing" lists those. Keeper takes are drawn facing the viewer; their flips are offered as extra
takes of the opposite dive ("flip": true), since a flipped dive to his left reads as a dive to his right.
Frames: 256 x 256, man about 128 px tall, France kit. "anchor" is the point between the feet in frame 0 (pixels). "hold" is how many
frame-times each drawing stays on screen (seconds = hold * dt). "contact" is the drawing where the foot, head or hands strike hardest
(estimated from the skeleton). "kit_maps" maps each France kit colour to every other nation's colour (from the matched base sprites)."""
import os, sys, json, shutil
import numpy as np
from PIL import Image, ImageOps
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import moves as mv
ROOT = mv.ROOT; W = os.path.join(ROOT, "ArtWork", "wc98")
ASYM = {"short_pass", "pass", "long_pass", "cross", "shoot", "volley", "first_touch", "dribble", "slide_tackle", "stand_tackle", "shoot_hop",
        "dribble_close", "gkick_kick"}   # round 5 (2026-12-04): the close-control dribble and the goal kick are right-footed
FLIP = {"east": "west", "north-east": "north-west", "south-east": "south-west", "west": "east", "north-west": "north-east", "south-west": "south-east"}
ANG = {"east": 0, "north-east": 45, "north": 90, "north-west": 135, "west": 180, "south-west": 225, "south": 270, "south-east": 315}
STRIKE = {"header": "NOSE", "throw_in": "RIGHT ARM", "chest": "NECK"}
def frames(d, skip, m):
    """(images, holds) with the skipped drawings left out and their screen time given to a neighbour"""
    F, h, carry = [], [], 0.0
    for k in range(m["frames"]):
        t = m["hold"][k] if m["hold"] else 1.0
        if k in skip and h: h[-1] += t
        elif k in skip: carry += t
        else: h.append(round(t + carry, 3)); carry = 0.0; F.append(k)
    return F, h
def contact(kps, keep, cat):
    j = STRIKE.get(cat, "RIGHT LEG"); P = np.array([[(p["x"], p["y"]) for p in f if p["label"] == j][0] for f in kps]) * 256
    v = np.r_[0, np.hypot(*np.diff(P, axis=0).T)]; k = int(v.argmax()); return min(range(len(keep)), key=lambda i: abs(keep[i] - k))
def anchor(kps):
    f = {p["label"]: (p["x"] * 256, p["y"] * 256) for p in kps[0]}
    return [round((f["LEFT HIP"][0] + f["RIGHT HIP"][0]) / 2), round(max(f["LEFT LEG"][1], f["RIGHT LEG"][1]))]
def skin(p):
    """skin and hair colours (orange-brown hues) are never part of the kit map"""
    import colorsys; r, g, b = (int(x) / 255 for x in p); h, l, sat = colorsys.rgb_to_hls(r, g, b); return 12 / 360 <= h <= 45 / 360 and max(r, g, b) - min(r, g, b) > .1 and l < .8
def skins(px):
    """skin() for an array of pixels"""
    p = px / 255.0; mx, mn = p.max(1), p.min(1); r, g, b = p.T; c = np.maximum(mx - mn, 1e-6)
    h = np.where(mx == r, ((g - b) / c) % 6, np.where(mx == g, (b - r) / c + 2, (r - g) / c + 4)) * 60
    return (h >= 12) & (h <= 45) & (mx - mn > .1) & ((mx + mn) / 2 < .8)
def kit_maps(src="france"):
    """per nation: {France colour hex: nation colour hex}, read pixel by pixel from the two base figures (the same man in two kits)"""
    out = {}; B = os.path.join(W, "base"); nations = sorted(os.listdir(os.path.join(ROOT, "ArtSource", "WC98", "nations")))
    import base as bs
    for role in ("player", "keeper"):
        a = np.array(Image.open(os.path.join(B, src, role, "t.png")).convert("RGBA"))
        for n in nations:
            if n == src or not os.path.isdir(os.path.join(ROOT, "ArtSource", "WC98", "nations", n)): continue
            b = np.array(bs.small(n, role).convert("RGBA")); m = (a[..., 3] > 0) & (b[..., 3] > 0); pairs = {}
            for p, q in zip(a[m][:, :3], b[m][:, :3]):
                if not skin(p): pairs.setdefault(tuple(p), []).append(tuple(q))
            mp = {}
            for p, qs in pairs.items():
                u, c = np.unique(np.array(qs), axis=0, return_counts=True); q = u[c.argmax()]
                if c.max() >= 3 and np.abs(np.array(q, int) - np.array(p, int)).sum() > 60: mp["%02x%02x%02x" % p] = "%02x%02x%02x" % tuple(q)
            out.setdefault(n, {})[role] = mp
    return out
def recolour(im, mp, near=40):
    """a France frame in another nation's kit: each pixel takes the map of its nearest France kit colour (if one is within reach)"""
    a = np.array(im.convert("RGBA")).astype(int); K = np.array([[int(k[i:i + 2], 16) for i in (0, 2, 4)] for k in mp]); V = np.array([[int(v[i:i + 2], 16) for i in (0, 2, 4)] for v in mp.values()])
    if not len(K): return im
    m = a[..., 3] > 0; px = a[m][:, :3]; d = np.abs(px[:, None] - K[None]).sum(2); j = d.argmin(1); ok = (d[np.arange(len(j)), j] <= near) & ~skins(px)
    px[ok] = np.clip(px[ok] + (V[j[ok]] - K[j[ok]]), 0, 255); a[m, :3] = px; return Image.fromarray(a.astype(np.uint8))
def main(nat):
    ap = json.load(open(os.path.join(W, "approved_%s.json" % nat))); tr = json.load(open(os.path.join(W, "trim_%s.json" % nat)))
    fp = os.path.join(W, "faces_%s.json" % nat); ft = json.load(open(fp)) if os.path.exists(fp) else {}
    dst = os.path.join(W, "approved", nat)
    if os.path.isdir(dst): shutil.rmtree(dst)
    out = []; missing = []
    for cat, nums in sorted(ap.items()):
        role, label, _fn, _w, _o, lp, dt = mv.CATS[cat]
        for n in nums:
            src = os.path.join(W, "takes", nat, cat, n); m = json.load(open(src + "/meta.json")); native = m["facing"]
            drawn = {native: (src, tr["%s/%s" % (cat, n)]["skip"])}
            for f in ("east", "west", "north", "south", "north-east", "north-west", "south-east", "south-west"):
                k = "%s/%s/%s" % (cat, n, f)
                if not os.path.exists(os.path.join(src, f, "meta.json")): continue
                if k in ft and ft[k]["ok"]: drawn[f] = (os.path.join(src, f), ft[k]["skip"])
                elif k in ft: missing.append(k + " (failed the test)")
            facings = {}
            for f, (d, skip) in drawn.items():
                mm = json.load(open(d + "/meta.json")); kps = json.load(open(d + "/kps.json")); keep, hold = frames(d, set(skip), mm)
                o = os.path.join(dst, cat, n, f); os.makedirs(o)
                for i, k in enumerate(keep): shutil.copy(os.path.join(d, "f%02d.png" % k), os.path.join(o, "f%02d.png" % i))
                facings[f] = dict(dir="%s/%s/%s" % (cat, n, f), frames=len(keep), hold=hold, contact=None if lp or cat.startswith("gk_") or cat in ("idle", "stance", "celebrate") else contact(kps, keep, cat), anchor=anchor(kps))
            eight = role == "player" or cat in getattr(mv, "GAITS_K", ()) or cat.startswith("gkick_")   # keeper walk/run and the goal kick: all 8 facings like a player's gait
            if eight and cat not in ASYM:
                for f, g in FLIP.items():
                    if g in facings and f not in facings:
                        o = os.path.join(dst, cat, n, f); os.makedirs(o); s = facings[g]
                        for i in range(s["frames"]): ImageOps.mirror(Image.open(os.path.join(dst, cat, n, g, "f%02d.png" % i))).save(os.path.join(o, "f%02d.png" % i))
                        facings[f] = dict(s, dir="%s/%s/%s" % (cat, n, f), mirror_of=g, anchor=[256 - s["anchor"][0], s["anchor"][1]])
            if eight:
                for f in ("east", "west", "north", "south", "north-east", "north-west", "south-east", "south-west"):
                    k = "%s/%s/%s" % (cat, n, f)
                    if f not in facings and k + " (failed the test)" not in missing: missing.append(k)
                have = dict(facings)                                            # a direction with no good drawing borrows the nearest one that has
                for f in ANG:
                    if f in have: continue
                    g = min(have, key=lambda h: (min(abs(ANG[h] - ANG[f]), 360 - abs(ANG[h] - ANG[f])), "mirror_of" in have[h]))
                    facings[f] = dict(have[g], borrowed_from=g)
            out.append(dict(id="%s_%s" % (cat, n), cat=cat, label=label, role=role, loop=lp, dt=dt, facings=facings))
            if role == "keeper" and not eight:                                  # the flipped dive, offered as a take of the other side
                other = cat[:-5] + "_right" if cat.endswith("_left") else cat[:-6] + "_left" if cat.endswith("_right") else cat
                g, s = native, facings[native]; f = FLIP.get(g, g); o = os.path.join(dst, cat, n + "_flip", f); os.makedirs(o)
                for i in range(s["frames"]): ImageOps.mirror(Image.open(os.path.join(dst, cat, n, g, "f%02d.png" % i))).save(os.path.join(o, "f%02d.png" % i))
                out.append(dict(id="%s_%s_flip" % (cat, n), cat=other, label=mv.CATS.get(other, mv.CATS[cat])[1], role=role, loop=lp, dt=dt, flip=True, flip_of="%s_%s" % (cat, n),
                                facings={f: dict(s, dir="%s/%s_flip/%s" % (cat, n, f), anchor=[256 - s["anchor"][0], s["anchor"][1]])}))
    man = dict(nation=nat, canvas=256, man_px=128, note=__doc__, takes=out, missing=missing, kit_maps=kit_maps(nat))
    json.dump(man, open(os.path.join(dst, "approved.json"), "w"), indent=1)
    print(len(out), "takes,", sum(len(t["facings"]) for t in out), "facings;", len(missing), "missing", missing[:20])
if __name__ == "__main__": main(sys.argv[1])
