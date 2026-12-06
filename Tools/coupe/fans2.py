"""v0.17 candidate (-pffans2): the owner's France 98 supporters, pixelized into our crowd sheets.

  python -I Tools/coupe/fans2.py idle              # 640 stills -> ArtWork/fans2/idle/<NAT>/<pose>_<nn>.png (64 x 80 cells)
  python -I Tools/coupe/fans2.py sheets            # + the PixelLab cheer / "no!" frames -> GameData/Fans2/<slug>.png
  python -I Tools/coupe/fans2.py backs             # + rows 8-15: every cell seen from behind (sheets runs it too)
  python -I Tools/coupe/fans2.py check             # every back cell: no face, nothing under a seated fan's seat
  python -I Tools/coupe/fans2.py contact <out.png> [back]  # all 32 nations on one sheet (back: their back views)

Source: ArtSource/Owner_1998_2nd/France98_32_Teams_Crowd_Atlases_and_Sprites/source_size/<group>/<NAT>/{seated,standing}
(10 + 10 front-facing stills per nation, 138 x 300 px or so; every nation is the same 20 base figures in its own colours,
pixel for pixel the same silhouettes).

Pixelizing (no AI): area-average in linear light at 1/5 size (a 300 px standing fan -> 60 px, our ISS fans are 61), hard
alpha at 50 %, a little local contrast back (the 5:1 average flattens faces and folds), then one 40-colour palette per
nation (k-means over its 20 fans), and a dark rim one pixel wide on the silhouette's outside so a fan reads against the
fan behind him. The sheet layout is GameData/Fans/fans.png's (Tools/pipeline/fans.py): 20 fans x 8 rows of 64 x 80
cells - seated (hips at y 63), standing (feet at y 79), cheer x 3, "no!" x 3.

The 20 slots: slot i stands as standing figure i % 10 and sits as seated figure (i * 3 + i // 10) % 10 - the pack has no
fan both seated and standing, so a fan who gets up is a different supporter of the same nation (at 40-60 screen px in a
stand of 13,000 it does not read). Slots 5 and 8 are the away end's fans (PFStadium3D.cpp); with -pffans2 the game puts
the away nation's own fans there.

Movement: rows 2-7 are PixelLab skeleton animations (Tools/pixellab/produce_fans2.py) of the ten standing figures, drawn
once in one nation's colours and moved to every other nation's colours by the pixel-exact correspondence of the idles
(same figure, same pixels): each base colour (with its body band) takes the colour the target nation has at the same
pixels.

Back views (rows 8-15, `backs`): the near stand and the west end are seen from behind, so a fan there must show the back
of his head and of his jacket - the game used to make that view on the fly from the front cell (repaint the skin of the
head, cut the legs) and the faces, hands, scarves and knees stayed: those fans looked turned round, watching the camera.
`backs` paints each of the 160 cells once from behind: the head becomes hair (each figure's own hair ramp, a bald crown
for the bald men, caps and bands kept in the nation's colours, long hair down the back), the top becomes the plain back
of the garment in the nation's colour, hands in front of him go, and a seated fan is cut at his seat (no knees or feet
under the seat back). The masks are shared: all 32 nations are the same pixels, so a pixel whose colour changes across
the nations is clothes and one that does not is skin or hair. PFStadium3D.cpp takes rows 8-15 of a 16-row sheet as its
back views as they are."""
import glob, json, os, sys
import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
MAIN = ROOT
# the pack lives in the main checkout (ArtSource is not in every worktree)
for cand in (ROOT, os.path.abspath(os.path.join(ROOT, "..", "..", ".."))):
    if os.path.isdir(os.path.join(cand, "ArtSource", "Owner_1998_2nd", "France98_32_Teams_Crowd_Atlases_and_Sprites")):
        MAIN = cand; break
PACK = os.path.join(MAIN, "ArtSource", "Owner_1998_2nd", "France98_32_Teams_Crowd_Atlases_and_Sprites")
SRC = os.path.join(PACK, "source_size")
WORK = os.path.join(ROOT, "ArtWork", "fans2")
OUT = os.path.join(ROOT, "GameData", "Fans2")
SCALE = 0.2
CW, CH = 64, 80
SEAT_HIP_Y, FEET_Y = 63, 79
NCOL = 40

CODES = {"brazil": "BRA", "scotland": "SCO", "morocco": "MAR", "norway": "NOR", "italy": "ITA", "chile": "CHI", "cameroon": "CMR",
         "austria": "AUT", "france": "FRA", "south-africa": "RSA", "saudi-arabia": "KSA", "denmark": "DEN", "spain": "ESP",
         "nigeria": "NGA", "paraguay": "PAR", "bulgaria": "BUL", "netherlands": "NED", "belgium": "BEL", "south-korea": "KOR",
         "mexico": "MEX", "germany": "GER", "usa": "USA", "yugoslavia": "YUG", "iran": "IRN", "romania": "ROU", "colombia": "COL",
         "england": "ENG", "tunisia": "TUN", "argentina": "ARG", "jamaica": "JAM", "japan": "JPN", "croatia": "CRO"}
NATS = list(CODES.values())

def src_path(nat, pose, k):
    g = glob.glob(os.path.join(SRC, "*", nat, pose, f"{nat}_{pose}_{k:02d}.png"))
    return g[0]

def s2l(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
def l2s(c): return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(np.clip(c, 0, None), 1 / 2.4) - 0.055)

