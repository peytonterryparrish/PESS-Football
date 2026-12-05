"""v0.17 gkdive2 (behind -pfgkdive2, owner approval pending): the keeper's dives drawn lying along his goal line.

Owner (approval board, 2026-12-05) on the dives and the draw-time tilt (-pfgkside=tilt): "just need to be redrawn to fit
this angles". The broadcast camera shows the goal line as a 40.6-degree slope (1 m along it = (-40, -34) sprite texels), so
a flight drawn flat to the side slid up (or down) that slope and read as a fall back into the net (gkreel.md).

Every approved dive (gk_dive_high, gk_dive_low) and the get-ups that follow them (gk_getup) is drawn again here, for both
sets (keeper = front, keeper_back = from behind) and both directions on screen. The two directions are different drawings:
the goal line climbs to the upper left, so a dive to screen-left (as approved) lifts his head 20 to 30 degrees, while a
dive to screen-right (the approved drawing mirrored) has to lay his head about 55 degrees down toward the camera; a mirror
of one is not the other.

How each frame is redrawn (from the owner's own 256 px pixel-art drawings, ArtWork/wc98/approved/france, not the atlas):
  1. The drawing as it is shown for the dive (the atlas flip), mirrored once more for the screen-right dive.
  2. Its body axis (principal axis of the figure) and how long it is (axis ratio). A take's lying angle is the median axis
     of its flattest frames; the turn that lays that angle on the goal line is the take's turn for that direction.
  3. Each frame gets that turn times its weight: 0 standing (the set, the push-off), 1 lying (axis within 30 degrees of
     flat), smooth between (the rising frames); the weights rise to the last lying frame and fall after it (a take that
     ends getting up, the get-ups). So the flat frames all turn alike (no frame-to-frame wobble) and the standing frames
     are the approved ones. A rising frame already steeper than the line is only brought toward it.
  4. The turn is done RotSprite-style on the 256 px drawing (Scale2x three times = 8x, then each output pixel takes the
     8x pixel under its centre), so every pixel is one of the drawing's own colours, the 1 px outline stays closed and
     there are no rotation jaggies; lone pixels are dropped and pinholes filled with their neighbours' colour.
  5. The pivot is chosen per side so the ball meets his gloves at the save: a dive to screen-right turns about his
     leading hand (it stays where the approved drawing has it, the body trails behind it up the line); a dive to
     screen-left turns about the trailing end, his feet (turning about the hand there swung the glove off the ball).
     A get-up turns about his middle. Then the same premultiplied Lanczos 0.75 as build_anims.py, so it matches the atlas.
     (First tries, kept for the notes: turning about the take's anchor put the height of a flying frame into sideways
     travel; turning about his middle and moving it onto the line took the gloves off the ball on the screen-right dives;
     the leading hand on both sides was best on the right and worst on the left.)

  python -I Tools/coupe/gkdive2.py [--only take,take] [--sheet out_dir]

Writes GameData/Sprites/W98A/<role>_gkdive2.{png,json}: the approved atlas (rows 0-1023 byte-identical) with the new
drawings below it (8192 x 2048), every approved frame unchanged, and for every frame of the redrawn takes two more:
"<dir>/<take>_fNN_dl" (dive to screen-left) and "_dr" (to screen-right), drawn as they are (no engine mirror). Then the
head mask and the kits2 maps (_head, _uv, _parts) for the new atlas: the approved region copied from the approved maps,
the new region classified by Tools/coupe/kits2.py.
"""
import json, math, os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_anims as ba

ROOT = ba.ROOT
SRC = ba.SRC
W98 = ba.OUT
SLOPE = 40.6                    # the goal line on screen, degrees above the horizontal (gkreel.md)
TARGET = -SLOPE                 # as a body axis: a line through the upper left and the lower right (y up)
FAMS = ("gk_dive_high", "gk_dive_low", "gk_getup")
PAD = 128                       # the canvas reaches 128 source px past the 256 px drawing on every side (a multiple of 4)


