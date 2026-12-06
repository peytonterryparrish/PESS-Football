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

v0.17 heads_keepers (Fable audit, section B; checks D12-D14 in Tools/coupe/gkdive2_check.py), on top of the above:
  6. The lying frames are laid on the line as the check measures them: his head direction (the body axis pointing at the
     head mask) in the drawing as shown, plus the frame's turn; the take-side's median off the line is turned away
     (front high_04 to screen-right lay 12 degrees toward the net; most of the back set 5-8 degrees off).
  7. Front set, screen-right: the turn is front-loaded (weight 1 - (1 - w)^3), and an airborne frame that would still
     point up-right at the net (20-72 degrees) is turned on down to 19 (he leans forward-down instead); one such frame,
     the first, near upright, is allowed. Before, 16 filmed takes pointed at the net for 3-5 frames while leaving the ground.
  8. The save: where the ball meets him (ArtWork/wc98/gkdive2_contact.json, from the film logs, keyed by set) the nearest
     glove pixel is kept where today's drawing has it: a take-side whose glove ended more than 8 texels further from the
     ball than today is moved by T (texels) so it lands there, every turned frame by its weight times T (the standing
     frames stay). The 18 screen-right low dives the hand pivot lifted off the ball (front low_02 ... back low_06) come
     back down to it; a _flip twin (the same drawings mirrored) gets its twin's move.
  9. Any keeper set: --role keeper_gkhold_a (the -pfgkhold candidates) writes keeper_gkhold_a_gkdive2 the same way, so
     -pfgkhold and -pfgkdive2 work together (PFGkDive2::Role chains them). The back sets' head mask is made again for the
     whole atlas when the approved one does not match it (keeper_back_head.png is 8192 x 512 on a 1024-row atlas).
 10. "gkdive2_xf" in the json: for every new frame, the approved frame it is drawn from, whether it is shown mirrored, its
     turn and the affine from the approved frame's atlas rectangle to the new one (Tools/coupe/heads.py carries the head
     anchors over with it).

  python -I Tools/coupe/gkdive2.py [--only take,take] [--sheet out_dir] [--role keeper,keeper_back,keeper_gkhold_a,...]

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
import gkdive2_check as chk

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
    shown = "north" if role.startswith("keeper_back") else "south"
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


def redraw(src, f, d, deg, mx=0., my=0.):
    """the drawing turned by deg about its pivot for side d (see turns()), then moved by (mx, my) atlas texels"""
    a, ax, ay = oriented(src, f, d)
    cx, cy = f["piv_" + d]
    if d == "r": cx = 256 - cx
    r = rotsprite(a, cx, cy, deg, mx / ba.SCALE, my / ba.SCALE)
    s = scale_like_build(r)
    off = PAD * ba.SCALE
    s["ox"] = round(s["sx0"] - off - ax * ba.SCALE, 2); s["oy"] = round(s["sy0"] - off - ay * ba.SCALE, 2)
    s["full"] = r
    return s


def xform(src, f, d, deg, mx, my, s):
    """the affine (2 x 3) from the approved frame's atlas rectangle (as stored, before its flip) to the new rectangle, and
    whether the new drawing shows it mirrored"""
    _, ld = src.drawing(f["rel"])
    S = ba.SCALE; mir = f["flip"] != (d == "r")
    cx, cy = f["piv_" + d]
    if d == "r": cx = 256 - cx
    c, sn = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    def go(xr, yr):
        u = (xr + ld["sx0"]) / S; v = (yr + ld["sy0"]) / S
        if mir: u = 256 - u
        X = PAD + cx + c * (u - cx) + sn * (v - cy) + mx / S; Y = PAD + cy - sn * (u - cx) + c * (v - cy) + my / S
        return X * S - s["sx0"], Y * S - s["sy0"]
    p0, p1, p2 = go(0, 0), go(1, 0), go(0, 1)
    return [round(p1[0] - p0[0], 5), round(p2[0] - p0[0], 5), round(p0[0], 3), round(p1[1] - p0[1], 5), round(p2[1] - p0[1], 5), round(p0[1], 3)], mir


