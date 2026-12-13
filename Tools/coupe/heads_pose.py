"""v0.22.0: where the keeper's head goes in the drawings that have their pose (the dives, the get-ups, the saves on his feet,
the throws). heads.py finds a head by its looks alone; half hidden between his arms it was found upside down in some drawings of a
dive and turned over from one to the next. Here the tilt is the pose's (neck to face) within 25 degrees, the place within a few
texels of the pose's face, and the facing is chosen for the whole move at once (a turn costs), then both are evened out.

  python Tools/coupe/heads_pose.py <a role> [its c twin]     writes their _heads.json and _hdops.png   (PF_W98A: a working copy)"""
import os, sys, json, math
import numpy as np
from PIL import Image
from multiprocessing import Pool
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import heads as HD
W = HD.W98A; S3 = np.ones((3, 3), bool)


def face_off(t):
    """the template's face middle from its neck point, upright"""
    a = t["rgba"]; m = (a[..., 3] > 128) & HD.is_skin(a); ys, xs = np.nonzero(m); return np.array([xs.mean() - t["P"][0], ys.mean() - t["P"][1]])


def rot(v, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg)); return np.array([v[0] * c - v[1] * s, v[0] * s + v[1] * c])


def job(j):
    rk, crop, hm, c, a, off = j; out = {}
    for d in HD.DIRS8:
        best = None
        for da in range(-25, 26, 5):
            r = HD._refine((rk, crop, hm, d, a + da, c - rot(off[d], a + da), 6, 0))[1]
            if r:
                r["s"] = r["s"] * (1 + .006 * abs(da)) ; best = r if best is None or r["s"] < best["s"] else best
        out[d] = best
    return rk, out


def med3(v):
    v = np.asarray(v, float); o = v.copy()
    for i in range(1, len(v) - 1): o[i] = np.median(v[i - 1:i + 2], 0)
    return o


def run(role, twins):
    import gk24_cloth as C
    js, a, hm = HD.load_role(role); po = C.poses(role, js); br = HD.base_role(role); T = HD.base_templates(br); off = {d: face_off(t) for d, t in T.items()}; seqs = {}
    for k, v in js["frames"].items():
        r = tuple(v[:2] + v[3:5])
        if r not in po or "_f" not in k: continue
        t, i = k.rsplit("_f", 1); i, _, sd = i.partition("_")
        if t.split("/")[1].startswith(("gk_dive", "gk_get")) and not sd: continue   # (the unnamed side is the left one)
        seqs.setdefault((t, sd), {})[int(i)] = r
    jobs = []; G = {}
    for r, f in po.items():
        x, y, w, h = r; c = np.mean([f[q] for q in ("LEFT EAR", "RIGHT EAR", "LEFT EYE", "RIGHT EYE", "NOSE")], 0); u = c - f["NECK"]; an = math.degrees(math.atan2(u[0], -u[1])); m = hm[y:y + h, x:x + w]
        # the drawn face: the head mask's middle near the pose's
        yy, xx = np.nonzero(m); q = np.hypot(xx - c[0], yy - c[1]) < 16; cc = np.array([xx[q].mean(), yy[q].mean()]) if q.sum() > 30 else c; cc = c + np.clip(cc - c, -5, 5)
        G[r] = (cc, an); jobs.append((r, a[y:y + h, x:x + w], m, cc, an, off))
    with Pool(HD.nproc(), initializer=HD._init, initargs=(br,)) as p: M = dict(p.imap_unordered(job, jobs, chunksize=4))
    D = HD.DIRS8; final = {}; turns = 0; hide = "south" if "back" in role else "north"
    for (t, sd), fr in sorted(seqs.items()):
        ks = [fr[i] for i in sorted(fr)]; S = np.array([[M[r][d]["s"] if M[r][d] else 9. for d in D] for r in ks]); S = S / np.maximum(S.min(1, keepdims=True), 1e-4); S = np.minimum(S, 3.); S = S + np.array([(9. if d.startswith(hide) else .25 if d in ("east", "west") else 0.) for d in D])[None]   # (from the front never the back of his head, from behind never his face)
        st = np.abs(np.arange(8)[:, None] - np.arange(8)[None]); st = np.minimum(st, 8 - st); Cst = np.where(st == 0, 0., .5 + .5 * st); V = S[0].copy(); B = []
        for i in range(1, len(ks)): q = V[:, None] + Cst; B.append(q.argmin(0)); V = q.min(0) + S[i]
        p = [int(V.argmin())]
        for b in reversed(B): p.append(int(b[p[-1]]))
        p = p[::-1]; turns += sum(x != y for x, y in zip(p, p[1:])); g = [M[r][D[q]] or dict(dir=D[q], ang=G[r][1], P=list(G[r][0] - rot(off[D[q]], G[r][1])), s=9.) for r, q in zip(ks, p)]
        an = med3(np.array([G[r][1] + ((v["ang"] - G[r][1] + 180) % 360 - 180) for r, v in zip(ks, g)])); dP = med3(np.array([np.array(v["P"]) - (G[r][0] - rot(off[v["dir"]], v["ang"])) for r, v in zip(ks, g)]))
        for r, v, n, e in zip(ks, g, an, dP):
            n = round(float(n) / 5) * 5; P = G[r][0] - rot(off[v["dir"]], n) + e; final[r] = dict(dir=v["dir"], ang=float((n + 180) % 360 - 180), P=[float(P[0]), float(P[1])], s=v["s"], src="pose")
    print(role, len(final), "heads from the pose,", turns, "turns in", len(seqs), "moves", flush=True)
    for tw in [role] + twins: write(tw, js if tw == role else json.load(open(os.path.join(W, tw + ".json"))), a, hm, final, T)
    return final