# ------------------------------------------------------------------------------------------------ RotSprite
def scale2x(ix):
    """Scale2x (EPX) on an index image"""
    p = np.pad(ix, 1, mode="edge")
    B, D, E, F, H = p[:-2, 1:-1], p[1:-1, :-2], p[1:-1, 1:-1], p[1:-1, 2:], p[2:, 1:-1]
    c = (B != H) & (D != F)
    e0 = np.where(c & (D == B), D, E); e1 = np.where(c & (B == F), F, E)
    e2 = np.where(c & (D == H), D, E); e3 = np.where(c & (H == F), F, E)
    out = np.empty((ix.shape[0] * 2, ix.shape[1] * 2), ix.dtype)
    out[0::2, 0::2] = e0; out[0::2, 1::2] = e1; out[1::2, 0::2] = e2; out[1::2, 1::2] = e3
    return out


def rotsprite(img, cx, cy, deg, tx=0., ty=0.):
    """img: HxWx4 uint8 with binary alpha; turned by deg (counter-clockwise on screen) about (cx, cy) in pixel units, then
    moved by (tx, ty). Returns an image on a canvas PAD px larger on every side (the same coordinates shifted by PAD)."""
    H, W = img.shape[:2]
    op = img[..., 3] > 0
    cols, inv = np.unique(img.reshape(-1, 4), axis=0, return_inverse=True)
    ix = inv.reshape(H, W).astype(np.int32)
    tr = np.flatnonzero(cols[:, 3] == 0)
    t0 = int(tr[0]) if len(tr) else -1
    if t0 >= 0: ix[~op] = t0
    big = ix
    for _ in range(3): big = scale2x(big)
    CH, CW = H + 2 * PAD, W + 2 * PAD
    yy, xx = np.mgrid[0:CH, 0:CW].astype(np.float64)
    dx = xx + .5 - PAD - cx - tx; dy = yy + .5 - PAD - cy - ty
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    sx = cx + dx * c - dy * s; sy = cy + dx * s + dy * c        # inverse of the on-screen counter-clockwise turn
    bx = np.floor(sx * 8).astype(np.int64); by = np.floor(sy * 8).astype(np.int64)
    ok = (bx >= 0) & (by >= 0) & (bx < W * 8) & (by < H * 8)
    out = np.zeros((CH, CW, 4), np.uint8)
    k = big[by[ok], bx[ok]]
    out[ok] = cols[k]
    out[out[..., 3] == 0] = 0
    return clean(out)


def clean(a):
    """lone pixels off, pinholes filled with the commonest colour round them"""
    op = a[..., 3] > 0
    p = np.pad(op, 1)
    n8 = sum(p[1 + dy:p.shape[0] - 1 + dy, 1 + dx:p.shape[1] - 1 + dx].astype(np.int32)
             for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx)
    n4 = sum(p[1 + dy:p.shape[0] - 1 + dy, 1 + dx:p.shape[1] - 1 + dx].astype(np.int32) for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)))
    a = a.copy()
    a[op & (n8 <= 1)] = 0
    holes = np.argwhere(~op & (n4 == 4))
    for y, x in holes:
        nb = [tuple(a[y + dy, x + dx]) for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)) if a[y + dy, x + dx, 3] > 0]
        if nb: a[y, x] = max(set(nb), key=nb.count)
    return a