def shown_dir(src, f, d, cache={}):
    """his head direction (degrees, 0 right, 90 up) in the drawing as shown for side d, scaled like the atlas, with the
    head mask kit_parts makes for the atlas: what Tools/coupe/gkdive2_check.py measures, before the turn"""
    k = (f["rel"], f["flip"], d)
    if k not in cache:
        import kit_parts as kp
        a, _, _ = oriented(src, f, d)
        s = scale_like_build(a); img = s["img"]
        m = kp.head_of(img, [(0, 0, img.shape[1], img.shape[0])]) & (img[..., 3] > 0)
        cache[k] = chk.head_dir(img, m)
    return cache[k]


def lay(src, tk, view):
    """each frame's turn per side: the take's turn by weight (front-loaded on the front set's screen-right), then the
    take-side's median off the line turned away, then (front, screen-right) no airborne frame left pointing at the net"""
    getup = tk["fam"] == "gk_getup"
    for d in "lr":
        for f in tk["frames"]:
            w = f["w"]
            if view == "front" and d == "r" and not getup: w = 1 - (1 - w) ** 3
            f["wd_" + d] = w
            f["deg_" + d] = frame_turn(tk["turn"][d], f["ang"] if d == "l" else -f["ang"], w)
            f["dir_" + d] = shown_dir(src, f, d)
        if getup: continue
        def now():
            fs = [f for f in tk["frames"] if f["dir_" + d]]
            return fs, chk.resolve([(chk.wrap(f["dir_" + d][0] + f["deg_" + d]), f["dir_" + d][1], f["dir_" + d][2]) for f in fs])
        for _ in range(5):
            fs, angs = now()
            if not angs: break
            lc = chk.line_check(view, d.upper(), angs)
            if lc["lying"] == 0 or abs(lc["med"]) < .5: break
            for f in tk["frames"]:
                f["deg_" + d] -= lc["med"] * f["wd_" + d]
        if view == "front" and d == "r":
            allowed = 1
            fs, angs = now()
            for f, (a, _) in zip(fs, angs):
                if f["i"] < 1 or f["wd_r"] <= .02: continue
                if 20 <= a <= 72:
                    if allowed and a >= 46: allowed = 0; continue
                    f["deg_r"] += 19 - a


MIRROR_R = True   # 11 (owner, 2026-12-05): every screen-right dive is the exact mirror of its screen-left dive
# world x per screen texel direction (PFCore.h FPFProjection: Ax = (21.889, -1.9595), Ay = (-10.298, -8.840) per m; the
# inverse's x row is (0.04137, -0.04819) per screen unit); only the direction matters here (which end of him is nearest the net)
WX = (0.04137, -0.04819)


def flip_entry(e):
    """a frame entry mirrored about the feet: the same atlas rectangle, the flip bit turned, the offset mirrored"""
    return [e[0], e[1], 0 if e[2] > .5 else 1, e[3], e[4], round(-(e[5] + e[3]), 2), e[6]]


def body(out, e):
    """a frame as drawn (flip applied): centroid x, centroid y, lowest row (bottom edge), the bottom contour (per column
    the lowest opaque texel's bottom edge), in texels from its anchor"""
    c = out[e[1]:e[1] + e[4], e[0]:e[0] + e[3]]
    if e[2] > .5: c = c[:, ::-1]
    ys, xs = np.nonzero(c[..., 3] > 96)
    if not len(xs): return None
    bot = np.full(c.shape[1], -1); np.maximum.at(bot, xs, ys)
    cols = np.nonzero(bot >= 0)[0]
    return dict(cx=float(xs.mean() + .5 + e[5]), cy=float(ys.mean() + .5 + e[6]), ylow=float(ys.max() + 1 + e[6]),
                cont=np.stack([cols + .5 + e[5], bot[cols] + 1. + e[6]], 1))


