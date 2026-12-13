"""v0.21.3 (switches run22, shot22, stopgo22): the new runs, shots and the steps between standing and running (Tools/wc98/run22.py,
shot22.py) in rows below the outfield set the game loads; every older drawing and its maps stay where they are.

  python Tools/coupe/run22_atlas.py build     W98A/player_run22.* from player_drib18.*
  python Tools/coupe/run22_atlas.py maps      its kit and look maps (anim18_atlas.maps on the new rows)
  then python -I Tools/coupe/heads.py anchors player_run22; bash Tools/coupe/anim18_heads.sh player_run22; at the end: run22_atlas.py numbers

In the game: jog22, run22, sprint22 (24 drawings a cycle, 0 = the right foot lands), shot22_power / _place / _snap (13, strike on 5),
go22, stop22 (13). Each figure is anchored on the grass right under his hips, worked out from his pose, so a run, a strike and a stop
stand on the same spot and nothing jumps between them."""
import os, sys, json
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
for p in (os.path.join(ROOT, "Tools", "pixellab"), os.path.join(ROOT, "Tools", "wc98"), HERE): sys.path.insert(0, p)
import build_anims as ba, anim18_atlas as a18, gk_moves_atlas as gma
import run22 as R, shot22 as T
from poses import project
from c1_motion import world
import generate as G
W = a18.W; S = ba.SCALE; ROLE, OUT = "player_drib18", "player_run22"
SETS = {**{p + "22": (os.path.join(os.path.dirname(R.OUT), "run22_pick", p), R.N, True, R.P[p]["dt"], -1) for p in R.P},
        **{"shot22_" + t: (os.path.join(T.OUT, t), T.N, False, .05, 5) for t in ("power", "place", "snap", "pass", "long", "volley", "head")}, "shot22_trap": (os.path.join(T.OUT, "trap"), T.N, False, .05, 3),
        **{t + "22": (os.path.join(T.OUT, t), T.N, False, .05, -1) for t in ("go", "stop")}}


def poses(name): return R.frames(name[:-2]) if name[:-2] in R.P else T.frames(name.replace("shot22_", "").replace("22", ""))


def ground(kps, fr, face):
    """canvas px of the grass under his hips: the same point in every drawing of a take (its figure is never moved along)"""
    f0 = world(G.REST["player"]); _, rest = G.base("france", "player", face); L = {p["label"]: p for p in rest}
    P0 = {k: project(v, face) for k, v in f0.items()}; mid = lambda D, a: np.array([(D["LEFT " + a][i] + D["RIGHT " + a][i]) / 2 for i in (0, 1)])
    s = (L["LEFT LEG"]["y"] + L["RIGHT LEG"]["y"] - L["LEFT HIP"]["y"] - L["RIGHT HIP"]["y"]) / 2 / (mid(P0, "LEG")[1] - mid(P0, "HIP")[1]) * 256
    o = np.array(project((0., 0., 0.), face)); g = []
    for k, p in zip(kps, fr):
        J = world(p); K = {q["label"]: (q["x"] * 256, q["y"] * 256) for q in k}
        g.append(mid(K, "HIP") - (mid({a: project(v, face) for a, v in J.items()}, "HIP") - o) * s)
    g = np.array(g); assert g.std(0).max() < 1.5, (face, g.std(0)); return g.mean(0)


def build():
    js = json.load(open(os.path.join(W, ROLE + ".json"))); base = np.array(Image.open(os.path.join(W, ROLE + ".png")).convert("RGBA")); items, tk = [], {}
    for name, (d0, n, loop, dt, ev) in SETS.items():
        fr = poses(name)
        for f in R.FACES:
            d = os.path.join(d0, f)
            if not os.path.exists(d + "/meta.json"): print("missing", name, f); continue
            kps = json.load(open(d + "/kps.json")); F = [ba.load_png(gma.clean(os.path.join(d, "f%02d.png" % k))[0]) for k in range(n)]; tk[name, f] = (F, ground(kps, fr, f)); items += [((name, f, i), r) for i, r in enumerate(F) if r]
    atlas, new, top, bot = a18.pack(js, base, items); frames, anims = dict(js["frames"]), dict(js["anims"])
    for name, (d0, n, loop, dt, ev) in SETS.items():
        fs = [f for f in R.FACES if (name, f) in tk]
        for f in fs:
            F, (gx, gy) = tk[name, f]
            for i, r in enumerate(F): frames["%s/%s_f%02d" % (f, name, i)] = [r["pos"][0], r["pos"][1], 0, r["w"], r["h"], round(r["sx0"] - gx * S, 2), round(r["sy0"] - gy * S, 2)]
        anims[name] = {"n": n, "dt": dt, "loop": loop, "ev": ev, "ev_dir": {}, "src": name, "dirs_ok": fs}
    a18.write_twin(ROLE, OUT, js, atlas, new, items, frames, anims, dict(new_rows=[top, bot], source="Tools/wc98/run22.py, shot22.py, Tools/coupe/run22_atlas.py"))