# ------------------------------------------------------------------------------------------------ build_anims' scaling
def scale_like_build(a):
    """build_anims.load_png on an array: crop, premultiplied Lanczos at 0.75, crop again; positions on the scaled canvas"""
    S = ba.SCALE
    ys, xs = np.nonzero(a[..., 3] > 8)
    if not len(xs): return None
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    c = a[y0:y1, x0:x1].astype(np.float32); al = c[..., 3:4] / 255.
    pm = np.concatenate([c[..., :3] * al, c[..., 3:4]], -1)
    sx0, sy0 = math.floor(x0 * S), math.floor(y0 * S); sx1, sy1 = math.ceil(x1 * S), math.ceil(y1 * S)
    w, h = max(1, sx1 - sx0), max(1, sy1 - sy0)
    big = np.zeros((a.shape[0], a.shape[1], 4), np.float32); big[y0:y1, x0:x1] = pm
    size = (round(a.shape[1] * S), round(a.shape[0] * S))
    sm = np.asarray(Image.fromarray(big[..., 3].astype(np.uint8)).resize(size, Image.LANCZOS), np.float32)
    rgb = [np.asarray(Image.fromarray(np.clip(big[..., k], 0, 255).astype(np.uint8)).resize(size, Image.LANCZOS), np.float32) for k in range(3)]
    al2 = np.clip(sm, 0, 255)
    out = np.zeros((al2.shape[0], al2.shape[1], 4), np.uint8)
    for k in range(3): out[..., k] = np.clip(rgb[k] / np.maximum(al2, 1) * 255, 0, 255).astype(np.uint8)
    out[..., 3] = np.where(al2 > 6, al2, 0).astype(np.uint8)
    out[out[..., 3] == 0, :3] = 0
    crop = out[sy0:sy0 + h, sx0:sx0 + w]
    ys2, xs2 = np.nonzero(crop[..., 3] > 0)
    if not len(xs2): return None
    cx0, cx1, cy0, cy1 = xs2.min(), xs2.max() + 1, ys2.min(), ys2.max() + 1
    crop = crop[cy0:cy1, cx0:cx1]
    return dict(img=crop, sx0=int(sx0 + cx0), sy0=int(sy0 + cy0), w=crop.shape[1], h=crop.shape[0])


# ------------------------------------------------------------------------------------------------ body axis
def axis(img):
    """the figure's long axis as a line angle in (-90, 90] (y up; negative = upper left to lower right) and its length ratio"""
    ys, xs = np.nonzero(img[..., 3] > 0)
    if len(xs) < 10: return 90., 1.
    X = np.stack([xs - xs.mean(), -(ys - ys.mean())])
    ev, vec = np.linalg.eigh(np.cov(X))
    v = vec[:, 1]
    ang = math.degrees(math.atan2(v[1], v[0]))
    while ang <= -90: ang += 180
    while ang > 90: ang -= 180
    return ang, math.sqrt(max(ev[1], 1e-6) / max(ev[0], 1e-6))


def wrap_line(d):
    while d <= -90: d += 180
    while d > 90: d -= 180
    return d


def smooth(x): x = min(1., max(0., x)); return x * x * (3 - 2 * x)


def raw_weight(ang, el):
    """0 standing, 1 lying: by how near flat the axis is, and only for a figure clearly longer than it is wide"""
    return smooth((72. - abs(ang)) / 42.) * smooth((el - 1.25) / .55)


# ------------------------------------------------------------------------------------------------ main
class Src:
    def __init__(self):
        self.man = json.load(open(os.path.join(SRC, "approved.json"), encoding="utf8"))
        self.byid = {t["id"]: t for t in self.man["takes"]}
        self.cache = {}

    def folder(self, t):
        f, v = next(iter(t["facings"].items()))
        if t.get("flip"): return next(iter(self.byid[t["flip_of"]]["facings"].values()))["dir"], v
        return v["dir"], v

    def drawing(self, rel):
        if rel not in self.cache:
            a = np.array(Image.open(os.path.join(SRC, rel)).convert("RGBA"))
            a[a[..., 3] < 128] = 0; a[a[..., 3] >= 128, 3] = 255
            self.cache[rel] = (a, ba.load_png(rel))
        return self.cache[rel]


def plan_role(role, src, only=None):
    """every frame of the redrawn takes: (anim, i, key, rel, flip, anchor in source px) and the take's turns"""
    js = json.load(open(os.path.join(W98, role + ".json")))
    shown = "north" if role == "keeper_back" else "south"
    takes = []
    for name, A in sorted(js["anims"].items()):
        fam = name.rsplit("_", 1)[0] if name[-3:-2] == "_" and name[-2:].isdigit() else name
        if fam not in FAMS: continue
        if only and name not in only: continue
        t = src.byid[A["src"]]
        folder, v = src.folder(t)
        seq = ba.sample(v["hold"])
        fr = []
        for i in range(A["n"]):
            key = f"{shown}/{name}_f{i:02d}"
            e = js["frames"].get(key)
            if not e: continue
            k = seq[min(i, len(seq) - 1)]
            rel = f"{folder}/f{k:02d}.png"
            a, ld = src.drawing(rel)
            assert ld["w"] == e[3] and ld["h"] == e[4], (key, rel, ld["w"], e[3])
            flip = e[2] > .5
            AX = ld["sx0"] + ld["w"] + e[5] if flip else ld["sx0"] - e[5]
            AY = ld["sy0"] - e[6]
            fr.append(dict(i=i, key=key, rel=rel, flip=flip, ax=AX / ba.SCALE, ay=AY / ba.SCALE, e=e))
        takes.append(dict(name=name, fam=fam, src=A["src"], frames=fr))
    return js, shown, takes


