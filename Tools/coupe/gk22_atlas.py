"""v0.21 (switch gkdive22): the keeper drawings made for the match camera (Tools/wc98/gk_dive22.py) packed onto twins of the
keeper sets the game ships, <role>_gk18 -> <role>_gk22: every old drawing stays where it is, the new ones go in rows below.

  python Tools/coupe/gk22_atlas.py pick                 chooses the seed of each drawing and swaps its speckled frames (pick.json)
  python Tools/coupe/gk22_atlas.py build [role ...]     the twins (png, json, _hands, _head)
  python Tools/coupe/gk22_atlas.py maps  [role ...]     kit / look maps of the new rows, his gloves and skin kept out of the kit
  then heads: GK22_HEADS below (heads.py anchors + anim18_heads.sh)

The old dives are no longer takes of a _gk22 set (their drawings stay in the atlas): a dive is one of these, truly drawn for its
side: frames <take>_fNN_dl (to the upper left of the screen: his right at the far goal, his left at the near one), _dr (to the
lower right) and plain (= _dl). "d22" in the take: sx = metres his pelvis has gone along the line at each frame, off = the frame
his feet leave the grass. Every frame is anchored on the ground point under his pelvis."""
import os, sys, json, glob
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import build_anims as ba, kit_parts as kp, gk_moves_atlas as gma, anim18_atlas as a18
W = a18.W; D22 = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_dive22"); S = ba.SCALE
ROLES = ["keeper_gkhold_a_gkdive2_moves2_gk18", "keeper_back_gkhold_a_gkdive2_moves2_gk18", "keeper_gkhold_c_gkdive2_moves2_gk18", "keeper_back_gkhold_c_gkdive2_moves2_gk18"]
# take -> (name in the game, src category, landing frame, frame his feet leave, dt, gloves that meet the ball: B both, R / L his own in a dive to his right)
TAKES = {"low2": ("gk_dive_low_90", "gk_low", 9, 4, "B"), "low1": ("gk_dive_low_91", "gk_low", 9, 4, "R"), "short": ("gk_dive_low_92", "gk_short", 9, 4, "B"),
         "mid2": ("gk_dive_high_90", "gk_mid", 11, 4, "B"), "high2": ("gk_dive_high_91", "gk_high", 12, 4, "B"), "high1": ("gk_dive_high_92", "gk_dramatic", 12, 4, "L"),
         "up_a": ("gk_getup22_a", "gk_getup", -1, -1, "B"), "up_b": ("gk_getup22_b", "gk_getup", -1, -1, "B"), "up_ball": ("gk_getball22_a", "gk_getball", -1, -1, "B")}
SIDE = {("front", "dl"): "R", ("front", "dr"): "L", ("back", "dl"): "L", ("back", "dr"): "R"}


def out_of(role): return role[:-5] + "_gk22"


def hard(im):
    """how speckled a drawing is: hard colour steps inside him per pixel (the service's 5th and 10th frames come out grainy)"""
    a = np.asarray(im.convert("RGBA")).astype(int); on = a[..., 3] > 128; n = 0
    for ax in (0, 1):
        d = np.abs(np.diff(a[..., :3], axis=ax)).sum(2); m = on[1:] & on[:-1] if ax == 0 else on[:, 1:] & on[:, :-1]; n += ((d > 190) & m).sum()
    return float(n) / max(1, on.sum())


def despeckle(path):
    """a grainy frame: the pixels unlike the 3 x 3 round them take its median"""
    from scipy.ndimage import median_filter, binary_erosion
    im = Image.open(path).convert("RGBA"); a = np.array(im); on = binary_erosion(a[..., 3] > 128)
    med = np.stack([median_filter(a[..., k], 3) for k in range(3)], -1); d = np.abs(a[..., :3].astype(int) - med).sum(2)
    a[..., :3][on & (d > 110)] = med[on & (d > 110)]; out = os.path.join(gma.TMP, "ds_%08x.png" % (abs(hash(path)) & 0xffffffff)); Image.fromarray(a, "RGBA").save(out); return out


def seeds(take, view, side):
    b = os.path.join(D22, take, "%s_%s" % (view, side)); return [d for d in [b] + sorted(glob.glob(b + "_s*")) if os.path.exists(d + "/meta.json")]