# Legal (round brief: no FIFA, trophy, mascot or sponsor marks): the pack's figures carry a kit maker's mark and a
# crest (figure 9, the replica shirt, seated and standing) and small chest emblems on some jackets and polos. Every
# nation is the same figure, so one rectangle per figure (source pixels, x0, y0, x1, y1) paints them out for all 32,
# filled from the cloth round it before the figure is shrunk. The number 10 on the replica shirt stays.
MARKS = {
    ("seated", 3): [(98, 76, 114, 90)],
    ("seated", 6): [(88, 91, 101, 105)],
    ("seated", 9): [(47, 66, 64, 81), (82, 58, 104, 88)],
    ("standing", 1): [(93, 85, 105, 99)],
    ("standing", 4): [(75, 87, 88, 100)],
    ("standing", 7): [(90, 94, 105, 108)],
    ("standing", 8): [(100, 84, 118, 98)],
    ("standing", 9): [(18, 61, 33, 76), (59, 55, 81, 83)],
}

def paint_out(rgba, key):
    rects = MARKS.get(key)
    if not rects: return rgba
    # onion-peel fill: each hole pixel next to known cloth takes the mean of its known neighbours, ring by ring inward
    H, W = rgba.shape[:2]
    hole = np.zeros((H, W), bool)
    for x0, y0, x1, y1 in rects: hole[y0:y1, x0:x1] = True
    from scipy.ndimage import binary_fill_holes
    body = binary_fill_holes(rgba[..., 3] > 128)
    hole &= body
    known = (rgba[..., 3] > 128) & ~hole
    col = rgba[..., :3].astype(np.float64)
    while hole.any():
        acc = np.zeros((H, W, 3)); n = np.zeros((H, W))
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy == 0 and dx == 0: continue
                k = np.roll(np.roll(known, dy, 0), dx, 1); c = np.roll(np.roll(col, dy, 0), dx, 1)
                acc += c * k[..., None]; n += k
        ring = hole & (n > 0)
        if not ring.any(): break
        col[ring] = acc[ring] / n[ring][:, None]
        known |= ring; hole &= ~ring
    out = rgba.copy(); out[..., :3] = np.clip(col + 0.5, 0, 255).astype(np.uint8)
    out[..., 3] = np.where(body & ~(rgba[..., 3] > 128) & np.any([np.pad(np.ones((y1 - y0, x1 - x0), bool), ((y0, H - y1), (x0, W - x1))) for x0, y0, x1, y1 in rects], 0), 255, out[..., 3])
    return out

def down(path, s=SCALE, key=None):
    """area average in linear light (premultiplied), hard alpha; returns float sRGB HxWx3 and a bool mask"""
    a8 = np.asarray(Image.open(path).convert("RGBA"))
    if key: a8 = paint_out(a8, key)
    a = a8.astype(np.float64) / 255
    H, W = a.shape[:2]; w, h = max(1, round(W * s)), max(1, round(H * s))
    pm = np.concatenate([s2l(a[..., :3]) * a[..., 3:4], a[..., 3:4]], -1)
    o = np.stack([np.asarray(Image.fromarray(pm[..., k].astype(np.float32), "F").resize((w, h), Image.BOX)) for k in range(4)], -1)
    al = o[..., 3]
    rgb = l2s(o[..., :3] / np.maximum(al[..., None], 1e-6))
    # local contrast back: unsharp in sRGB, 3x3, only inside the figure
    m = al > 0.5
    pad = np.pad(rgb, ((1, 1), (1, 1), (0, 0)), mode="edge")
    blur = sum(pad[dy:dy + h, dx:dx + w] for dy in range(3) for dx in range(3)) / 9.0
    rgb = np.clip(rgb + 0.55 * (rgb - blur), 0, 1)
    # a touch more saturation (the average greys the clothes)
    l = rgb.mean(-1, keepdims=True)
    rgb = np.clip(l + (rgb - l) * 1.12, 0, 1)
    return rgb, m

def kmeans(X, k, iters=30, seed=1):
    rng = np.random.default_rng(seed)
    C = X[rng.choice(len(X), k, replace=False)].copy()
    for _ in range(iters):
        d = ((X[:, None, :] - C[None]) ** 2).sum(-1); lab = d.argmin(1)
        for j in range(k):
            sel = X[lab == j]
            if len(sel): C[j] = sel.mean(0)
            else: C[j] = X[rng.integers(len(X))]
    return C

def to_lab(rgb):
    # cheap perceptual space: linear -> approx Lab-like weighting
    l = s2l(rgb)
    Y = 0.2126 * l[..., 0] + 0.7152 * l[..., 1] + 0.0722 * l[..., 2]
    L = np.cbrt(np.maximum(Y, 1e-6))
    return np.stack([L * 1.6, (rgb[..., 0] - rgb[..., 1]) * 0.9, (rgb[..., 1] - rgb[..., 2]) * 0.6, ], -1)

def quantize(rgbs, masks, n=NCOL):
    X = np.concatenate([r[m] for r, m in zip(rgbs, masks)])
    C = kmeans(X, n)
    out = []
    for r, m in zip(rgbs, masks):
        d = ((r[..., None, :] - C[None, None]) ** 2).sum(-1)
        out.append(C[d.argmin(-1)])
    return out, C

def rim(rgb, m):
    """darken the figure's outermost pixels toward a deep shade of themselves (selective outline)"""
    H, W = m.shape
    pad = np.pad(m, 1)
    edge = m & ~(pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:])
    o = rgb.copy()
    o[edge] = o[edge] * 0.55
    return o

def place(rgb, m, pose):
    """into a 64 x 80 cell: standing feet on y 79, seated hips (53 % down the figure) on y 63; centred on x 32"""
    cell = np.zeros((CH, CW, 4), np.uint8)
    h, w = m.shape
    x0 = CW // 2 - w // 2
    y0 = (FEET_Y + 1 - h) if pose == "standing" else int(round(SEAT_HIP_Y - 0.53 * h))
    for y in range(h):
        yy = y0 + y
        if yy < 0 or yy >= CH: continue
        for x in range(w):
            xx = x0 + x
            if 0 <= xx < CW and m[y, x]:
                cell[yy, xx, :3] = np.clip(rgb[y, x] * 255 + 0.5, 0, 255).astype(np.uint8); cell[yy, xx, 3] = 255
    return cell

