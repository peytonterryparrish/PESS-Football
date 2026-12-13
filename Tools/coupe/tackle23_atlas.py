"""v0.23 (switch tackle23): player_tk23, the outfield sheet player_run22 with the tackling moves (Tools/wc98/tackle23.py) in rows below. Every older
drawing, its maps and its heads are player_run22's as they are. The game takes it when it is there and the switch is on. Made in a working folder:

  export PF_W98A=<a copy of GameData/Sprites/W98A, the keepers left out>          (in every call)
  python Tools/coupe/tackle23_atlas.py pack      player_tk23.* from GameData's player_run22.* with the new rows, frames tk23_<take>_<R|L>
  python Tools/coupe/tackle23_atlas.py maps      the kit, part and look maps of the new rows (anim18_atlas.maps on them alone)
  python Tools/coupe/tackle23_atlas.py heads     heads for the new rows, from their poses (heads_pose.py)
  python Tools/coupe/player24_cloth.py player_tk23         boots, socks and shorts against the pose
  python Tools/coupe/tackle23_atlas.py ground    men lying down lowered onto the grass
  python Tools/coupe/tackle23_atlas.py check     sizes, old rows unchanged, frames without a head
  then copy player_tk23* into GameData/Sprites/W98A. When player_run22 changes, make it again (all six steps, some ten minutes).

Each figure hangs on the grass under his hips (meta.json "ground"), so a tackle, a fall and the run stand on the same spot."""
import os, sys, json, math, shutil
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
for p in (os.path.join(ROOT, "Tools", "pixellab"), os.path.join(ROOT, "Tools", "wc98"), HERE): sys.path.insert(0, p)
import build_anims as ba, anim18_atlas as a18, gk_moves_atlas as gma, tackle23 as T
GD = os.path.join(ROOT, "GameData", "Sprites", "W98A"); W = a18.W; B = os.environ.get("PF_W98A_BASE") or GD; S = ba.SCALE
assert os.path.abspath(W) != os.path.abspath(GD), "set PF_W98A to a working folder"
BASE, NAME = "player_run22", "player_tk23"; SUF = ("", "_parts", "_uv", "_looks", "_head", "_hdops")
SEED = json.load(open(os.path.join(HERE, "tackle23_pick.json"))) if os.path.exists(os.path.join(HERE, "tackle23_pick.json")) else {}   # "<take>_<foot>/<facing>": seed, or a list of seeds, one a drawing
SHADOW = SEED.pop("shadow", {})   # the same keys: drawings with a shadow drawn under him, "g" a grey one, "p" a purple one as well; "b" a ball drawn at his foot
SWAP = SEED.pop("swap", {})   # the same keys: {"0": 1} shows drawing 1 in place of drawing 0


def takes():
    for t in T.ORDER:
        for ft in T.feet(t):
            for f in T.FACES:
                pick = SEED.get("%s_%s/%s" % (t, ft, f), 0); d = [T.tdir(t, ft, f, s) for s in (pick if isinstance(pick, list) else [pick])]
                if not all(os.path.exists(x + "/meta.json") for x in d): print("missing", t, ft, f); continue
                m = json.load(open(d[0] + "/meta.json")); n = m["frames"]; d = d * n if len(d) == 1 else d; assert len(d) == n, (t, ft, f); sw = SWAP.get("%s_%s/%s" % (t, ft, f), {}); K = json.load(open(d[0] + "/kps.json"))
                yield "tk23_%s_%s" % (t, ft), f, m, [K[sw.get(str(k), k)] for k in range(n)], [os.path.join(d[k], "f%02d.png" % sw.get(str(k), k)) for k in range(n)], t