def anchor_pass(js, frames, out, takes):
    """12 / 13 (owner: "show shadows on the ground", "he's landing too high", "not sliding everywhere or teleporting"):
    every screen-left frame of a dive is anchored on the ground point under his body, so the game's shadow (drawn at the
    feet) is under him for the whole dive and the game can move him there (PFMatch Dive2Pos). The picture stays where it
    was: the game adds the same offset to where he stands. Screen-right is then mirrored from it.
      take-off frame (ground[0]): as it is. Flight (to ground[1]): the anchor follows his body's centre across and moves
      down to the landing's ground line in step. Landing and after (ground[1] .. the last frame): each frame's centre is
      on the anchor and its lowest texel on the anchor's line, so he lies on his shadow and does not slide (the game holds
      him still from the landing). Get-ups: the lying frames likewise, easing back to the drawing's own place once he is
      on his feet, so the get-up starts where the dive left him (same centre, same ground line).
    -> {take: {"a": [[x, y] per frame ground[0] .. ground[1]], "ext": four ground points of the lying body}} (texels;
    "ext": of the lying frames' bottom outline, the points furthest toward / away from the net (by world x) for
    screen-left, then screen-right), "gkdive2_path" in the json"""
    path = {}
    def shift(key, dx, dy):
        e = list(frames[key + "_dl"]); e[5] = round(e[5] - dx, 2); e[6] = round(e[6] - dy, 2); frames[key + "_dl"] = e
    for tk in takes:
        A = js["anims"][tk["name"]]; n = A["n"]
        fr = {f["i"]: f for f in tk["frames"]}
        B = {i: body(out, frames[f["key"] + "_dl"]) for i, f in fr.items()}
        if tk["fam"] == "gk_getup":
            low = [i for i in sorted(B) if B[i] and B[i]["ylow"] > 4]
            k = max(low) if low else -1
            for i, f in fr.items():
                if not B[i]: continue
                lam = 1. if i <= k else max(0., (n - 1 - i) / max(1, n - 1 - k))
                shift(f["key"], B[i]["cx"] * lam, B[i]["ylow"] * lam)
            continue
        g = A.get("ground")
        if not g or g[1] < 0 or g[0] not in B or g[1] not in B or not B[g[0]] or not B[g[1]]: continue
        S, L, _ = g
        cS, yL = B[S]["cx"], B[L]["ylow"]
        a, pts = [], []
        for i in sorted(fr):
            b = B[i]
            if i < S or not b: continue
            if i < L:
                u = (i - S) / max(1, L - S)
                d = (b["cx"] - (1 - u) * cS, u * yL)
            else:
                d = (b["cx"], b["ylow"])
                q = b["cont"] - np.array(d)
                pts.append(q)   # his whole bottom outline (conservative: a raised arm counts as if it lay on the grass)
            if i <= L: a.append([round(d[0], 2), round(d[1], 2)])
            shift(fr[i]["key"], *d)
        P = np.concatenate(pts) if pts else np.zeros((1, 2))
        ext = []
        for sx in (1, -1):
            Q = P * np.array([sx, 1.]); w = Q[:, 0] * WX[0] + Q[:, 1] * WX[1]
            ext += [[round(float(Q[np.argmax(w), 0]), 1), round(float(Q[np.argmax(w), 1]), 1)], [round(float(Q[np.argmin(w), 0]), 1), round(float(Q[np.argmin(w), 1]), 1)]]
        path[tk["name"]] = {"a": a, "ext": ext}
    # screen-right: the screen-left frame mirrored (again, now that it moved)
    for k in [k for k in frames if k.endswith("_dr")]:
        if k[:-1] + "l" in frames: frames[k] = flip_entry(frames[k[:-1] + "l"])
    return path


def measured(img):
    """the head direction of a redrawn drawing, as Tools/coupe/gkdive2_check.py measures it in the atlas"""
    import kit_parts as kp
    m = kp.head_of(img, [(0, 0, img.shape[1], img.shape[0])]) & (img[..., 3] > 0)
    return chk.head_dir(img, m)