def oriented(src, f, d):
    """the drawing as shown for a dive to screen-left (d 'l') or screen-right ('r'), with its anchor"""
    a, _ = src.drawing(f["rel"])
    ax = f["ax"]
    if f["flip"]: a = a[:, ::-1]; ax = 256 - ax      # the atlas shows it mirrored: as shown, he dives to screen-left
    if d == "r": a = a[:, ::-1]; ax = 256 - ax
    return np.ascontiguousarray(a), ax, f["ay"]


def turns(src, take):
    """per direction: the take's lying angle, its turn, and each frame's weight"""
    angs = []
    for f in take["frames"]:
        a, _, _ = oriented(src, f, "l")
        f["ang"], f["el"] = axis(a)
        angs.append((f["ang"], f["el"]))
    raw = [raw_weight(an, el) for an, el in angs]
    # turn: rises to the last lying frame and never dips before it (no flicker in flight), falls after it and never
    # rises again (a take that ends getting up, and the get-ups); travel onto the goal line: once moved, it stays
    n = len(raw); down = [i for i, q in enumerate(raw) if q >= .95]
    last = down[-1] if down else int(np.argmax(raw))
    w = list(np.maximum.accumulate(raw[:last + 1])) + list(np.minimum.accumulate(raw[last + 1:] or [0.])[:n - last - 1])
    w = [min(a_, w[last]) if i > last else a_ for i, a_ in enumerate(w)]
    flat = [an for (an, el), ww in zip(angs, w) if ww > .95 and abs(an) < 35]
    if not flat: flat = [min(angs, key=lambda q: abs(q[0]))[0]]
    lie = float(np.median(flat))
    take["lie"] = lie
    take["turn"] = {"l": wrap_line(TARGET - lie), "r": wrap_line(TARGET + lie)}
    for f, ww in zip(take["frames"], w):
        f["w"] = float(ww)
        a, ax, ay = oriented(src, f, "l")
        ys, xs = np.nonzero(a[..., 3] > 0)
        if take["fam"] == "gk_getup":
            f["piv_l"] = f["piv_r"] = (xs.mean() + .5, ys.mean() + .5)  # a get-up turns about his middle
        else:
            # a dive to screen-right turns about his leading hand (the end of him furthest toward the dive): the glove
            # stays where the approved drawing has it and the body trails behind it down the goal line. A dive to
            # screen-left turns about the trailing end (his feet): turning about the hand there swung the glove away
            # from the ball, turning about the feet brings it closest (measured at every filmed save, see gkdive2.md).
            # Both are found here in the screen-left drawing; redraw() mirrors x for screen-right.
            lead, trail = xs <= xs.min() + 7, xs >= xs.max() - 7
            f["piv_l"] = (xs[trail].mean() + .5, ys[trail].mean() + .5)
            f["piv_r"] = (xs[lead].mean() + .5, ys[lead].mean() + .5)


def frame_turn(turn, ang, w):
    """the take's turn for this frame, by its weight; a frame already past the goal line's angle (a rising frame steeper
    than the line) is only brought toward it, and none is turned more than 8 degrees beyond it"""
    to = min((wrap_line(TARGET - ang) + k for k in (-180., 0., 180.)), key=lambda t: abs(t - turn))   # the same way round as the take's turn
    if to * turn < 0: return w * to
    return math.copysign(min(abs(w * turn), abs(to) + 8.), turn)