def pack():
    os.makedirs(W, exist_ok=True); js = json.load(open(os.path.join(B, BASE + ".json"))); base = np.array(Image.open(os.path.join(B, BASE + ".png")).convert("RGBA"))
    items, tk, cut, shade = [], {}, 0, 0
    for name, f, m, kps, files, t in takes():
        F = []
        how = SHADOW.get("%s/%s" % (name[5:], f))
        for p in files:
            q, c = gma.clean(p); cut += c
            if how: a = np.array(Image.open(q).convert("RGBA")); a, n = T.unball(a) if how == "b" else T.unshadow(a, "p" in how); Image.fromarray(a, "RGBA").save(q); shade += n > 0
            F.append(ba.load_png(q))
        assert all(F), (name, f); tk[name, f] = (F, m["ground"], m, t); items += [((name, f, i), r) for i, r in enumerate(F)]
    atlas, new, top, bot = a18.pack(js, base, items); frames, anims = dict(js["frames"]), dict(js["anims"])
    for (name, f), (F, (gx, gy), m, t) in tk.items():
        for i, r in enumerate(F): frames["%s/%s_f%02d" % (f, name, i)] = [r["pos"][0], r["pos"][1], 0, r["w"], r["h"], round(r["sx0"] - gx * S, 2), round(r["sy0"] - gy * S, 2)]
        a = anims.setdefault(name, {"n": len(F), "dt": .045, "loop": False, "ev": -1 if m.get("rev") else T.T[t]["ev"] - (1 if t in T.LOW else 0), "ev_dir": {}, "src": name, "dirs_ok": []}); a["dirs_ok"].append(f)
    H, Wd = atlas.shape[:2]; h0 = base.shape[0]
    J = dict(js, id="W98A/" + NAME, atlas="GameData/Sprites/W98A/%s.png" % NAME, size=[Wd, H], frames=frames, anims=anims, anim18=dict(new_rows=[top, bot], base=BASE, base_h=h0, source="Tools/wc98/tackle23.py, Tools/coupe/tackle23_atlas.py"))
    Image.fromarray(atlas, "RGBA").save(os.path.join(W, NAME + ".png"), compress_level=6); json.dump(J, open(os.path.join(W, NAME + ".json"), "w"), separators=(",", ":"))
    rects = sorted({(r["pos"][0], r["pos"][1], r["w"], r["h"]) for _, r in items}); nh = a18.kp.head_of(new, rects) & (new[..., 3] > 0)
    for s in SUF[1:]:
        a = np.array(Image.open(os.path.join(B, BASE + s + ".png")))[:h0]; b = np.zeros((H,) + a.shape[1:], a.dtype); b[:a.shape[0]] = a
        if s == "_head": b[top:][nh[top:]] = 255
        Image.fromarray(b).save(os.path.join(W, NAME + s + ".png"), compress_level=6)
    h = json.load(open(os.path.join(B, BASE + "_heads.json"))); h["role"] = NAME; json.dump(h, open(os.path.join(W, NAME + "_heads.json"), "w"), separators=(",", ":"))
    print("%d takes, %d drawings, rows %d..%d, sheet %d x %d, %d frames, %d loose islands cut, %d drawn shadows cut" % (len(tk), len(items), top, bot, Wd, H, len(frames), cut, shade))


def poses(js):
    """rect of every new drawing -> {joint: (x, y) in the drawing}"""
    out = {}
    for name, f, m, kps, files, t in takes():
        g = np.array(m["ground"]) * S
        if "%s/%s_f00" % (f, name) not in js["frames"]: continue
        for i, k in enumerate(kps):
            x, y, _, w, h, ox, oy = js["frames"]["%s/%s_f%02d" % (f, name, i)][:7]; oy -= js.get("drop23", {}).get("%s/%s_f%02d" % (f, name, i), 0); out[x, y, w, h] = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - g - np.array([ox, oy]) for p in k}
    return out