def remeasure(src, takes, view, done, sides="lr"):
    """D12 / D13 on the redrawn frames of every take-side; a failing one gets its turned frames turned again (by the
    lying frames' median off the line, times each frame's weight; on the front set's screen-right an airborne frame left
    pointing at the net is turned off it) -> the new redraw jobs"""
    redo = {}
    for tk in takes:
        if tk["fam"] == "gk_getup": continue
        for d in sides:
            seq, fs = [], []
            for f in tk["frames"]:
                j = f["job_" + d]
                hd = measured(done[j]["img"]) if j is not None else f["dir_" + d]
                if hd: seq.append(hd); fs.append(f)
            if not seq: continue
            angs = chk.resolve(seq)
            air = [f["wd_" + d] > .02 for f in fs]
            lc = chk.line_check(view, d.upper(), angs, air)
            bad12 = lc["lying"] > 0 and (abs(lc["med"]) > 4 or (lc["toward"] or 0) > 2.5)
            bad13 = lc["goal"] > 1
            if not (bad12 or bad13): continue
            if bad12:
                for f in tk["frames"]:
                    if f["job_" + d] is not None: f["deg_" + d] = round(f["deg_" + d] - lc["med"] * f["wd_" + d], 2)
            if bad13:
                allowed = 1
                for f, (a, _), ok in zip(fs, angs, air):
                    if not ok or f["job_" + d] is None or not 20 <= a <= 72: continue
                    if allowed and a >= 46: allowed = 0; continue
                    f["deg_" + d] = round(f["deg_" + d] + 19 - a, 2)
            for f in tk["frames"]:
                if f["job_" + d] is None: continue
                mx, my = f["mv_" + d]
                f["job_" + d] = (f["rel"], f["flip"], d, f["deg_" + d], round(f["piv_" + d][0], 1), round(f["piv_" + d][1], 1), mx, my)
                if f["job_" + d] not in done: redo.setdefault(f["job_" + d], (f, d, f["deg_" + d], mx, my))
            print("  remeasured %s %s: D12 med %+.1f (toward %s) D13 %d at the net" % (tk["name"], d, lc["med"], lc["toward"], lc["goal"]), flush=True)
    return redo


def contact_moves(src, takes, view, role, sides="lr"):
    """the move T per take-side that puts the save's nearest glove pixel back where today's drawing has it (section 8)"""
    con = json.load(open(chk.CONTACT))
    old = "keeper_back" if view == "back" else "keeper"
    byname = {tk["name"]: tk for tk in takes}
    moves = {}
    for tk in takes:
        if tk["fam"] == "gk_getup": continue
        for d in sides:
            c = con.get("%s/%s_%s" % (view, tk["name"], d.upper()))
            if not c: continue
            i = int(c["pose"].rsplit("_f", 1)[1])
            f = next((g for g in tk["frames"] if g["i"] == i), None)
            if f is None or abs(f["deg_" + d]) < .5: continue
            js0, _, _ = chk.load(old)
            e0 = js0["frames"].get("%s/%s" % ("north" if view == "back" else "south", c["pose"]))
            if not e0: continue
            c0, _, ox0, oy0 = chk.crop(old, e0, bool(c["right"]))
            P0 = nearest_glove(c0, ox0, oy0, c["ball"])
            w = max(f["wd_" + d], .25)
            T = np.zeros(2)
            for _ in range(3):
                s = redraw(src, f, d, f["deg_" + d], *(T * f["wd_" + d]))
                P1 = nearest_glove(s["img"], s["ox"], s["oy"], c["ball"])
                if P0 is None or P1 is None: break
                g0 = math.hypot(P0[0] - c["ball"][0], P0[1] - c["ball"][1]); g1 = math.hypot(P1[0] - c["ball"][0], P1[1] - c["ball"][1])
                if g1 - g0 <= (6 if not T.any() else 2): break
                T = T + (np.array(P0) - np.array(P1)) / w
                n = np.hypot(*T)
                if n > 60: T = T * 60 / n   # v0.17 heads_keepers: 48 left two screen-right low dives 10.1-10.2 texels off (D14)
            if T.any(): moves[(tk["name"], d)] = (round(float(T[0]), 2), round(float(T[1]), 2))
    # a _flip twin is the same drawings mirrored: its screen-left is the twin's screen-right
    for tk in takes:
        if not tk["src"].endswith("_flip"): continue
        tw = next((t for t in takes if t["src"] == tk["src"][:-5]), None)
        if not tw: continue
        for d, e in (("l", "r"), ("r", "l")):
            if (tk["name"], d) not in moves and (tw["name"], e) in moves: moves[(tk["name"], d)] = moves[(tw["name"], e)]
    return moves