def idle_nation(nat):
    keys = [("seated", k) for k in range(1, 11)] + [("standing", k) for k in range(1, 11)]
    ds = [down(src_path(nat, p, k), key=(p, k)) for p, k in keys]
    q, C = quantize([d[0] for d in ds], [d[1] for d in ds])
    d = os.path.join(WORK, "idle", nat); os.makedirs(d, exist_ok=True)
    for (p, k), (r, m), qq in zip(keys, ds, q):
        Image.fromarray(place(rim(qq, m), m, p), "RGBA").save(os.path.join(d, f"{p}_{k:02d}.png"))
    np.save(os.path.join(d, "palette.npy"), C)

def cmd_idle(nats):
    for n in nats: idle_nation(n); print(n, flush=True)

# ------------------------------------------------------------------------------------------------ the moving rows
BASE = "TUN"   # Tools/pixellab/produce_fans2.py: the nation whose colours the ten standing figures were animated in
RAW = os.path.join(ROOT, "ArtWork", "raw_fans2")
REACT = ["fan_up", "fan_jump", "fan_fist", "fan_head", "fan_bow", "fan_slump"]
PICKS = os.path.join(RAW, "picks.json")   # {"S02": {"fan_head": "notext/t2/f2", ...}} chosen frames; default the skeleton take 0

def frame_path(k, pose, picks):
    rel = picks.get(f"S{k:02d}", {}).get(pose)
    if rel: return os.path.join(RAW, BASE, f"S{k:02d}", *rel.split("/")) + ".png"
    job = "cheer" if REACT.index(pose) < 3 else "no"
    return os.path.join(RAW, BASE, f"S{k:02d}", job, "t0", pose + ".png")

def load_cell(path):
    return np.asarray(Image.open(path).convert("RGBA")).copy()