def redraw(src, f, d, deg):
    """the drawing turned by deg about its pivot for side d (see turns())"""
    a, ax, ay = oriented(src, f, d)
    cx, cy = f["piv_" + d]
    if d == "r": cx = 256 - cx
    r = rotsprite(a, cx, cy, deg)
    s = scale_like_build(r)
    off = PAD * ba.SCALE
    s["ox"] = round(s["sx0"] - off - ax * ba.SCALE, 2); s["oy"] = round(s["sy0"] - off - ay * ba.SCALE, 2)
    s["full"] = r
    return s


def build(only=None, sheet=None, roles=("keeper", "keeper_back")):
    src = Src()
    report = {}
    for role in roles:
        js, shown, takes = plan_role(role, src, only)
        atlas = np.array(Image.open(os.path.join(W98, role + ".png")).convert("RGBA"))
        H0 = atlas.shape[0]
        jobs = {}
        for tk in takes:
            turns(src, tk)
            for f in tk["frames"]:
                for d in "lr":
                    deg = round(frame_turn(tk["turn"][d], f["ang"] if d == "l" else -f["ang"], f["w"]), 2)
                    f["deg_" + d] = deg; f["job_" + d] = None
                    if abs(deg) >= .5:
                        f["job_" + d] = (f["rel"], f["flip"], d, deg, round(f["piv_" + d][0], 1), round(f["piv_" + d][1], 1))
                        jobs.setdefault(f["job_" + d], (f, d, deg))
        with ThreadPoolExecutor(8) as ex:
            done = dict(zip(jobs.keys(), ex.map(lambda j: redraw(src, *j), jobs.values())))
        # pack below the approved atlas (shelves, tallest first, 1 px apart as build_anims does)
        keys = sorted(done, key=lambda k: (-done[k]["h"], -done[k]["w"]))
        x, y, sh = 0, H0 + 1, 0
        for k in keys:
            r = done[k]
            if x + r["w"] + 1 > ba.ATLAS_W: x = 0; y += sh + 1; sh = 0
            r["ax"], r["ay"] = x, y; x += r["w"] + 1; sh = max(sh, r["h"])
        used = y + sh
        H2 = 1 << math.ceil(math.log2(used))
        out = np.zeros((H2, ba.ATLAS_W, 4), np.uint8); out[:H0] = atlas
        for k in keys:
            r = done[k]; out[r["ay"]:r["ay"] + r["h"], r["ax"]:r["ax"] + r["w"]] = r["img"]
        frames = dict(js["frames"])
        for tk in takes:
            for f in tk["frames"]:
                e = f["e"]
                for d in "lr":
                    if f["job_" + d] is None:
                        # standing: the approved frame, mirrored for the screen-right dive
                        ne = list(e) if d == "l" else [e[0], e[1], 0 if e[2] > .5 else 1, e[3], e[4], round(-(e[5] + e[3]), 2), e[6]]
                    else:
                        r = done[f["job_" + d]]
                        ne = [r["ax"], r["ay"], 0, r["w"], r["h"], r["ox"], r["oy"]]
                    frames[f"{f['key']}_d{d}"] = ne
        nj = dict(js); nj["frames"] = frames; nj["size"] = [ba.ATLAS_W, H2]; nj["atlas"] = f"GameData/Sprites/W98A/{role}_gkdive2.png"
        nj["gkdive2"] = {tk["name"]: {"src": tk["src"], "lie": round(tk["lie"], 1), "turn_l": round(tk["turn"]["l"], 1), "turn_r": round(tk["turn"]["r"], 1),
                                      "deg_l": [f["deg_l"] for f in tk["frames"]], "deg_r": [f["deg_r"] for f in tk["frames"]]} for tk in takes}
        report[role] = dict(takes=len(takes), drawings=len(done), atlas=[ba.ATLAS_W, H2], used_h=used)
        print(role, report[role])
        if sheet:
            sheets(sheet, role, takes, frames, out, H0)
            continue
        Image.fromarray(out, "RGBA").save(os.path.join(W98, role + "_gkdive2.png"), optimize=True)
        json.dump(nj, open(os.path.join(W98, role + "_gkdive2.json"), "w"), separators=(",", ":"))
        maps(role, out, nj, H0)
        # the approved frames stay as they were
        assert np.array_equal(out[:H0], atlas)
        assert all(frames[k] == v for k, v in js["frames"].items())
    return report