def nearest_glove(c, ox, oy, ball):
    """the glove-grey pixel nearest the ball (texels from the feet), as gkdive2_films / gkdive2_check measure it"""
    ys, xs = np.nonzero(c[..., 3] > 96)
    if not len(xs): return None
    rgb = c[ys, xs, :3].astype(int); grey = (np.abs(rgb - rgb.mean(1, keepdims=True)).max(1) < 14) & (rgb.mean(1) > 120)
    if not grey.any(): return None
    px, py = xs[grey] + ox + .5, ys[grey] + oy + .5
    k = int(np.argmin((px - ball[0]) ** 2 + (py - ball[1]) ** 2))
    return float(px[k]), float(py[k])


def build(only=None, sheet=None, roles=("keeper", "keeper_back")):
    src = Src()
    report = {}
    for role in roles:
        js, shown, takes = plan_role(role, src, only)
        view = "back" if role.startswith("keeper_back") else "front"
        atlas = np.array(Image.open(os.path.join(W98, role + ".png")).convert("RGBA"))
        H0 = atlas.shape[0]
        jobs = {}
        for tk in takes:
            turns(src, tk)
            lay(src, tk, view)
        moves = contact_moves(src, takes, view, role)
        for tk in takes:
            for f in tk["frames"]:
                for d in "lr":
                    deg = round(f["deg_" + d], 2); f["deg_" + d] = deg; f["job_" + d] = None
                    T = moves.get((tk["name"], d), (0., 0.))
                    mx, my = round(T[0] * f["wd_" + d], 2), round(T[1] * f["wd_" + d], 2)
                    if abs(deg) < .5: mx = my = 0.
                    f["mv_" + d] = (mx, my)
                    if d == "r" and MIRROR_R: continue   # 11: screen-right is the screen-left drawing mirrored (no drawing of its own)
                    if abs(deg) >= .5:
                        f["job_" + d] = (f["rel"], f["flip"], d, deg, round(f["piv_" + d][0], 1), round(f["piv_" + d][1], 1), mx, my)
                        jobs.setdefault(f["job_" + d], (f, d, deg, mx, my))
        with ThreadPoolExecutor(8) as ex:
            done = dict(zip(jobs.keys(), ex.map(lambda j: redraw(src, *j), jobs.values())))
        # v0.17 heads_keepers: lay() works on the drawings before the turn; the checks (D12, D13) measure the redrawn ones,
        # whose head mask and outline RotSprite changes. A take-side the redrawn frames still fail is turned again by what
        # they measure, and redrawn (twice at most)
        for _ in range(2):
            redo = remeasure(src, takes, view, done, "l" if MIRROR_R else "lr")
            if not redo: break
            with ThreadPoolExecutor(8) as ex:
                done.update(zip(redo.keys(), ex.map(lambda j: redraw(src, *j), redo.values())))
        used = {f["job_" + d] for tk in takes for f in tk["frames"] for d in "lr" if f["job_" + d] is not None}
        done = {k: v for k, v in done.items() if k in used}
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
        frames = dict(js["frames"]); xf = {}
        for tk in takes:
            for f in tk["frames"]:
                e = f["e"]
                for d in "lr":
                    if d == "r" and MIRROR_R:
                        # 11: the screen-left frame mirrored about his feet (the same atlas rectangle, the flip bit turned)
                        frames[f"{f['key']}_dr"] = flip_entry(frames[f"{f['key']}_dl"]); xf[f"{f['key']}_dr"] = xf[f"{f['key']}_dl"]
                        continue
                    if f["job_" + d] is None:
                        # standing: the approved frame, mirrored for the screen-right dive
                        ne = list(e) if d == "l" else [e[0], e[1], 0 if e[2] > .5 else 1, e[3], e[4], round(-(e[5] + e[3]), 2), e[6]]
                        xf[f"{f['key']}_d{d}"] = [f["key"], d == "r", 0, None]
                    else:
                        r = done[f["job_" + d]]
                        ne = [r["ax"], r["ay"], 0, r["w"], r["h"], r["ox"], r["oy"]]
                        M, mir = xform(src, f, d, f["deg_" + d], *f["mv_" + d], r)
                        xf[f"{f['key']}_d{d}"] = [f["key"], mir, f["deg_" + d], M]
                    frames[f"{f['key']}_d{d}"] = ne
        path = anchor_pass(js, frames, out, takes) if MIRROR_R else {}
        out_role = role + "_gkdive2"
        nj = dict(js); nj["frames"] = frames; nj["size"] = [ba.ATLAS_W, H2]; nj["atlas"] = f"GameData/Sprites/W98A/{out_role}.png"
        nj["id"] = "W98A/" + out_role
        nj["gkdive2"] = {tk["name"]: {"src": tk["src"], "lie": round(tk["lie"], 1), "turn_l": round(tk["turn"]["l"], 1), "turn_r": round(tk["turn"]["r"], 1),
                                      "deg_l": [f["deg_l"] for f in tk["frames"]], "deg_r": [f["deg_r"] for f in tk["frames"]],
                                      "w_l": [round(f["wd_l"], 3) for f in tk["frames"]], "w_r": [round(f["wd_r"], 3) for f in tk["frames"]],
                                      "move_l": moves.get((tk["name"], "l")), "move_r": moves.get((tk["name"], "r"))} for tk in takes}
        nj["gkdive2_xf"] = xf
        if MIRROR_R:
            for tk in takes:
                m = nj["gkdive2"][tk["name"]]
                m["mirror_r"] = True; m["deg_r"] = [-x for x in m["deg_l"]]; m["w_r"] = m["w_l"]; m["move_r"] = None
            nj["gkdive2_path"] = path
        report[role] = dict(takes=len(takes), drawings=len(done), atlas=[ba.ATLAS_W, H2], used_h=used)
        print(role, report[role])
        if sheet:
            sheets(sheet, role, takes, frames, out, H0)
            continue
        Image.fromarray(out, "RGBA").save(os.path.join(W98, out_role + ".png"), optimize=True)
        json.dump(nj, open(os.path.join(W98, out_role + ".json"), "w"), separators=(",", ":"))
        maps(role, out, nj, H0)
        print(role, "moved take-sides", len(moves))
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
        # keeper_back_head.png does not match its atlas (8192 x 512 on 1024 rows): v0.17 heads_keepers makes the mask again
        # for every drawing of the new atlas (the Fable audit's item 7: the back set's new rows had no head mask)
        allr = sorted({(v[0], v[1], v[3], v[4]) for v in nj["frames"].values()})
        hd = kp.head_of(out, allr) & (out[..., 3] > 0)
        Image.fromarray(np.where(hd, 255, 0).astype(np.uint8), "L").save(os.path.join(W98, nr + "_head.png"), optimize=True)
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