def recolor(frame, b_idle, t_idle, rad=2):
    """a frame drawn in BASE's colours -> the target nation's: snap each pixel to the figure's BASE idle colours, then take
    the target's colour at the nearest idle pixel of that colour (within rad), else that colour's usual target colour on
    the figure"""
    bm = b_idle[..., 3] >= 128
    by, bx = np.nonzero(bm)
    bc = b_idle[bm][:, :3].astype(np.int32); tc = t_idle[bm][:, :3]
    pal, inv = np.unique(bc, axis=0, return_inverse=True); inv = inv.ravel()
    from collections import Counter, defaultdict
    band = defaultdict(Counter); glob_ = defaultdict(Counter)
    for i in range(len(inv)):
        t = tuple(tc[i]); band[(inv[i], by[i] // 10)][t] += 1; glob_[inv[i]][t] += 1
    out = np.zeros_like(frame)
    fm = frame[..., 3] >= 128
    fy, fx = np.nonzero(fm)
    fc = frame[fm][:, :3].astype(np.int32)
    d = ((fc[:, None, :] - pal[None]) ** 2).sum(-1); snap = d.argmin(1)
    for (y, x, s) in zip(fy, fx, snap):
        sel = (inv == s) & (np.abs(by - y) <= rad) & (np.abs(bx - x) <= rad)
        if sel.any():
            j = np.nonzero(sel)[0]; jj = j[((by[j] - y) ** 2 + (bx[j] - x) ** 2).argmin()]
            col = tc[jj]
        else: col = glob_[s].most_common(1)[0][0]   # a moved arm: what that colour mostly is on him (a band would mix in hair)
        out[y, x, :3] = col; out[y, x, 3] = 255
    return out

def slot_figs(i):
    return i % 10 + 1, (i * 3 + i // 10) % 10 + 1   # standing figure, seated figure

def sheet(nat, picks, cache):
    sh = np.zeros((CH * 8, CW * 20, 4), np.uint8)
    for i in range(20):
        ks, kz = slot_figs(i)
        sh[0:CH, i * CW:(i + 1) * CW] = load_cell(os.path.join(WORK, "idle", nat, f"seated_{kz:02d}.png"))
        t_idle = load_cell(os.path.join(WORK, "idle", nat, f"standing_{ks:02d}.png"))
        sh[CH:2 * CH, i * CW:(i + 1) * CW] = t_idle
        b_idle = load_cell(os.path.join(WORK, "idle", BASE, f"standing_{ks:02d}.png"))
        for r, pose in enumerate(REACT):
            key = (nat, ks, pose)
            if key not in cache:
                p = frame_path(ks, pose, picks)
                if not os.path.exists(p): cache[key] = t_idle; continue
                fr = np.asarray(Image.open(p).convert("RGBA").crop((16, 8, 16 + CW, 8 + CH))).copy()
                fr[..., 3] = np.where(fr[..., 3] >= 128, 255, 0)
                # the fan alone: animate-with-text sometimes draws a ball or letters over his head
                from scipy.ndimage import label
                lab, nl = label(fr[..., 3] > 0, structure=np.ones((3, 3)))
                if nl > 1:
                    big = np.bincount(lab.ravel())[1:].argmax() + 1
                    fr[lab != big] = 0
                cache[key] = fr if nat == BASE else recolor(fr, b_idle, t_idle)
            sh[(2 + r) * CH:(3 + r) * CH, i * CW:(i + 1) * CW] = cache[key]
    return sh

def cmd_sheets(nats):
    picks = json.load(open(PICKS)) if os.path.exists(PICKS) else {}
    os.makedirs(OUT, exist_ok=True)
    slug = {v: k for k, v in CODES.items()}
    for n in nats:
        cache = {}
        Image.fromarray(sheet(n, picks, cache), "RGBA").save(os.path.join(OUT, slug[n] + ".png"), optimize=True)
        print(n, flush=True)
    cmd_backs()   # the back views (rows 8-15) come from all 32 nations' fronts: the game needs them (PFStadium3D.cpp)

def cmd_contact(out, back=False):
    """all 32 nations: per nation its 10 seated, 10 standing, the 3 cheer and 3 "no!" frames of one fan, 2 nations a line
    (back: the same cells seen from behind, rows 8-15)"""
    from PIL import ImageDraw
    slug = {v: k for k, v in CODES.items()}
    cw = 36; ncell = 10 + 10 + 6
    strip_w = ncell * cw + 8
    W = strip_w * 2; Hn = CH + 14
    im = Image.new("RGBA", (W, Hn * 16 + 4), (58, 62, 70, 255))
    d = ImageDraw.Draw(im)
    for idx, n in enumerate(NATS):
        sh = Image.open(os.path.join(OUT, slug[n] + ".png")).convert("RGBA")
        ox = (idx % 2) * strip_w + 4; oy = (idx // 2) * Hn + 2
        d.text((ox, oy), f"{n}  {slug[n]}", fill=(250, 220, 120, 255))
        cells = [(j, 0) for j in range(10)] + [(j, 1) for j in range(10)] + [(2, r) for r in range(2, 8)]
        for c, (f, r) in enumerate(cells):
            if back: r += 8
            cell = sh.crop((f * CW + (CW - cw) // 2, r * CH, f * CW + (CW - cw) // 2 + cw, (r + 1) * CH))
            im.alpha_composite(cell, (ox + c * cw, oy + 12))
    im.save(out)

# ------------------------------------------------------------------------------------------------ the back views
from scipy.ndimage import label, binary_dilation
VAR_T = 90   # a pixel whose colour moves more than this across the nations is clothes (skin moves a little with each palette)
BACK0 = 8    # rows 8-15 of a sheet: rows 0-7 seen from behind

def load_fronts():
    """the 32 sheets' front rows (0-7), stacked: names, N x 640 x 1280 x 4"""
    fs = sorted(glob.glob(os.path.join(OUT, "*.png")))
    A = np.stack([np.asarray(Image.open(f).convert("RGBA"))[:CH * BACK0] for f in fs]).astype(np.int32)
    return [os.path.splitext(os.path.basename(f))[0] for f in fs], A

def cells(a, s, r): return a[..., r * CH:(r + 1) * CH, s * CW:(s + 1) * CW, :] if a.ndim == 4 else a[r * CH:(r + 1) * CH, s * CW:(s + 1) * CW]

def lum(c): return c[..., 0] * 0.3 + c[..., 1] * 0.59 + c[..., 2] * 0.11

def skinish(c):
    c = c.astype(np.float64); r, g, b = c[..., 0], c[..., 1], c[..., 2]
    mx = c.max(-1); mn = c.min(-1); s = (mx - mn) / np.maximum(mx, 1)
    return (r > g) & (g >= b) & (r - b > 35) & (mx > 70) & (s > 0.18) & (s < 0.8)

def shift(m, dx, dy):
    o = np.zeros_like(m)
    H, W = m.shape[:2]
    ys, yd = (slice(0, H - dy), slice(dy, H)) if dy >= 0 else (slice(-dy, H), slice(0, H + dy))
    xs, xd = (slice(0, W - dx), slice(dx, W)) if dx >= 0 else (slice(-dx, W), slice(0, W + dx))
    o[yd, xd] = m[ys, xs]
    return o

# the back of each figure's head (hair and skin are the same in every nation): a hair ramp, dark to light, and whether
# his crown is bald (skin on top, the ramp as the fringe round the back)
BROWN = [(43, 18, 8), (74, 42, 19), (116, 57, 40), (156, 81, 54)]
DARK = [(6, 4, 4), (24, 10, 4), (43, 18, 8), (74, 42, 19)]
GINGER = [(96, 48, 30), (150, 82, 52), (198, 116, 76), (230, 148, 100)]   # the strawberry-blonde curls (standing 5, seated 2)
GREY = [(87, 75, 85), (130, 118, 122), (172, 158, 160), (209, 196, 198)]
WHITE = [(130, 122, 126), (178, 168, 172), (214, 204, 208), (240, 232, 234)]
HAIR = {
    ("standing", 1): (BROWN, False), ("standing", 2): (BROWN, False), ("standing", 3): (GREY, True), ("standing", 4): (BROWN, False),
    ("standing", 5): (GINGER, False), ("standing", 6): (DARK, False), ("standing", 7): (DARK, False), ("standing", 8): (WHITE, True),
    ("standing", 9): (BROWN, False), ("standing", 10): (DARK, False),
    ("seated", 1): (BROWN, False), ("seated", 2): (GINGER, False), ("seated", 3): (GREY, True), ("seated", 4): (GREY, False),
    ("seated", 5): (GREY, False), ("seated", 6): (DARK, False), ("seated", 7): (BROWN, False), ("seated", 8): (GREY, False),
    ("seated", 9): (BROWN, False), ("seated", 10): (DARK, False),
}

# who wears something on his head (a cap, a band: it shows from behind too, in his nation's colours), and how far long hair
# falls down his back (rows under the head)
HEADWEAR = {("standing", 4), ("standing", 7), ("standing", 10), ("seated", 2), ("seated", 8), ("seated", 10)}
LONG_HAIR = {("standing", 2): 7, ("standing", 5): 2, ("standing", 10): 5, ("seated", 2): 4, ("seated", 7): 4, ("seated", 10): 4}

def figure_of(s, r):
    return ("seated", (s * 3 + s // 10) % 10 + 1) if r == 0 else ("standing", s % 10 + 1)

class Fig:
    """the shared (all-nation) layout of one cell: masks for the head, torso and what goes"""

def idle_layout(op, var, seated):
    ys = np.nonzero(op.any(1))[0]; ytop = int(ys[0])
    v = var.sum(1)
    ysh = next((y for y in range(ytop + 5, ytop + 20) if v[y] >= 5), ytop + 11)
    xs = np.nonzero(op[ytop + 1:ytop + 7].any(0))[0]
    hx0, hx1 = int(xs[0]), int(xs[-1])
    return ytop, ysh, hx0, hx1

def waist_row(c, op, ysh, seated):
    """the first row under the chest where the middle is the trousers' colour"""
    if seated:
        ref = c[60, 24:40][op[60, 24:40]]
    else:
        ref = c[70, 22:42][op[70, 22:42]]
    if len(ref) == 0: return 60 if seated else 50
    tr = np.median(ref, 0)
    cx = int(round(np.nonzero(op[ysh + 4])[0].mean())) if op[ysh + 4].any() else 32
    for y in range(ysh + 8, 76):
        band = c[y, cx - 3:cx + 4]; m = op[y, cx - 3:cx + 4]
        if m.sum() < 4: continue
        d = np.abs(band[m] - tr).sum(-1)
        if (d < 60).mean() >= 0.6: return y
    return 60 if seated else 50

def match_head(base_idle, frame, hmask, rng=(-4, 4), rngy=(-8, 4)):
    best = None
    hy, hx = np.nonzero(hmask)
    ref = base_idle[hy, hx, :3]
    for dy in range(rngy[0], rngy[1] + 1):
        for dx in range(rng[0], rng[1] + 1):
            y = hy + dy; x = hx + dx
            ok = (y >= 0) & (y < CH) & (x >= 0) & (x < CW)
            if ok.sum() < len(hy) * 0.8: continue
            f = frame[np.clip(y, 0, CH - 1), np.clip(x, 0, CW - 1)]
            d = np.abs(f[..., :3] - ref).sum(-1) * (f[..., 3] >= 128) + 400 * (f[..., 3] < 128)
            sc = d[ok].mean() + 3 * (abs(dx) + abs(dy)) * 0.5
            if best is None or sc < best[0]: best = (sc, dx, dy)
    return best[1], best[2]

def ramp_from(cols):
    """a garment / hair ramp: colours sorted by luminance"""
    cols = np.asarray(cols, np.float64)
    if len(cols) == 0: return np.array([[80, 80, 80]], np.float64)
    o = np.argsort(lum(cols)); return cols[o]

def ramp_at(ramp, t):
    t = np.clip(t, 0, 1)
    i = np.clip((t * (len(ramp) - 1)).round().astype(int), 0, len(ramp) - 1)
    return ramp[i]

def edge_of(m):
    p = np.pad(m, 1)
    return m & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])

def hedge_of(m):
    p = np.pad(m, ((0, 0), (1, 1)))
    return m & ~(p[:, :-2] & p[:, 2:])

def grow(mask, allow, box, it=2):
    y0, y1, x0, x1 = box
    lim = np.zeros_like(mask); lim[max(0, y0):y1, max(0, x0):x1] = True
    for _ in range(it):
        mask = mask | (binary_dilation(mask, np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]], bool)) & allow & lim)
    return mask

def layout(A, base, s, r):
    """the shared masks of cell (slot s, row r)"""
    seated = r == 0
    ir = 0 if seated else 1
    opI = cells(A[0, ..., 3], s, ir) >= 128
    medI = np.median(cells(A[..., :3], s, ir), 0)
    varI = (np.percentile(np.abs(cells(A[..., :3], s, ir) - medI).sum(-1), 80, axis=0) > VAR_T) & opI
    ytop, ysh, hx0, hx1 = idle_layout(opI, varI, seated)
    Hidle = np.zeros_like(opI); Hidle[ytop:ysh, max(0, hx0 - 1):hx1 + 2] = True; Hidle &= opI
    op = cells(A[0, ..., 3], s, r) >= 128
    med = np.median(cells(A[..., :3], s, r), 0)
    var = (np.percentile(np.abs(cells(A[..., :3], s, r) - med).sum(-1), 80, axis=0) > VAR_T) & op
    bI = cells(base, s, ir); bF = cells(base, s, r)
    dx, dy = (0, 0) if r == ir else match_head(bI, bF, Hidle)
    H = shift(Hidle, dx, dy) & op
    hy, hx = np.nonzero(H)
    if len(hy):
        H = grow(H, op & ~var, (hy.min() - 1, hy.max() + 1, hx.min() - 1, hx.max() + 2))
    acc = shift(Hidle & varI, dx, dy) & H
    acc[ytop + dy + int((ysh - ytop) * 0.55):, :] = False   # caps and bands only at the top of the head
    if figure_of(s, r) not in HEADWEAR: acc[:] = False
    lab, n = label(acc, structure=np.ones((3, 3)))
    for k in range(1, n + 1):
        if (lab == k).sum() < 5: acc[lab == k] = False          # a speck of colour is not a cap
    L = Fig()
    L.seated, L.ir, L.op, L.var, L.med = seated, ir, op, var, med
    L.H, L.acc, L.dx, L.dy = H, acc, dx, dy
    L.ytop, L.ysh, L.hx0, L.hx1 = ytop + dy, ysh + dy, hx0 + dx, hx1 + dx
    L.opI, L.varI, L.HI, L.ytopI, L.yshI = opI, varI, Hidle, ytop, ysh
    # the torso's middle
    ch = np.nonzero(op[min(L.ysh + 6, CH - 1)])[0]
    L.cx = int(round((ch[0] + ch[-1]) / 2)) if len(ch) else 32
    L.hw = max(4, (ch[-1] - ch[0]) // 2) if len(ch) else 8
    # the waist: where his top ends (the clothes in the nation's colours stop across the middle of him) or his trousers start
    wt = waist_row(bF[..., :3], op, L.ysh, seated)
    bw = max(3, int(L.hw * 0.8)); wv = wt
    for y in range(L.ysh + 6, min(wt, CH - 2)):
        f0 = var[y, L.cx - bw:L.cx + bw + 1].mean(); f1 = var[y + 1, L.cx - bw:L.cx + bw + 1].mean()
        if f0 < 0.4 and f1 < 0.4: wv = y; break
    L.waist = min(wt, wv)
    L.skin = skinish(med) & op & ~var
    # standing figure 10 is bare-chested under his crossed straps: his back looks like his front, only his face goes
    L.keep_torso = (not seated) and s % 10 == 9
    L.fig = figure_of(s, r)
    rows = np.zeros_like(op); rows[L.ysh:L.waist] = True
    L.T = op & rows & ~H
    # skin in the torso: arms at his sides stay (they touch the outside), hands in front of him go
    lab, n = label(L.skin & L.T, structure=np.ones((3, 3)))
    he = hedge_of(op)
    outer = np.zeros_like(op)
    for y in range(CH):
        xs = np.nonzero(op[y])[0]
        if len(xs): outer[y, xs[0]] = outer[y, xs[-1]] = True
    L.hide = np.zeros_like(op)
    xs_ = np.arange(CW)[None, :].repeat(CH, 0)
    if not L.keep_torso: L.hide |= L.skin & L.T & (np.abs(xs_ - L.cx) <= 0.62 * L.hw)   # whatever skin is in front of his chest
    for k in range(1, n + 1):
        cm = lab == k
        mx = np.nonzero(cm)[1].mean()
        if not (cm & he).any() or (abs(mx - L.cx) < 0.6 * L.hw and not (cm & outer).any()): L.hide |= cm
    # under the waist: hands in front (pockets, knees) for the standing
    lab, n = label(L.skin & op & ~rows & ~H, structure=np.ones((3, 3)))
    L.hideLow = np.zeros_like(op)
    for k in range(1, n + 1):
        cm = lab == k
        ys = np.nonzero(cm)[0]
        mx = np.nonzero(cm)[1].mean()
        if ys.min() >= L.waist - 3 and (not (cm & he).any() or (abs(mx - L.cx) < 0.75 * L.hw and not (cm & outer).any())): L.hideLow |= cm
    # under the waist: a scarf's ends hanging down his front (narrow runs of his colours inside his outline)
    if not seated:
        for y in range(L.waist, CH):
            x = 0
            while x < CW:
                if var[y, x]:
                    x0 = x
                    while x < CW and var[y, x]: x += 1
                    x1 = x - 1
                    enclosed = x0 > 0 and x1 < CW - 1 and op[y, x0 - 1] and op[y, x1 + 1] and not outer[y, x0 - 1] and not outer[y, x1 + 1]
                    if x1 - x0 + 1 <= 6 and enclosed and abs((x0 + x1) / 2 - L.cx) < 0.75 * L.hw and not L.keep_torso: L.hideLow[y, x0:x1 + 1] = True
                else: x += 1
    return L

def colours(L, idle):
    """this nation's hair, skin and garment colours for the figure, from his idle cell"""
    c = idle[..., :3].astype(np.float64)
    HI, opI, varI = L.HI, L.opI, L.varI
    ytop, ysh = L.ytopI, L.yshI
    hh = max(1, ysh - ytop)
    inner = HI & ~edge_of(opI)
    ring = np.zeros_like(HI)
    for y in range(ytop, ytop + int(hh * 0.6) + 1):
        xs = np.nonzero(inner[y])[0]
        if len(xs): ring[y, xs[:2]] = True; ring[y, xs[-2:]] = True
    for x in range(CW):
        ys = np.nonzero(inner[:, x])[0]
        if len(ys): ring[ys[:2], x] = True
    ring &= ~varI
    cx = int(round(np.nonzero(HI.any(0))[0].mean()))
    face = np.zeros_like(HI); face[ytop + int(hh * 0.35):ytop + int(hh * 0.75), cx - 2:cx + 3] = True; face &= inner & ~varI
    skin = np.median(c[face], 0) if face.any() else np.array([220., 170, 130])
    ramp, bald = HAIR[L.fig]
    hair = np.array(ramp, np.float64)
    if face.any():
        fcs = c[face]; skin = fcs[np.argsort(lum(fcs))][int(len(fcs) * 0.7)]   # a lit tone of his skin for a bald crown
    # garment: the clothes on his shoulders and sleeves (the outside of the chest), else all his clothes
    T = opI.copy(); T[:ysh] = False; T[min(CH, ysh + 10):] = False
    ch = np.nonzero(opI[min(ysh + 5, CH - 1)])[0]
    gcx = (ch[0] + ch[-1]) / 2 if len(ch) else 32; ghw = max(4, (ch[-1] - ch[0]) / 2) if len(ch) else 8
    xs = np.arange(CW)[None, :].repeat(CH, 0)
    cloth = T & varI & ~edge_of(opI) & ~skinish(c) & (lum(c) > 20)
    if cloth.sum() < 6: cloth = T & varI & ~edge_of(opI)
    if cloth.sum() < 4: cloth = T & ~edge_of(opI)
    outer = cloth & (np.abs(xs - gcx) >= ghw * 0.4)
    g = c[outer] if outer.sum() >= 8 else c[cloth]
    # the garment's own colour family: drop pixels far from its main colour (a stripe, a scarf)
    if len(g) >= 6:
        q = (g // 32).astype(int); key = q[:, 0] * 64 + q[:, 1] * 8 + q[:, 2]
        vals, cnt = np.unique(key, return_counts=True); main = vals[cnt.argmax()]
        mc = g[key == main].mean(0)
        hue = lambda a: a / np.maximum(a.sum(-1, keepdims=True), 1)
        keep = np.abs(hue(g) - hue(mc)).sum(-1) < 0.12
        if keep.sum() >= 4: g = g[keep]
    return ramp_from(hair), skin, bald, ramp_from(g)

def back_cell(L, cell, idle):
    c = cell.astype(np.float64)
    out = c.copy()
    op = L.op
    hair, skin, bald, garm = colours(L, idle)
    edge = edge_of(op)
    # the back of his head
    H = L.H & ~L.acc
    hy, hx = np.nonzero(L.H)
    if len(hy):
        y0, y1 = hy.min(), hy.max(); x0, x1 = hx.min(), hx.max()
        h = max(1, y1 - y0); w = max(1, x1 - x0)
        ol = lum(c); olm = ol[H].mean() if H.any() else 0; ols = ol[H].std() + 1 if H.any() else 1
        for y, x in zip(*np.nonzero(H)):
            fy = (y - y0) / h; fx = (x - x0) / w
            if bald and fy < 0.42:
                k = 1.06 - 0.25 * fy - 0.12 * fx
                col = skin * k
            else:
                nz = ((x * 73856093) ^ (y * 19349663) ^ 0x5bd1) % 7 / 6.0 - 0.5   # a fixed grain, nothing of his face
                t = 0.64 - 0.45 * fy + 0.18 * (0.5 - fx) + 0.10 * nz
                if y == y1: t -= 0.15
                col = ramp_at(hair, t)
            if edge[y, x]: col = col * 0.62
            out[y, x, :3] = col
    # the back of his top
    T = (L.T | L.hide) & ~L.H
    if T.any():
        ol = lum(c); vals = ol[T]
        order = np.argsort(np.argsort(vals)); p = order / max(1, len(vals) - 1)
        ys, xs = np.nonzero(T)
        for (y, x, pp) in zip(ys, xs, p):
            # the back of a jacket is plain: a little of his folds, the light from the upper left, a fixed grain - nothing
            # of what is on his front (a zip, a scarf, a shirt under the jacket, his hands)
            nz = ((x * 83492791) ^ (y * 2654435761) ^ 0x1f3d) % 5 / 4.0 - 0.5
            fy = (y - L.ysh) / max(1, L.waist - L.ysh)
            t = 0.50 + (pp - 0.5) * 0.16 + 0.10 * np.clip((L.cx - x) / L.hw, -1, 1) + 0.10 * (0.5 - fy) + 0.05 * nz
            if y <= L.ysh: t -= 0.18          # his collar under the hair
            if L.skin[y, x] and not L.hide[y, x] and not L.var[y, x] and abs(x - L.cx) > 0.75 * L.hw: continue   # bare arms at his sides
            if L.keep_torso and not L.hide[y, x]: continue
            col = ramp_at(garm, t)
            if edge[y, x]: col = col * 0.6
            out[y, x, :3] = col
    # long hair falls down his back
    K = LONG_HAIR.get(L.fig, 0)
    if K and len(hy):
        x0h, x1h = L.hx0, L.hx1
        yb = hy.max() + 1
        for y in range(yb, min(CH, yb + K)):
            fy = (y - yb + 1) / (K + 1)
            inset = int(round(fy * fy * (x1h - x0h) * 0.35))   # a rounded end
            for x in range(x0h + inset, x1h - inset + 1):
                if not op[y, x] or x < 0 or x >= CW: continue
                nz = ((x * 73856093) ^ (y * 19349663) ^ 0x5bd1) % 7 / 6.0 - 0.5
                t = 0.42 - 0.25 * fy + 0.18 * (0.5 - (x - x0h) / max(1, x1h - x0h)) + 0.10 * nz
                col = ramp_at(hair, t)
                if edge[y, x] or x in (x0h + inset, x1h - inset) or y == yb + K - 1: col = col * 0.7
                out[y, x, :3] = col
    # hands in front of his legs: the colour round them
    if L.hideLow.any():
        m = L.hideLow.copy()
        known = op & ~m
        for _ in range(6):
            if not m.any(): break
            acc = np.zeros(c.shape[:2] + (3,)); n = np.zeros(c.shape[:2])
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx == 0 and dy == 0: continue
                    k = np.roll(np.roll(known, dy, 0), dx, 1); cc = np.roll(np.roll(out[..., :3], dy, 0), dx, 1)
                    acc += cc * k[..., None]; n += k
            ring = m & (n > 0)
            out[ring, :3] = acc[ring] / n[ring][:, None]
            known |= ring; m &= ~ring
    a = op.copy()
    if L.seated:
        # sat down, seen from behind: his back down to the seat, nothing of his knees, hands or feet
        core = np.zeros_like(op)
        y0 = L.waist
        hwc = max(4, int(L.hw * 0.78))
        for y in range(y0, SEAT_HIP_Y + 3):
            core[y, L.cx - hwc:L.cx + hwc + 1] = True
        a[y0:] = False
        a |= core
        for y in range(y0, SEAT_HIP_Y + 3):
            for x in range(L.cx - hwc, L.cx + hwc + 1):
                fy = (y - y0) / max(1, SEAT_HIP_Y + 2 - y0)
                t = 0.42 - 0.3 * fy + 0.16 * np.clip((L.cx - x) / L.hw, -1, 1) * 0.6
                col = ramp_at(garm, t) if y < SEAT_HIP_Y + 1 else np.array([40., 38, 44])
                if x in (L.cx - hwc, L.cx + hwc): col = col * 0.6
                out[y, x, :3] = col
    out[..., 3] = np.where(a, 255, 0)
    out[~a, :3] = 0
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)

def back_sheets(names, A):
    slug = {v: k for k, v in CODES.items()}
    base = A[names.index(slug[BASE])]
    Ls = {(s, r): layout(A, base, s, r) for s in range(20) for r in range(8)}
    for ni, n in enumerate(names):
        sh = A[ni].astype(np.uint8)
        back = np.zeros_like(sh)
        for s in range(20):
            for r in range(8):
                L = Ls[(s, r)]
                back[r * CH:(r + 1) * CH, s * CW:(s + 1) * CW] = back_cell(L, cells(sh, s, r), cells(sh, s, L.ir))
        yield n, np.concatenate([sh, back], 0)

def cmd_backs():
    names, A = load_fronts()
    for n, full in back_sheets(names, A):
        Image.fromarray(full, "RGBA").save(os.path.join(OUT, n + ".png"), optimize=True)
        print(n, flush=True)

def face_of(I):
    """an idle cell's head box (the top 13 rows of the figure, the head's width) and his face in it (the skin-coloured
    pixels from 5 rows under the top down - under a cap or band - in the middle of the head: not the hair round it)"""
    o = I[..., 3] >= 128
    ys = np.nonzero(o.any(1))[0]
    top = int(ys[0])
    xs = np.nonzero(o[top + 1:top + 8].any(0))[0]
    x0, x1 = int(xs[0]), int(xs[-1])
    box = np.zeros_like(o); box[top:top + 13, max(0, x0 - 1):x1 + 2] = True; box &= o
    mid = (x0 + x1) / 2.0; hw = max(2.0, (x1 - x0) * 0.32)
    face = box & ~edge_of(o) & skinish(I[..., :3]) & (np.abs(np.arange(CW)[None, :] - mid) <= hw)
    face[:top + 5] = False
    return box, face

def find_head(I, F, box):
    """where his idle head is in a moving frame F (arms up, head down): the offset that matches it best"""
    hy, hx = np.nonzero(box); ref = I[hy, hx, :3].astype(np.int32)
    best = None
    for dy in range(-8, 5):
        for dx in range(-4, 5):
            y = hy + dy; x = hx + dx
            ok = (y >= 0) & (y < CH) & (x >= 0) & (x < CW)
            if ok.sum() < len(hy) * 0.8: continue
            f = F[np.clip(y, 0, CH - 1), np.clip(x, 0, CW - 1)].astype(np.int32)
            d = np.where(f[..., 3] >= 128, np.abs(f[..., :3] - ref).sum(-1), 400)
            sc = d[ok].mean() + 1.5 * (abs(dx) + abs(dy))
            if best is None or sc < best[0]: best = (sc, dx, dy)
    return best[1], best[2]

def check_sheet(full):
    """what the game's self test checks too (FPFStadium3D::CrowdFacingAudit): the back rows are there, the face of every
    front cell is gone from its back cell (his idle face found in the frame, where most of it shows: at least 3 in 4 of
    its pixels changed), and
    a seated fan seen from behind has nothing under his seat (no pixel at y >= 66). Returns a list of problems."""
    bad = []
    if full.shape[0] < CH * 16: return ["no back rows (%d px tall)" % full.shape[0]]
    for s in range(20):
        for r in range(8):
            I = cells(full, s, 0 if r == 0 else 1).astype(np.int32)
            F = cells(full, s, r).astype(np.int32); B = cells(full, s, BACK0 + r).astype(np.int32)
            bo = B[..., 3] >= 128
            if not bo.any(): bad.append(f"slot {s} row {r}: empty back cell"); continue
            box, face = face_of(I)
            dx, dy = (0, 0) if r <= 1 else find_head(I, F, box)
            n = ch = 0
            for y, x in zip(*np.nonzero(face)):
                yy, xx = y + dy, x + dx
                if not (0 <= yy < CH and 0 <= xx < CW) or F[yy, xx, 3] < 128 or np.abs(F[yy, xx, :3] - I[y, x, :3]).sum() >= 48: continue
                n += 1
                ch += (not bo[yy, xx]) or np.abs(B[yy, xx, :3] - F[yy, xx, :3]).sum() > 24
            if n >= max(12, 0.4 * face.sum()) and ch < 0.75 * n: bad.append(f"slot {s} row {r}: face {ch / n:.0%} changed")
            if r == 0 and bo[SEAT_HIP_Y + 3:].any(): bad.append(f"slot {s} row 0: below the seat")
    return bad

def cmd_check():
    nbad = 0
    for f in sorted(glob.glob(os.path.join(OUT, "*.png"))):
        bad = check_sheet(np.asarray(Image.open(f).convert("RGBA")))
        nbad += len(bad)
        for b in bad[:6]: print(os.path.basename(f), b)
    print("fans2 back views:", nbad, "problems")
    return nbad

if __name__ == "__main__":
    c = sys.argv[1] if len(sys.argv) > 1 else "idle"
    if c == "idle": cmd_idle(sys.argv[2:] or NATS)
    elif c == "sheets": cmd_sheets(sys.argv[2:] or NATS)
    elif c == "backs": cmd_backs()
    elif c == "check": sys.exit(1 if cmd_check() else 0)
    elif c == "contact": cmd_contact(sys.argv[2], len(sys.argv) > 3 and sys.argv[3] == "back")