def bodies(js, top):
    """run22_atlas.bodies: where his trunk is in each drawing, neck to hips (for the shirt, its sleeves and the shorts' white)"""
    out = {}
    for (x, y, w, h), J in poses(js).items():
        sh, hp = (J["LEFT SHOULDER"] + J["RIGHT SHOULDER"]) / 2, (J["LEFT HIP"] + J["RIGHT HIP"]) / 2; ax = hp - sh; L = max(np.linalg.norm(ax), 1); ax /= L; nr = np.array([-ax[1], ax[0]])
        ws, wh = max(abs((J["LEFT SHOULDER"] - J["RIGHT SHOULDER"]) @ nr) / 2 - 1, 7.5), max(abs((J["LEFT HIP"] - J["RIGHT HIP"]) @ nr) / 2 + 4, 8.)
        yy, xx = np.mgrid[0:h, 0:w]; q = np.stack([xx - sh[0], yy - sh[1]], -1); t = q @ ax / L; out[x, y - top, w, h] = ((t > -.12) & (t < 1.15) & (abs(q @ nr) <= ws + (wh - ws) * np.clip(t, 0, 1)), t > 1.12)
    return out


def shorts_white(P, bod):
    """run22_atlas.shorts_white for a man at any angle: white marked as the number but at his hips, not on his back, is shorts"""
    from scipy.ndimage import label, distance_transform_edt, find_objects
    n = fr = 0
    for (x, y, w, h), J in bod.items():
        p = P[y:y + h, x:x + w]; q = p // 16; sh = q == 3
        if sh.sum() < 20: continue
        s0, hp = (J["LEFT SHOULDER"] + J["RIGHT SHOULDER"]) / 2, (J["LEFT HIP"] + J["RIGHT HIP"]) / 2; ax = hp - s0; L2 = max(float(ax @ ax), 1.); d = distance_transform_edt(~sh); L, c = label(q == 5, np.ones((3, 3))); hit = 0
        for i, o in enumerate(find_objects(L), 1):
            m = L == i; yy, xx = np.nonzero(m); t = ((xx.mean() - s0[0]) * ax[0] + (yy.mean() - s0[1]) * ax[1]) / L2   # 0 the shoulders, 1 the hips
            if (d[m].min() <= 1.5 and t > .72) or (d[m].min() <= 7 and m.sum() > 4 and t > .84): p[m] = 3 * 16 + p[m] % 16; hit += int(m.sum())
        n += hit; fr += hit > 0
    print("number -> shorts: %d texels in %d drawings" % (n, fr), flush=True); return P


def maps():
    import kits2 as K2, kit_parts as kp
    js = json.load(open(os.path.join(W, NAME + ".json"))); top = int(js["anim18"]["new_rows"][0]); K2.BODY = bodies(js, top); was = kp.parts; po = {(x, y - top, w, h): J for (x, y, w, h), J in poses(js).items()}
    kp.parts = lambda c, hair=None: shorts_white(was(c, hair=hair), po); lent = [BASE + s for s in (".json", "_uv.png", "_parts.png", "_looks.png") if not os.path.exists(os.path.join(W, BASE + s))]
    try:
        for f in lent: shutil.copy(os.path.join(B, f), W)
        src = open(os.path.join(HERE, "anim18_atlas.py"), encoding="utf-8").read(); ns = {"__file__": os.path.join(HERE, "anim18_atlas.py"), "__name__": "a18x"}
        exec(compile(src.replace('role = twin.rsplit("_", 1)[0]', 'role = %r' % BASE), "anim18_atlas_tk23", "exec"), ns); ns["maps"]([NAME])
    finally:
        for f in lent: os.remove(os.path.join(W, f))