def maps(role, out, nj, H0):
    """head mask and the kits2 maps for the new atlas: approved rows copied, new rows classified"""
    import kit_parts as kp
    import kits2
    nr = role + "_gkdive2"
    newrects = sorted({(v[0], v[1], v[3], v[4]) for v in nj["frames"].values() if v[1] >= H0})
    hp = os.path.join(W98, role + "_head.png")
    old = np.array(Image.open(hp))
    if old.shape[0] == H0:
        head = np.zeros(out.shape[:2], np.uint8); head[:H0] = old
        hd = kp.head_of(out, newrects) & (out[..., 3] > 0)
        head[H0:] = np.where(hd[H0:], 255, 0)
        Image.fromarray(head, "L").save(os.path.join(W98, nr + "_head.png"), optimize=True)
    else:
        # keeper_back_head.png does not match its atlas today (the game then guards no head for that set): kept as it is
        Image.fromarray(old, "L").save(os.path.join(W98, nr + "_head.png"), optimize=True)
    kits2.build_uv(nr)
    for suf, mode in (("_uv", "RGB"), ("_parts", "L")):
        ap = np.array(Image.open(os.path.join(W98, role + suf + ".png")))
        np_ = np.array(Image.open(os.path.join(W98, nr + suf + ".png")))
        np_[:H0] = ap
        Image.fromarray(np_, mode).save(os.path.join(W98, nr + suf + ".png"), optimize=True)


def sheets(outdir, role, takes, frames, atlas, H0, z=3):
    """per take: rows approved-left, redrawn-left, approved mirrored (today's screen-right), redrawn-right, at z x nearest,
    each frame placed from the feet, a line along the goal line through them"""
    os.makedirs(outdir, exist_ok=True)
    from PIL import ImageDraw
    def crop(e):
        a = atlas[e[1]:e[1] + e[4], e[0]:e[0] + e[3]]
        return a[:, ::-1] if e[2] > .5 else a
    for tk in takes:
        n = len(tk["frames"]); cw, ch = 150, 165
        img = Image.new("RGBA", (n * cw * z, 4 * ch * z), (58, 104, 58, 255))
        dr = ImageDraw.Draw(img)
        for i, f in enumerate(tk["frames"]):
            e = f["e"]; em = [e[0], e[1], 0 if e[2] > .5 else 1, e[3], e[4], -(e[5] + e[3]), e[6]]
            rows = [(e, "l"), (frames[f["key"] + "_dl"], "l"), (em, "r"), (frames[f["key"] + "_dr"], "r")]
            for r, (ee, d) in enumerate(rows):
                fx, fy = (i * cw + (cw - 30 if d == "l" else 30)) * z, (r * ch + ch - (22 if d == "l" else 55)) * z
                # the goal line through his feet: up-left / down-right at SLOPE degrees
                L = 200 * z; dxl, dyl = L * math.cos(math.radians(SLOPE)), L * math.sin(math.radians(SLOPE))
                dr.line([(fx - dxl, fy - dyl), (fx + dxl, fy + dyl)], fill=(230, 230, 230, 90), width=1)
                c = Image.fromarray(np.ascontiguousarray(crop(ee))).resize((ee[3] * z, ee[4] * z), Image.NEAREST)
                img.alpha_composite(c, (int(round(fx + ee[5] * z)), int(round(fy + ee[6] * z))))
                dr.ellipse([fx - 3, fy - 3, fx + 3, fy + 3], fill=(255, 60, 60, 255))
        for r in range(1, 4): dr.line([(0, r * ch * z), (img.width, r * ch * z)], fill=(20, 20, 20, 255), width=2)
        img.save(os.path.join(outdir, f"{role}_{tk['name']}.png"))


if __name__ == "__main__":
    only = None; sheet = None; roles = ("keeper", "keeper_back")
    av = sys.argv[1:]
    if "--only" in av: only = set(av[av.index("--only") + 1].split(","))
    if "--sheet" in av: sheet = av[av.index("--sheet") + 1]
    if "--role" in av: roles = (av[av.index("--role") + 1],)
    build(only, sheet, roles)