def pick():
    f = os.path.join(D22, "pick.json"); P = {}
    for t in TAKES:
        for v in ("front", "back"):
            for s in "RL":
                ds = seeds(t, v, s); key = "%s/%s_%s" % (t, v, s)
                if not ds: print("missing", key); continue
                H = np.array([[hard(Image.open("%s/f%02d.png" % (d, k))) for k in range(14)] for d in ds]); kp0 = json.load(open(ds[0] + "/kps.json"))
                assert all(json.load(open(d + "/kps.json")) == kp0 for d in ds), key   # the same poses on the same canvas, so frames can be swapped
                i = int(H.mean(1).argmin()); rev = t.startswith("up"); fr = [os.path.basename(ds[i])] * 14
                grain = (9, 4) if rev else (4, 9)
                for k in grain: fr[k] = os.path.basename(ds[int(H[:, k].argmin())])
                P[key] = dict(seed=os.path.basename(ds[i]), frames=fr, grain=list(grain)); print(key, fr[0], [fr[k] for k in grain])
    json.dump(P, open(f, "w"), indent=0)


def load(view):
    P = json.load(open(os.path.join(D22, "pick.json"))); out = {}
    for t in TAKES:
        for s in "RL":
            p = P.get("%s/%s_%s" % (t, view, s))
            if not p: continue
            d = os.path.join(D22, t, p["seed"]); m = json.load(open(d + "/meta.json")); kps = json.load(open(d + "/kps.json"))
            src = [os.path.join(D22, t, p["frames"][k], "f%02d.png" % k) for k in range(14)]
            fr = [ba.load_png(gma.clean(despeckle(f) if k in p["grain"] else f)[0]) for k, f in enumerate(src)]
            out[t, s] = dict(meta=m, kps=kps, frames=fr)
    return out


START = 2   # a job's first drawings are close to the figure it starts from, standing nearly upright: the dive begins at the loaded crouch


def hand_pts(kf, which, side):
    """the gloves' point (canvas px): a bit past the wrist joint along the forearm"""
    f = {p["label"]: np.array([p["x"], p["y"]]) * 256 for p in kf}; o = {}
    for L in ("RIGHT", "LEFT"):
        w, e = f[L + " ARM"], f[L + " ELBOW"]; v = w - e; n = np.linalg.norm(v); o[L[0]] = w + v / max(n, 1e-6) * 5.
    if which == "B": return (o["R"] + o["L"]) / 2
    return o[which if side == "R" else {"R": "L", "L": "R"}[which]]


def build(roles):
    for role in roles:
        out = out_of(role); view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"
        js = json.load(open(os.path.join(W, role + ".json"))); base = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA"))
        tk = load(view); items = [((t, s, i), dict(r)) for (t, s), v in tk.items() for i, r in enumerate(v["frames"]) if r]
        atlas, new, top, bot = a18.pack(js, base, items); pos = {k: r["pos"] for k, r in items}
        old = lambda n: n.startswith("gk_dive_")
        frames = {k: v for k, v in js["frames"].items() if not old(k.split("/")[1])}; anims = {k: v for k, v in js["anims"].items() if not old(k)}
        hp = os.path.join(W, role + "_hands.json"); hands = {k: v for k, v in json.load(open(hp)).items() if not old(k.split("/")[1])} if os.path.exists(hp) else {}
        for key in ("gkdive2_path", "gkdive2_feet", "gkdive2_xf", "gkdive2"):
            if isinstance(js.get(key), dict): js[key] = {k: v for k, v in js[key].items() if not old(k.split("/")[-1])}
        js.setdefault("gkdive2_path", {}); js.setdefault("gkdive2_feet", {})
        for t, (name, cat, land, off, hd) in TAKES.items():
            if (t, "R") not in tk or (t, "L") not in tk: print("missing", t, view); continue
            for dd in ("dl", "dr"):
                s = SIDE[view, dd]; v = tk[t, s]; gx, gy = v["meta"]["ground"]
                for i, r in enumerate(v["frames"]):
                    if not r: print("empty", t, s, i); continue
                    px, py = pos[t, s, i]; e = [px, py, 0, r["w"], r["h"], round(r["sx0"] - gx * S, 2), round(r["sy0"] - gy * S, 2)]
                    h = hand_pts(v["kps"][i], hd, s); hh = [round((h[0] - gx) * S, 2), round((h[1] - gy) * S, 2)]
                    for k in ["%s/%s_f%02d_%s" % (face, name, i, dd)] + (["%s/%s_f%02d" % (face, name, i)] if dd == "dl" else []): frames[k] = e; hands[k] = hh
            a = {"n": 14, "dt": .06, "loop": False, "ev": -1, "ev_dir": {}, "src": cat + "_90" + ("_back" if view == "back" else "")}
            m = tk[t, "R"]["meta"]
            if land > 0:
                a["ground"] = [START, land, 13]; a["d22"] = {"sx": [round(x - m["sx"][START], 3) for x in m["sx"]], "off": off - START}
                js["gkdive2_path"][name] = {"a": [[0., 0.]] * (land + 1 - START), "ext": [[0., 0.]] * 4}
            else: a["d22"] = {"sx": [round(x, 3) for x in m["sx"]], "off": 0}
            anims[name] = a
        a18.write_twin(role, out, js, atlas, new, items, frames, anims, dict(view=view, new_rows=[top, bot], source="Tools/wc98/gk_dive22.py, Tools/coupe/gk22_atlas.py"), hands)
        import gkdive2_check as chk
        p = os.path.join(W, out + ".json"); J = json.load(open(p))
        for n, A in J["anims"].items():
            if "d22" not in A: continue
            for d in "lr":
                k = "%s_f%02d_d%s" % (n, START if "ground" in A else 0, d); f = chk.foot(out, J["frames"]["%s/%s" % (face, k)])
                if f: J["gkdive2_feet"][k] = [round(f["bottom"], 2), round(f["cen"][0], 2), round(f["cen"][1], 2), int(f["stand"])] + [round(x, 2) for x in f["cx"]]
        json.dump(J, open(p, "w"), separators=(",", ":"))


