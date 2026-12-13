"""v0.21.2 (switch gkstand22): the keeper's moves on his feet (Tools/wc98/gk_stand22.py: set stance, shuffle, the ball at his
chest, overhead and low, the tip, the punch, the parry, the spread) in rows below the dives of the _gk22 sets.

  python Tools/coupe/gk23_atlas.py build [role ...]     <role>_gk23.* from <role>_gk22.* (png, json, _hands, _head)
  python Tools/coupe/gk23_atlas.py maps  [role ...]     kit and look maps of the new rows, gloves and skin kept out, glove points
  then heads (heads.py anchors + anim18_heads.sh on the _gk23 a sets, heads.py share for the c sets)
  python Tools/coupe/gk23_atlas.py meet                 the get-ups' table (gk22_atlas.meet) on the _gk23 sets
  python Tools/coupe/gk23_atlas.py seat                 the shorts' side stripe in the low drawings
  python Tools/coupe/gk23_atlas.py final                the _gk23 files take the _gk22 names the game loads

In the game: gks_<take> (drawn one way only) or gks_<take>l / gks_<take>r (to the upper left / lower right of the screen)."""
import os, sys, json, glob
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", "..")); sys.path.insert(0, HERE)
import build_anims as ba, gk_moves_atlas as gma, anim18_atlas as a18, gk22_atlas as g22
W = a18.W; S = ba.SCALE; SRC = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_stand22"); N = 13
ROLES = [r[:-5] + "_gk22" for r in g22.ROLES]
# take -> (contact frame, loop, dt, glove that meets the ball)
TAKES = {"set": (5, False, .05, "B"), "shuf": (-1, True, .05, "B"), "chest": (4, False, .06, "B"), "over": (5, False, .06, "B"), "low": (4, False, .06, "B"),
         "tip": (5, False, .06, "R"), "punch": (4, False, .06, "B"), "parry": (4, False, .06, "B"), "spread": (4, False, .07, "B"),
         "toss": (5, False, .06, "R"), "bowl": (5, False, .06, "R"), "punt": (5, False, .06, "B")}   # v0.21.4
if os.environ.get("PF_TAKES"): TAKES = {k: TAKES[k] for k in os.environ["PF_TAKES"].split(",")}   # only these are added (the set that is built on has the others)


def out_of(role): return role[:-5] + "_gk23"


def load(view):
    out = {}
    for t in TAKES:
        for s in "RL":
            d = os.path.join(SRC, t, "%s_%s" % (view, s))
            if not os.path.exists(d + "/meta.json"): continue
            m = json.load(open(d + "/meta.json")); kps = json.load(open(d + "/kps.json"))
            out[t, s] = dict(meta=m, kps=kps, frames=[ba.load_png(gma.clean(os.path.join(d, "f%02d.png" % k))[0]) for k in range(N)])
    return out


def entries(tk, view):
    """(take, side, name in the game)"""
    for t in TAKES:
        two = (t, "L") in tk
        for dd in (("dl", "dr") if two else ("dl",)): yield t, (g22.SIDE[view, dd] if two else "R"), "gks_%s%s" % (t, dd[1] if two else "")


def build(roles):
    for role in roles:
        out = out_of(role); view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"
        js = json.load(open(os.path.join(W, role + ".json"))); base = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA")); tk = load(view)
        items = [((t, s, i), dict(r)) for (t, s), v in tk.items() for i, r in enumerate(v["frames"]) if r]
        atlas, new, top, bot = a18.pack(js, base, items); pos = {k: r["pos"] for k, r in items}; frames = dict(js["frames"]); anims = dict(js["anims"]); hands = json.load(open(os.path.join(W, role + "_hands.json")))
        for t, s, name in entries(tk, view):
            ev, loop, dt, hd = TAKES[t]; v = tk[t, s]; gx, gy = v["meta"]["ground"]
            for i, r in enumerate(v["frames"]):
                if not r: print("empty", t, s, i); continue
                px, py = pos[t, s, i]; frames["%s/%s_f%02d" % (face, name, i)] = [px, py, 0, r["w"], r["h"], round(r["sx0"] - gx * S, 2), round(r["sy0"] - gy * S, 2)]
                h = g22.hand_pts(v["kps"][i], hd, s); hands["%s/%s_f%02d" % (face, name, i)] = [round((h[0] - gx) * S, 2), round((h[1] - gy) * S, 2)]
            anims[name] = {"n": N, "dt": dt, "loop": loop, "ev": ev, "ev_dir": {}, "src": "gks_" + t + ("_back" if view == "back" else "")}
        a18.write_twin(role, out, js, atlas, new, items, frames, anims, dict(view=view, new_rows=[top, bot], source="Tools/wc98/gk_stand22.py, Tools/coupe/gk23_atlas.py"), hands)