def write(role, js, a, hm, final, T):
    from scipy.ndimage import binary_dilation
    H = json.load(open(os.path.join(W, role + "_heads.json"))); ops = np.array(Image.open(os.path.join(W, role + "_hdops.png"))); F = H["frames"]; rk = lambda v: tuple(v[:2] + v[3:5]); ent = {}
    for k, v in js["frames"].items():
        if k in F: ent[rk(v)] = list(F[k])
    for r, v in final.items():
        x, y, w, h = r; crop, m = a[y:y + h, x:x + w], hm[y:y + h, x:x + w]; o = HD.erase_ops(crop, m, v, T[v["dir"]]); fl = HD.head_flags(crop, m, o, v, T[v["dir"]]); o, _ = HD.plug_holes(crop, o, v, fl, HD.head_scale(role)); op, dx, dy = o; k = op > 0
        sub = ops[y:y + h, x:x + w]; sub[:] = 0; sub[..., 0][k] = op[k]; sub[..., 1][k] = (dx[k].astype(int) + 128).astype(np.uint8); sub[..., 2][k] = (dy[k].astype(int) + 128).astype(np.uint8); sub[..., 3][k] = 255
        g = binary_dilation(k, S3) if k.any() else k; ys, xs = np.nonzero(g); b = (int(xs.min()), int(ys.min()), int(xs.max() - xs.min()) + 1, int(ys.max() - ys.min()) + 1) if len(xs) else (0, 0, 0, 0)
        ent[r] = [HD.DIRS8.index(v["dir"]), int(round(v["ang"])), round(v["P"][0] + .5, 2), round(v["P"][1] + .5, 2), fl] + list(b) + [0, 0]
    X = Y = sh = 0   # the overlay's boxes are packed afresh
    for r, e in sorted(ent.items(), key=lambda t: -t[1][8]):
        if not e[7]: continue
        if X + e[7] + 1 > HD.ORIG_W: X = 0; Y += sh + 1; sh = 0
        e[9], e[10] = X, Y; X += e[7] + 1; sh = max(sh, e[8])
    H["orig"] = [HD.ORIG_W, 1 << int(math.ceil(math.log2(max(2, Y + sh + 1))))]; H["frames"] = {k: ent[rk(v)] for k, v in js["frames"].items() if rk(v) in ent}
    Image.fromarray(ops, "RGBA").save(os.path.join(W, role + "_hdops.png"), optimize=True); json.dump(H, open(os.path.join(W, role + "_heads.json"), "w"), separators=(",", ":")); print(role, len(H["frames"]), "of", len(js["frames"]), "frames with a head; overlay", H["orig"], flush=True)


if __name__ == "__main__": run(sys.argv[1], sys.argv[2:])