def shorts_white(P, rects):
    """the white at the top of his shorts, marked as the number (it is the same white, below the shirt's hem): it is shorts"""
    from scipy.ndimage import label, distance_transform_edt, find_objects
    n = fr = 0
    for x, y, w, h in rects:
        p = P[y:y + h, x:x + w]; q = p // 16; sh = q == 3
        if sh.sum() < 20: continue
        top = np.percentile(np.nonzero(sh)[0], 10); low = np.percentile(np.nonzero(q == 1)[0], 60) if (q == 1).any() else 0; d = distance_transform_edt(~sh); L, c = label(q == 5, np.ones((3, 3))); hit = 0
        for i, o in enumerate(find_objects(L), 1):
            m = L == i; my = np.nonzero(m)[0].mean()
            if (d[m].min() <= 1.5 and my >= top - 4) or (d[m].min() <= 7 and m.sum() > 4 and my >= max(top - 11, low)): p[m] = 3 * 16 + p[m] % 16; hit += int(m.sum())
        n += hit; fr += hit > 0
    print("number -> shorts: %d texels in %d drawings" % (n, fr), flush=True); return P


def bodies(js, top):
    """rect of every new drawing (in the cut of the new rows) -> where his trunk is, neck to hips"""
    out = {}
    for name, (d0, n, *_) in SETS.items():
        fr = poses(name)
        for f in R.FACES:
            d = os.path.join(d0, f)
            if not os.path.exists(d + "/meta.json"): continue
            kps = json.load(open(d + "/kps.json")); g = ground(kps, fr, f)
            for i in range(n):
                x, y, _, w, h, ox, oy = js["frames"]["%s/%s_f%02d" % (f, name, i)][:7]; J = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - g * S - np.array([ox, oy]) for p in kps[i]}
                sh, hp = (J["LEFT SHOULDER"] + J["RIGHT SHOULDER"]) / 2, (J["LEFT HIP"] + J["RIGHT HIP"]) / 2; ax = hp - sh; L = max(np.linalg.norm(ax), 1); ax /= L; nr = np.array([-ax[1], ax[0]])
                ws, wh = max(abs((J["LEFT SHOULDER"] - J["RIGHT SHOULDER"]) @ nr) / 2 - 1, 7.5), max(abs((J["LEFT HIP"] - J["RIGHT HIP"]) @ nr) / 2 + 4, 8.)
                yy, xx = np.mgrid[0:h, 0:w]; q = np.stack([xx - sh[0], yy - sh[1]], -1); t = q @ ax / L; out[x, y - top, w, h] = ((t > -.12) & (t < 1.15) & (abs(q @ nr) <= ws + (wh - ws) * np.clip(t, 0, 1)), t > 1.12)
    return out


def maps():
    import kits2 as K2, kit_parts as kp
    js = json.load(open(os.path.join(W, OUT + ".json"))); top = int(js["anim18"]["new_rows"][0]); K2.BODY = bodies(js, top); was = kp.parts
    kp.parts = lambda c, hair=None: shorts_white(was(c, hair=hair), list(K2.BODY))
    src = open(os.path.join(HERE, "anim18_atlas.py"), encoding="utf-8").read(); ns = {"__file__": os.path.join(HERE, "anim18_atlas.py"), "__name__": "a18x"}
    exec(compile(src.replace('role = twin.rsplit("_", 1)[0]', 'role = %r' % ROLE), "anim18_atlas_run22", "exec"), ns); ns["maps"]([OUT])