def meet_r(margin=4.0, dry=False):
    """screen-right: where the ball is met (the coordinator on the dive mirror: keep the save, D14 no more than 10 texels
    worse than today, "move where the ball is met in front of the line if needed"). Screen-right is screen-left mirrored,
    so its glove is as far from the ball as screen-left's; today's screen-right was nearer than today's screen-left on some
    takes (the old dive's path was not mirrored). From the mirrored dives' films (gkdive2_check.CONTACT_M), each filmed
    screen-right take-side more than `margin` texels worse than today's screen-right gets the screen move that brings its
    nearest glove pixel to `margin` worse: gkdive2_path[take]["meet_r"], texels at the landing (the game applies it over
    the flight, PFMatch Dive2Pos; at the save it is the move). The move is added to the take's meet_r, so run this once
    per filming (the films must be made with the meet_r now in the sets). All three sets of a view get it."""
    con0 = json.load(open(chk.CONTACT)); conm = json.load(open(chk.CONTACT_M))
    out = {}
    for view, base in (("front", "keeper"), ("back", "keeper_back")):
        role = base + "_gkdive2"; sh = "north" if view == "back" else "south"
        js = json.load(open(os.path.join(W98, role + ".json"))); js0 = json.load(open(os.path.join(W98, base + ".json")))
        old = {t: d.get("meet_r", [0., 0.]) for t, d in js["gkdive2_path"].items()}
        add = {}
        for key, cm in sorted(conm.items()):
            v, ts = key.split("/"); take, side = ts.rsplit("_", 1)
            c0 = con0.get(key)
            if v != view or side != "R" or not c0: continue
            e0 = js0["frames"].get("%s/%s" % (sh, c0["pose"])); e1 = js["frames"].get("%s/%s_dr" % (sh, cm["pose"]))
            if not e0 or not e1: continue
            cc0, _, ox0, oy0 = chk.crop(base, e0, bool(c0["right"])); _, gl0 = chk.ball_dist(cc0, ox0, oy0, c0["ball"])
            cc1, _, ox1, oy1 = chk.crop(role, e1); _, gl1 = chk.ball_dist(cc1, ox1, oy1, cm["ball"])
            if gl1 - gl0 <= margin: continue
            b = np.array(cm["ball"], float); g = np.array(nearest_glove(cc1, ox1, oy1, b))
            d = b - g; delta = d * (1 - (gl0 + margin) / float(np.hypot(*d)))
            k = min(1., max(.3, cm["t"] / (0.45 if take.startswith("gk_dive_high") else 0.29)))
            add[take] = delta / k
            print("%-5s %-17s glove today %.1f, mirrored %.1f -> %.1f: moved %.1f texels" % (view, take, gl0, gl1, gl0 + margin, float(np.hypot(*delta))))
        new = {t: [round(float(old[t][0] + add[t][0]), 2), round(float(old[t][1] + add[t][1]), 2)] for t in add}
        for suf in ("_gkdive2", "_gkhold_a_gkdive2", "_gkhold_c_gkdive2"):
            p = os.path.join(W98, base + suf + ".json"); j = json.load(open(p))
            for t, m in new.items(): j["gkdive2_path"][t]["meet_r"] = m
            if not dry: json.dump(j, open(p, "w"), separators=(",", ":"))
        out[view] = new
        print(view, "screen-right takes moved toward the ball:", len(new))
    return out