def heads():
    """where his head goes, from the pose of the drawing: the tilt within 25 degrees of the pose's, the place within a few texels of the pose's face, the
    facing his body's or near it, chosen for the whole move at once (a turn costs), then tilt and place evened out"""
    import heads as HD, heads_pose as HP, generate as G
    from multiprocessing import Pool
    js, a, hm = HD.load_role(NAME); po = poses(js); br = HD.base_role(NAME); Tm = HD.base_templates(br); off = {d: HP.face_off(t) for d, t in Tm.items()}; D = HD.DIRS8; E = ("LEFT EAR", "RIGHT EAR", "LEFT EYE", "RIGHT EYE", "NOSE"); ang = lambda u: math.degrees(math.atan2(u[0], -u[1]))
    bias = {}
    for f in D: R = {p["label"]: np.array([p["x"], p["y"]]) for p in G.base("france", "player", f)[1]}; bias[f] = ang(np.mean([R[q] for q in E], 0) - R["NECK"])   # (a face seen from the side is in front of the neck: no tilt)
    print("face in front of the neck, degrees:", {k: round(v) for k, v in bias.items()}); seqs, jobs, Gs = {}, [], {}
    for k, v in js["frames"].items():
        if "/tk23_" not in k: continue
        t, i = k.rsplit("_f", 1); r = tuple(v[:2] + v[3:5]); seqs.setdefault(t, {})[int(i)] = r; f = po[r]; face = k.split("/")[0]
        c = np.mean([f[q] for q in E], 0); u = c - f["NECK"]; tr = f["NECK"] - (f["LEFT HIP"] + f["RIGHT HIP"]) / 2; lying = min(1., max(0., (abs(ang(tr)) - 25) / 45)); an = ang(u) - bias[face] * (1 - lying)
        x, y, w, h = r; m = hm[y:y + h, x:x + w]; yy, xx = np.nonzero(m); q = np.hypot(xx - c[0], yy - c[1]) < 16; cc = np.array([xx[q].mean(), yy[q].mean()]) if q.sum() > 30 else c; cc = c + np.clip(cc - c, -5, 5); Gs[r] = (cc, an, D.index(face), lying); jobs.append((r, a[y:y + h, x:x + w], m, cc, an, off))
    with Pool(HD.nproc(), initializer=HD._init, initargs=(br,)) as p: M = dict(p.imap_unordered(HP.job, jobs, chunksize=4))
    final = {}; turns = 0; far = {}
    for t, fr in sorted(seqs.items()):
        ks = [fr[i] for i in sorted(fr)]; S0 = np.array([[M[r][d]["s"] if M[r][d] else 9. for d in D] for r in ks]); S0 = np.minimum(S0 / np.maximum(S0.min(1, keepdims=True), 1e-4), 3.)
        for j, r in enumerate(ks):
            st = np.abs((np.arange(8) - Gs[r][2] + 4) % 8 - 4); S0[j] += np.where(st <= 1, .12 * st, .12 + (.9 - .55 * Gs[r][3]) * (st - 1))
        st = np.abs(np.arange(8)[:, None] - np.arange(8)[None]); st = np.minimum(st, 8 - st); Cst = np.where(st == 0, 0., .4 + .4 * st); V = S0[0].copy(); Bk = []
        for i in range(1, len(ks)): q = V[:, None] + Cst; Bk.append(q.argmin(0)); V = q.min(0) + S0[i]
        p = [int(V.argmin())]
        for b in reversed(Bk): p.append(int(b[p[-1]]))
        p = p[::-1]; turns += sum(x != y for x, y in zip(p, p[1:])); g = [M[r][D[q]] or dict(dir=D[q], ang=Gs[r][1], P=list(Gs[r][0] - HP.rot(off[D[q]], Gs[r][1])), s=9.) for r, q in zip(ks, p)]
        an = HP.med3(np.array([Gs[r][1] + ((v["ang"] - Gs[r][1] + 180) % 360 - 180) for r, v in zip(ks, g)])); dP = HP.med3(np.array([np.array(v["P"]) - (Gs[r][0] - HP.rot(off[v["dir"]], v["ang"])) for r, v in zip(ks, g)]))
        for r, v, n, e, q in zip(ks, g, an, dP, p):
            n = round(float(n) / 5) * 5; P = Gs[r][0] - HP.rot(off[v["dir"]], n) + e; final[r] = dict(dir=v["dir"], ang=float((n + 180) % 360 - 180), P=[float(P[0]), float(P[1])], s=v["s"], src="pose"); z = abs((q - Gs[r][2] + 4) % 8 - 4); far[z] = far.get(z, 0) + 1
    print(len(final), "heads from the pose,", turns, "turns in", len(seqs), "takes; steps from his body's facing:", dict(sorted(far.items())), flush=True)
    HP.write(NAME, js, a, hm, final, Tm)