def numbers():
    """v0.21.5: a man facing up and to the left was the other way's drawing mirrored, so the number on his back read backwards. Each of
    those drawings gets a copy in new rows with the number turned round in it: mirrored in the game it then reads right. Last step, after the heads"""
    from scipy.ndimage import distance_transform_edt, label, binary_dilation
    Image.MAX_IMAGE_PIXELS = None; pj = os.path.join(W, OUT + ".json"); js = json.load(open(pj)); P = {s: np.array(Image.open(os.path.join(W, OUT + s + ".png"))) for s in ("", "_parts", "_uv", "_looks", "_head", "_hdops")}
    assert "numbers" not in js["anim18"], "done already"; H, Wd = P[""].shape[:2]; assert all(a.shape[:2] == (H, Wd) for a in P.values()); done, x, y, row, put = {}, 0, H, 0, []
    for k, e in js["frames"].items():
        if not k.startswith("north-west/") or not e[2] or "/header" in k: continue
        r = (e[0], e[1], e[3], e[4])
        if r not in done:
            X, Y, w, h = map(int, r); q = P["_parts"][Y:Y + h, X:X + w] // 16; al = P[""][Y:Y + h, X:X + w, 3] > 0; N = (q == 5) & al; sh = (q == 1) & al; done[r] = None
            if sh.sum() < 60 or N.sum() < 8: continue
            L, c = label(binary_dilation(N, np.ones((3, 3)), iterations=2)); ys = np.nonzero(sh)[0]; lo = np.percentile(ys, 92)   # the number on his back: the biggest piece that is not down on the shorts
            best = max(range(1, c + 1), key=lambda i: ((L == i) & N).sum() * (np.nonzero((L == i) & N)[0].mean() < lo)); N &= L == best
            yy, xx = np.nonzero(N); lum = P[""][Y:Y + h, X:X + w, :3].min(-1).astype(int); box = np.zeros_like(N); box[max(yy.min() - 3, 0):yy.max() + 4, max(xx.min() - 4, 0):xx.max() + 5] = 1
            shirt = np.isin(q, (1, 2, 5)) & al; base = np.median(lum[sh & box]) if (sh & box).any() else 0; Lw, c = label((lum > base + 45) & box & shirt, np.ones((3, 3))); N = np.isin(Lw, [i for i in range(1, c + 1) if ((Lw == i) & N).any()])
            yy, xx = np.nonzero(N); wd, ht = np.ptp(xx) + 1, np.ptp(yy) + 1
            if not (7 <= wd <= 20 and 10 <= ht <= 24) or yy.min() < np.percentile(ys, 2) + 1 or (q[N] == 2).mean() > .25 or (q[N] == 5).mean() < .2: continue   # (half behind an arm: left as it is)
            rows = np.unique(yy); cx = np.array([(xx[yy == r_].min() + xx[yy == r_].max()) / 2 for r_ in rows]); m, b = np.polyfit(rows, cx, 1) if len(rows) > 4 else (0, cx.mean())
            if abs(m) < .22: m, b = 0., (xx.min() + xx.max()) / 2
            src = np.stack(np.mgrid[0:h, 0:w]); lit = box & (lum > base + 18) & np.isin(q, (1, 5)); patch = binary_dilation(N, np.ones((3, 3))) | lit; near = distance_transform_edt(~(sh & ~patch & (lum <= base + 18)), return_distances=False, return_indices=True); src[:, patch & shirt] = near[:, patch & shirt]
            gy, gx = np.nonzero(shirt & box | patch & shirt); c0 = m * gy + b; sx = np.rint(2 * c0 - gx).astype(int); sy = gy; ok = (sx >= 0) & (sx < w) & (sy >= 0) & (sy < h); gy, gx, sx, sy = gy[ok], gx[ok], sx[ok], sy[ok]; ok = N[sy, sx]
            src[0, gy[ok], gx[ok]] = sy[ok]; src[1, gy[ok], gx[ok]] = sx[ok]
            if x + w + 1 > Wd: x, y, row = 0, y + row + 1, 0
            done[r] = (x, y); put.append((X, Y, w, h, x, y, src)); x += w + 1; row = max(row, h)
        if done[r]: e[0], e[1] = done[r]
    H2 = -(-(y + row + 1) // 64) * 64
    for s, a in P.items():
        b = np.zeros((H2,) + a.shape[1:], a.dtype); b[:H] = a
        for X, Y, w, h, nx, ny, src in put: b[ny:ny + h, nx:nx + w] = a[Y:Y + h, X:X + w][src[0], src[1]]
        Image.fromarray(b).save(os.path.join(W, OUT + s + ".png"), optimize=False, compress_level=6)
    js["size"] = [Wd, H2]; js["anim18"]["numbers"] = [H, H2]; json.dump(js, open(pj, "w"), separators=(",", ":")); print("numbers turned round in %d drawings, sheet %d x %d" % (len(put), Wd, H2))


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "build": build()
    elif cmd == "maps": maps()
    elif cmd == "numbers": numbers()
    elif cmd == "ground":
        for name in SETS:
            for f in R.FACES:
                d = os.path.join(SETS[name][0], f)
                if os.path.exists(d + "/meta.json"): print(name, f, ground(json.load(open(d + "/kps.json")), poses(name), f).round(1), a18.feet_anchor(json.load(open(d + "/kps.json"))[0]))
    else: print(__doc__)
