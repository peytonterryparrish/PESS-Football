"""v0.17 candidate (-pffans2): the owner's France 98 supporters, pixelized into our crowd sheets.

  python -I Tools/coupe/fans2.py idle              # 640 stills -> ArtWork/fans2/idle/<NAT>/<pose>_<nn>.png (64 x 80 cells)
  python -I Tools/coupe/fans2.py sheets            # + the PixelLab cheer / "no!" frames -> GameData/Fans2/<slug>.png
  python -I Tools/coupe/fans2.py contact <out.png> # all 32 nations on one sheet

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
pixels."""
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

def cmd_contact(out):
    """all 32 nations: per nation its 10 seated, 10 standing, the 3 cheer and 3 "no!" frames of one fan, 2 nations a line"""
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
            cell = sh.crop((f * CW + (CW - cw) // 2, r * CH, f * CW + (CW - cw) // 2 + cw, (r + 1) * CH))
            im.alpha_composite(cell, (ox + c * cw, oy + 12))
    im.save(out)

if __name__ == "__main__":
    c = sys.argv[1] if len(sys.argv) > 1 else "idle"
    if c == "idle": cmd_idle(sys.argv[2:] or NATS)
    elif c == "sheets": cmd_sheets(sys.argv[2:] or NATS)
    elif c == "contact": cmd_contact(sys.argv[2])