def ground():
    """a man lying down lies on the grass: where his lowest texel hangs above the line his boots stand on he is brought down to it, easing in and out
    (a fall to the side was drawn round his hips and hung over his shadow). Only the place changes; done again it changes nothing"""
    p = os.path.join(W, NAME + ".json"); js = json.load(open(p)); Fr, was, drop, n = js["frames"], js.get("drop23", {}), {}, 0
    for name, want, lie in [(t + s, w, r) for s in ("_R", "_L") for t, w, r in (("tk23_fall", 7, range(3, 12)), ("tk23_fallup", 6, range(0, 5)), ("tk23_slideup", 4, range(0, 5)))]:
        for f in T.FACES:
            ks = ["%s/%s_f%02d" % (f, name, i) for i in range(js["anims"][name]["n"])]
            if ks[0] not in Fr: continue
            bt = np.array([Fr[k][6] - was.get(k, 0) + Fr[k][4] for k in ks]); d = np.zeros(len(ks)); d[list(lie)] = np.maximum(0, want - bt[list(lie)])
            if name.startswith("tk23_fall_"): d[3:] = np.median(d[3:]); d[2] = max(d[2], d[3] * .55); d[1] = max(d[1], d[3] * .2)   # (he lies at one height)
            else: d = np.maximum(d, np.convolve(np.r_[d[0], d, 0], (.25, .5, .25), "valid"))
            for k, v in zip(ks, d):
                if v >= .5: drop[k] = round(float(v), 2); n += 1
    for k in set(was) | set(drop): Fr[k][6] = round(Fr[k][6] - was.get(k, 0) + drop.get(k, 0), 2)
    js["drop23"] = drop; json.dump(js, open(p, "w"), separators=(",", ":")); print("brought down to the grass: %d drawings, %.1f px at most" % (n, max(drop.values(), default=0)))


def check():
    js = json.load(open(os.path.join(W, NAME + ".json"))); h0 = js["anim18"]["base_h"]; Wd, H = js["size"]; o = json.load(open(os.path.join(B, BASE + ".json"))); bad = [k for k, v in o["frames"].items() if js["frames"].get(k) != v]
    print("sheet", Wd, H, "| frames", len(js["frames"]), "| old frames changed:", len(bad))
    for s in SUF:
        a = np.array(Image.open(os.path.join(W, NAME + s + ".png"))); b = np.array(Image.open(os.path.join(B, BASE + s + ".png")))[:h0]; print("  %-7s" % s, a.shape[1], a.shape[0], "size ok" if a.shape[:2] == (H, Wd) else "SIZE WRONG", "| old rows:", int((a[:h0] != b).reshape(h0, -1).any(-1).sum()), "differ")
    F = json.load(open(os.path.join(W, NAME + "_heads.json")))["frames"]; print("frames without a head:", sum(k not in F for k in js["frames"])); P = json.load(open(os.path.join(B, BASE + "_heads.json")))["frames"]; print("old head entries moved:", sum(P[k][:9] != F[k][:9] for k in P))


if __name__ == "__main__":
    c = sys.argv[1] if len(sys.argv) > 1 else ""
    {"pack": pack, "maps": maps, "heads": heads, "ground": ground, "check": check}.get(c, lambda: print(__doc__))()