def glovehands(role, twin, U=None, P=None):
    """his gloves: their middle into _hands.json (where the ball sits), and their pixels out of the kit maps"""
    B = os.path.join(W, twin); js = json.load(open(B + ".json")); hands = json.load(open(B + "_hands.json")); A = np.asarray(Image.open(B + ".png").convert("RGBA")).astype(np.float32) / 255
    view = "back" if "back" in role else "front"; tk = load(view); face = "north" if view == "back" else "south"; n = 0; mv = []
    for t, s, name in entries(tk, view):
        hd = TAKES[t][3]; v = tk[t, s]
        for i in range(N):
            q = "%s/%s_f%02d" % (face, name, i); e = js["frames"].get(q)
            if not e: continue
            x, y, _, w, h, ox, oy = e[:7]; r = v["frames"][i]; a = A[y:y + h, x:x + w]; mx = a[..., :3].max(2); ch = mx - a[..., :3].min(2); on = a[..., 3] > .2; g0 = on & (ch < .2) & (mx > .42); yy, xx = np.mgrid[0:h, 0:w]; o = {}; near = np.zeros((h, w), bool)
            f = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in v["kps"][i]}
            for L in ("RIGHT", "LEFT"):
                wr, el = f[L + " ARM"], f[L + " ELBOW"]; d = (wr - el) / max(np.linalg.norm(wr - el), 1e-6); c = wr + d * 8; m = g0 & ((xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 13. ** 2)
                o[L[0]] = np.array([xx[m].mean(), yy[m].mean()]) if m.sum() >= 14 else wr + d * 10; c = wr + d * 5; near |= (xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 11.5 ** 2
            lead = hd if s == "R" or hd == "B" else {"R": "L", "L": "R"}[hd]; p = (o["R"] + o["L"]) / 2 if lead == "B" or (t in ("toss", "bowl") and i == 0) else o[lead]
            if t == "punt" and 2 <= i <= 5:   # out of his hands after drawing 2, on his boot at drawing 5
                if i == 2: drop = p + np.array([ox, oy])
                else: q5 = {a["label"]: a for a in v["kps"][5]}["RIGHT LEG"]; e5 = js["frames"]["%s/%s_f05" % (face, name)]; r5 = v["frames"][5]; boot = np.array([q5["x"], q5["y"]]) * 256 * S - np.array([r5["sx0"], r5["sy0"]]) + np.array(e5[5:7]) + np.array([-9. if view == "front" else 9., 0]); k = (i - 2) / 3; p = drop + (boot - drop) * np.array([k, k * k]) - np.array([ox, oy])
            nw = [round(float(p[0] + ox), 2), round(float(p[1] + oy), 2)]; mv.append(np.hypot(nw[0] - hands[q][0], nw[1] - hands[q][1])); hands[q] = nw
            g = near & on & (ch < .22)
            if U is not None: n += int(((U[y:y + h, x:x + w].reshape(h, w, -1).max(-1) > 0) & g).sum()); U[y:y + h, x:x + w][g] = 0
            if P is not None: P[y:y + h, x:x + w][g] = 0
    json.dump(hands, open(B + "_hands.json", "w"), separators=(",", ":")); print(twin, "hand points moved %.1f on average, %.1f at most; %d glove pixels out of the kit" % (np.mean(mv), np.max(mv), n), flush=True)


def maps(roles):
    for role in roles:
        tw = out_of(role); src = open(os.path.join(HERE, "anim18_atlas.py"), encoding="utf-8").read(); ns = {"__file__": os.path.join(HERE, "anim18_atlas.py"), "__name__": "a18x"}
        exec(compile(src.replace('role = twin.rsplit("_", 1)[0]', 'role = %r' % role), "anim18_atlas_gk23", "exec"), ns); ns["maps"]([tw])
        B = os.path.join(W, tw); Ui = Image.open(B + "_uv.png"); U = np.array(Ui); Pi = Image.open(B + "_parts.png") if os.path.exists(B + "_parts.png") else None; P = None if Pi is None else np.array(Pi)
        glovehands(role, tw, U, P); g22.put(U, Ui.mode, B + "_uv.png")
        if P is not None: g22.put(P, Pi.mode, B + "_parts.png")


def seat(roles):
    """the cloth map of the shorts: in a few low drawings it wraps the side stripe over the whole seat (he flashed in the trim colour).
    Such a drawing takes the way round him of the nearest good drawing of the same take: how far across the belt -> where round the body"""
    import collections
    for role in roles:
        B = os.path.join(W, role); js = json.load(open(B + ".json")); P = np.array(Image.open(B + "_parts.png")); Ui = Image.open(B + "_uv.png"); U = np.array(Ui); tk = collections.defaultdict(dict); done = {}
        for k, e in js["frames"].items():
            if "_f" not in k or not k.rsplit("_f", 1)[1][:2].isdigit(): continue
            t, i = k.rsplit("_f", 1); i, _, sd = i.partition("_"); x, y, _, w, h = e[:5]; m = (P[y:y + h, x:x + w] // 16 == 3) & (U[y:y + h, x:x + w, 2] > 0)
            if m.sum() < 60: continue
            u = U[y:y + h, x:x + w, 0][m].astype(int); tk[t, sd][int(i)] = (x, y, w, h, m, max((abs(u - 192) <= 5).mean(), (abs(u - 64) <= 5).mean()))
        def across(d):
            x, y, w, h, m, _ = d; yy, xx = np.nonzero(m); v = U[y:y + h, x:x + w, 1][m].astype(float); G = np.c_[xx, yy, np.ones(len(xx))]; g = np.linalg.lstsq(G, v, rcond=None)[0][:2]; g /= max(np.hypot(*g), 1e-6)
            s = xx * g[1] - yy * g[0]; s = s if g[1] >= 0 else -s; r = np.round(xx * g[0] + yy * g[1]).astype(int); t = np.zeros(len(s))   # along the belt, row by row
            for q in np.unique(r): k = abs(r - q) <= 1; lo, hi = s[k].min(), s[k].max(); t[r == q] = (s[r == q] - lo) / max(hi - lo, 1)
            return t
        for (t, sd), fr in tk.items():
            good = [i for i in fr if fr[i][5] < .33]
            for i in sorted(fr):
                d = fr[i]
                if d[5] < .4 or not good or d[:4] in done: continue
                g = min(good, key=lambda q: abs(q - i)); done[d[:4]] = 1
                if abs(g - i) > 4: continue
                c = fr[g]; tg = across(c); ug = U[c[1]:c[1] + c[3], c[0]:c[0] + c[2], 0][c[4]] / 256 * 2 * np.pi; bins = [np.exp(1j * ug[(tg >= b / 14) & (tg <= (b + 1) / 14)]).sum() for b in range(14)]
                ph = np.unwrap([np.angle(b) for b in bins]); u = np.interp(across(d), (np.arange(14) + .5) / 14, ph) % (2 * np.pi) / (2 * np.pi) * 256
                R = U[d[1]:d[1] + d[3], d[0]:d[0] + d[2], 0]; R[d[4]] = np.clip(np.round(u), 0, 255).astype(np.uint8); print("  ", role, t, i, sd, "stripe over %.0f%% of the shorts, way round taken from drawing %d" % (d[5] * 100, g))
        g22.put(U, Ui.mode, B + "_uv.png")


def final():
    """the finished _gk23 sets become the _gk22 ones (their rows are the same, with the new ones below)"""
    for role in ROLES:
        tw = out_of(role)
        for f in glob.glob(os.path.join(W, tw + "*")):
            to = f.replace("_gk23", "_gk22")
            if f.endswith(".json"): open(to, "w").write(open(f).read().replace("_gk23", "_gk22")); os.remove(f)
            else: os.replace(f, to)
        print(tw, "->", role)


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""; roles = sys.argv[2:] or ROLES
    if cmd == "build": build(roles)
    elif cmd == "maps": maps(roles)
    elif cmd == "meet":
        g22.out_of = lambda r: r[:-5] + "_gk23"; g22.meet(g22.ROLES)
    elif cmd == "final": final()
    elif cmd == "seat": seat(roles)
    else: print(__doc__)