def feet():
    """set -> take-off (coordinator, 2026-12-05: "the hand-over from the set/ready stance into the dive takeoff jumps"):
    where each set / ready stance frame and each dive take-off frame (both sides) stands, measured from the atlas as
    v017-anim-moves measures a hand-over (gkdive2_check.foot: planted foot, body centre, standing) -> "gkdive2_feet" in
    each of the six dive sets' JSON. The game (PFMatch Dive2Begin) starts the take-off where the stance left him from it.
    Measured per set: the chained gkhold sets carry their own stance drawings. Run after every build of the sets."""
    for suf in ("_gkdive2", "_gkhold_a_gkdive2", "_gkhold_c_gkdive2"):
        for base, sh in (("keeper", "south"), ("keeper_back", "north")):
            role = base + suf; p = os.path.join(W98, role + ".json")
            js = json.load(open(p)); js["gkdive2_feet"] = chk.feet_table(js, role, sh)
            json.dump(js, open(p, "w"), separators=(",", ":"))
            print(role, "feet:", len(js["gkdive2_feet"]), "frames")


if __name__ == "__main__" and "--meet" in sys.argv:
    meet_r(dry="--dry" in sys.argv)
    sys.exit(0)

if __name__ == "__main__" and "--feet" in sys.argv:
    feet()
    sys.exit(0)

if __name__ == "__main__":
    only = None; sheet = None; roles = ("keeper", "keeper_back")
    av = sys.argv[1:]
    if "--only" in av: only = set(av[av.index("--only") + 1].split(","))
    if "--sheet" in av: sheet = av[av.index("--sheet") + 1]
    if "--role" in av: roles = tuple(av[av.index("--role") + 1].split(","))
    build(only, sheet, roles)