def put(a, mode, f): Image.fromarray(a, mode).save(f, compress_level=9)


def glovehands(role, twin):
    """where his gloves are drawn in each new frame (the middle of the grey-white blob at the hand, else a glove's half length
    past the wrist) -> <twin>_hands.json: the point the ball is met and held with"""
    B = os.path.join(W, twin); js = json.load(open(B + ".json")); hands = json.load(open(B + "_hands.json")); A = np.asarray(Image.open(B + ".png").convert("RGBA")).astype(np.float32) / 255
    view = "back" if "back" in role else "front"; tk = load(view); face = "north" if view == "back" else "south"; mv = []
    for t, (name, cat, land, off, hd) in TAKES.items():
        for dd in ("dl", "dr"):
            s = SIDE[view, dd]
            if (t, s) not in tk: continue
            v = tk[t, s]
            for i in range(14):
                q = "%s/%s_f%02d_%s" % (face, name, i, dd); e = js["frames"].get(q)
                if not e or q not in hands: continue
                x, y, _, w, h, ox, oy = e[:7]; r = v["frames"][i]; a = A[y:y + h, x:x + w]; mx = a[..., :3].max(2); g0 = (a[..., 3] > .2) & (mx - a[..., :3].min(2) < .2) & (mx > .42); yy, xx = np.mgrid[0:h, 0:w]; o = {}
                f = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in v["kps"][i]}
                for L in ("RIGHT", "LEFT"):
                    wr, el = f[L + " ARM"], f[L + " ELBOW"]; d = (wr - el) / max(np.linalg.norm(wr - el), 1e-6); c = wr + d * 8; m = g0 & ((xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 13. ** 2)
                    o[L[0]] = np.array([xx[m].mean(), yy[m].mean()]) if m.sum() >= 14 else wr + d * 10
                lead = hd if s == "R" or hd == "B" else {"R": "L", "L": "R"}[hd]; p = (o["R"] + o["L"]) / 2 if lead == "B" else o[lead]
                n = [round(float(p[0] + ox), 2), round(float(p[1] + oy), 2)]; mv.append(np.hypot(n[0] - hands[q][0], n[1] - hands[q][1])); hands[q] = n
                if dd == "dl": hands["%s/%s_f%02d" % (face, name, i)] = n
    json.dump(hands, open(B + "_hands.json", "w"), separators=(",", ":")); print(twin, "hand points moved by %.1f on average, %.1f at most" % (np.mean(mv), np.max(mv)))


def meet(roles):
    """where a get-up's first drawing must be moved to lie exactly as each dive's last one does (the same pose, but painted a few
    texels off): the shift at which the two match best round the hips, knees, neck and face -> anims[<get-up>].d22.meet"""
    for role in roles:
        tw = out_of(role); p = os.path.join(W, tw + ".json"); js = json.load(open(p)); A = np.asarray(Image.open(os.path.join(W, tw + ".png")).convert("RGBA")).astype(np.float32) / 255; A = A.copy(); A[..., :3] *= A[..., 3:]
        view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"; tk = load(view); big = 0.
        def cv(key):
            x, y, f, w, h, ox, oy = js["frames"][key][:7]; c = np.zeros((240, 400, 4), np.float32); X, Y = int(round(200 + ox)), int(round(170 + oy)); c[Y:Y + h, X:X + w] = A[y:y + h, x:x + w]; return c
        yy, xx = np.mgrid[0:240, 0:400]
        for up in ("up_a", "up_b", "up_ball"):
            M = {}
            for dd in ("dl", "dr"):
                s = SIDE[view, dd]; U = cv("%s/%s_f00_%s" % (face, TAKES[up][0], dd))
                for t in ("low2", "low1", "short", "mid2", "high2", "high1"):
                    v = tk[t, s]; D = cv("%s/%s_f12_%s" % (face, TAKES[t][0], dd)); gx, gy = v["meta"]["ground"]; m = np.zeros((240, 400), bool)
                    for q in v["kps"][12]:
                        if q["label"] in ("LEFT HIP", "RIGHT HIP", "LEFT KNEE", "RIGHT KNEE", "NECK", "NOSE"): m |= (xx - (q["x"] * 256 - gx) * S - 200) ** 2 + (yy - (q["y"] * 256 - gy) * S - 170) ** 2 < 225
                    E = [(float(((np.roll(U, (dy, dx), (0, 1))[m] - D[m]) ** 2).sum()), dx, dy) for dy in range(-12, 13) for dx in range(-16, 17)]; _, dx, dy = min(E); M["%s_%s" % (TAKES[t][0], dd)] = [dx, dy]; big = max(big, float(np.hypot(dx, dy)))
            js["anims"][TAKES[up][0]]["d22"]["meet"] = M
        json.dump(js, open(p, "w"), separators=(",", ":")); print(tw, "get-ups moved to meet the dives, %.1f texels at most" % big, flush=True)


def maps(roles):
    """the kit and look maps (anim18_atlas.maps on the twin), then his gloves out of them: where his hands are is known from the
    pose, so whatever is grey or white within a glove's reach of a hand is glove, not shirt"""
    tw = [out_of(r) for r in roles]
    import types
    for r, t in zip(roles, tw): _maps_one(r, t)


def _maps_one(role, twin):
    # anim18_atlas.maps takes the role from the twin's name: give it the right one
    real = os.path.exists
    src = open(os.path.join(HERE, "anim18_atlas.py"), encoding="utf-8").read()
    ns = {"__file__": os.path.join(HERE, "anim18_atlas.py"), "__name__": "a18x"}
    exec(compile(src.replace('role = twin.rsplit("_", 1)[0]', 'role = %r' % role), "anim18_atlas_gk22", "exec"), ns); ns["maps"]([twin])
    B = os.path.join(W, twin); js = json.load(open(B + ".json")); view = "back" if "back" in role else "front"; tk = load(view)
    A = np.asarray(Image.open(B + ".png").convert("RGBA")).astype(np.float32) / 255; Ui = Image.open(B + "_uv.png"); U = np.array(Ui); Pi = Image.open(B + "_parts.png") if real(B + "_parts.png") else None; P = None if Pi is None else np.array(Pi)
    face = "north" if view == "back" else "south"; n = 0
    for t, (name, cat, land, off, hd) in TAKES.items():
        for dd in ("dl", "dr"):
            s = SIDE[view, dd]
            if (t, s) not in tk: continue
            v = tk[t, s]
            for i in range(14):
                e = js["frames"].get("%s/%s_f%02d_%s" % (face, name, i, dd))
                if not e: continue
                x, y, _, w, h = e[:5]; r = v["frames"][i]; a = A[y:y + h, x:x + w]; mx = a[..., :3].max(2); mn = a[..., :3].min(2); ch = mx - mn; on = a[..., 3] > .2
                yy, xx = np.mgrid[0:h, 0:w]
                near = np.zeros((h, w), bool)
                f = {p["label"]: np.array([p["x"], p["y"]]) * 256 * S - np.array([r["sx0"], r["sy0"]]) for p in v["kps"][i]}
                for L in ("RIGHT", "LEFT"):
                    wr, el = f[L + " ARM"], f[L + " ELBOW"]; d = (wr - el) / max(np.linalg.norm(wr - el), 1e-6); c = wr + d * 5; near |= (xx - c[0]) ** 2 + (yy - c[1]) ** 2 < 11.5 ** 2
                g = near & on & (ch < .22); k = (U[y:y + h, x:x + w].reshape(h, w, -1).max(-1) > 0) & g; n += int(k.sum())
                U[y:y + h, x:x + w][g] = 0
                if P is not None: P[y:y + h, x:x + w][g] = 0
    glovehands(role, twin)
    put(U, Ui.mode, B + "_uv.png")
    if P is not None: put(P, Pi.mode, B + "_parts.png")
    print(twin, "glove pixels taken out of the kit:", n, flush=True)


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""; roles = sys.argv[2:] or ROLES
    if cmd == "pick": pick()
    elif cmd == "build": build(roles)
    elif cmd == "maps": maps(roles)
    elif cmd == "meet": meet(roles)
    elif cmd == "hands": [glovehands(r, out_of(r)) for r in roles]
    else: print(__doc__)
