"""v0.17 heads (-pfheads; off until the owner approves it). Owner (2026-12-05): "draw a bunch of new heads ... and then you
just attach them to the animations, because really all it is just new heads. All the arms and the legs and the cleats all
stay the same, and the jerseys change per team".

  python -I Tools/coupe/heads.py anchors [role ...]   every drawing's head anchor + the erase ops (W98A/<role>_heads.json, _hdops.png)
  python -I Tools/coupe/heads.py library             the head atlas from the picked PixelLab drawings (W98A/heads.png, heads.json)
  python -I Tools/coupe/heads.py check               asserts (kit / boots untouched, ops only on head pixels)

System (why: one shared body atlas per role stays as it is; a head is drawn once per type and facing, not per frame):
- Anchor: the France base figure's head (ArtWork/heads/base/<role>/<dir>.png, the figure every approved take was drawn
  from) at match scale is matched against every drawing's drawn head (cv2 template match over the 8 facings x rotation),
  giving the facing, the tilt and the neck point (where the head meets the collar) of the head in that drawing.
- Erase: the drawn head's pixels (the atlas's head mask, inside the matched head) are cleared; those under the collar line
  (hair over the shoulders) take the colour of the body pixel below them. Stored as an op map (<role>_hdops.png: R = op
  1 clear / 2 copy, G/B = source offset + 128) applied in the game to the recoloured atlas and its look map, so kit, UV and
  part maps are never touched and one atlas still serves 32 nations.
- Draw: a head type's sprite for the anchor's facing, pre-rotated to the nearest 15 degrees (Lanczos at the drawing scale),
  is drawn at the neck point: its upper part before the body (the drawn neck, collar, raised arms and hands stay in front of
  it), its hanging hair (ponytails, dreads, long hair below the collar line) after the body.
"""
import os, sys, json, math
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
W98A = os.path.join(ROOT, "GameData", "Sprites", "W98A")
HEADS_ART = os.path.join(ROOT, "ArtWork", "heads")
DIRS8 = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]
MIRROR = {"south": "south", "north": "north", "east": "west", "west": "east", "north-east": "north-west", "north-west": "north-east",
          "south-east": "south-west", "south-west": "south-east"}
SCALE = 0.75
ANG_STEP = 15                       # head atlas: pre-rotated every 15 degrees
ANGLES = list(range(-180, 180, ANG_STEP))
ROLE_BASE = {"player": "player", "keeper": "keeper", "keeper_back": "keeper"}


# ---------------------------------------------------------------------------------------------------------------------
# colour classes on 8-bit RGB arrays
def hsv(a):
    rgb = a[..., :3].astype(np.float32) / 255.
    mx, mn = rgb.max(-1), rgb.min(-1); d = mx - mn + 1e-6
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60
    return h, (mx - mn), (mx + mn) / 2


def is_skin(a):
    h, ch, l = hsv(a)
    return (a[..., 3] > 0) & (h >= 8) & (h <= 40) & (ch > .12) & (l > .30) & (l < .85)


def is_kit(a, kind="blue"):
    """jersey / collar of the base figures: France blue (player) or keeper yellow, and the white collar"""
    r, g, b = [a[..., k].astype(int) for k in range(3)]
    op = a[..., 3] > 0
    mx, mn = np.maximum(np.maximum(r, g), b), np.minimum(np.minimum(r, g), b)
    blue = (b > r + 30) & (b > g + 10)
    if kind == "blue": body = blue
    else:
        h, ch, l = hsv(a); body = blue | ((h >= 42) & (h <= 75) & (ch > .3))
    white = (mn > 190) & (mx - mn < 45)
    return op & body, op & white


def down(rgba):
    """build_anims' scale step: premultiplied Lanczos to 0.75 of a full canvas (so a head is filtered as the takes were)"""
    a = rgba.astype(np.float32); al = a[..., 3:4] / 255.
    H, W = a.shape[:2]; w2, h2 = round(W * SCALE), round(H * SCALE)
    ch = [np.asarray(Image.fromarray(np.clip(a[..., k] * (al[..., 0] if k < 3 else 1), 0, 255).astype(np.uint8)).resize((w2, h2), Image.LANCZOS), np.float32) for k in range(4)]
    al2 = np.clip(ch[3], 0, 255); out = np.zeros((h2, w2, 4), np.uint8)
    for k in range(3): out[..., k] = np.clip(ch[k] / np.maximum(al2, 1) * 255, 0, 255).astype(np.uint8)
    out[..., 3] = np.where(al2 > 6, al2, 0).astype(np.uint8); out[out[..., 3] == 0, :3] = 0
    return out


def split_head(fig, kind="blue"):
    """a standing figure on the 256 canvas -> (upper, lower, P): upper = the head and neck above the collar line, lower =
    hair hanging below it (ponytails, dreads, long hair), P = the neck point (x, y) on the collar line"""
    from scipy.ndimage import label, binary_dilation
    a = fig; op = a[..., 3] > 100
    ys, xs = np.nonzero(op); top = ys.min()
    body, white = is_kit(a, kind); skin = is_skin(a)
    kit = body | white
    # the jersey's first row: 6+ jersey pixels in it and in each of the 3 rows below
    cnt = body.sum(1); yj = None
    for y in range(top + 6, a.shape[0] - 4):
        if all(cnt[y + k] >= 6 for k in range(4)): yj = y; break
    if yj is None: raise ValueError("no jersey")
    jx = np.nonzero(body[yj:yj + 10].any(0))[0]; cx = int(round((jx.min() + jx.max()) / 2))
    # the collar line: up from the jersey over the white collar rows next to the neck
    yc = yj
    while yc - 1 > top and white[yc - 1, cx - 9:cx + 10].sum() >= 2: yc -= 1
    nk = np.nonzero(skin[yc - 2, cx - 8:cx + 9])[0]
    px = float(cx - 8 + nk.mean() + .5) if len(nk) else float(cx + .5)
    upper = op.copy(); upper[yc:] = False; upper &= ~kit
    lab, n = label(upper, structure=np.ones((3, 3)))
    if n > 1:   # keep what touches the head (drop a raised shoulder fleck)
        keep = np.zeros(n + 1, bool); keep[np.unique(lab[top:top + 6][op[top:top + 6]])] = True
        hl = lab[yc - 1]; keep[np.unique(hl[hl > 0])] = True; keep[0] = False
        sizes = np.bincount(lab.ravel(), minlength=n + 1); keep |= sizes > 40; keep[0] = False
        upper = keep[lab]
    # hanging hair: not kit, not skin, joined to the head, the colours of the head's own hair
    hair_up = upper & ~skin
    cols = a[hair_up][:, :3].astype(int)
    lower = np.zeros_like(op)
    if len(cols):
        cand = op & ~kit & ~skin; cand[:yc] = False; cand[yc + 40:] = False
        sub = a[cand][:, :3].astype(int)
        if len(sub):
            # nearest hair colour (L1) within 60
            step = max(1, len(cols) // 400); cs = cols[::step]
            dmin = np.abs(sub[:, None, :] - cs[None, :, :]).sum(-1).min(1)
            ok = np.zeros_like(op); ok[cand] = dmin <= 60
            grow = upper.copy()
            for _ in range(40):
                nxt = (binary_dilation(grow, np.ones((3, 3), bool)) & (ok | upper))
                if (nxt == grow).all(): break
                grow = nxt
            lower = grow & ~upper
            lab, n = label(lower, structure=np.ones((3, 3)))
            if n:
                sizes = np.bincount(lab.ravel(), minlength=n + 1); keep = sizes >= 4; keep[0] = False; lower = keep[lab]
    if lower.any():
        # the hanging hair overlaps the head's hair by 4 rows above the cut, so the two parts (each resampled on its own,
        # with soft edges at the cut) leave no seam where the collar shows through; drawn after, it covers the same pixels
        band = np.zeros_like(op); band[max(0, yc - 4):yc] = True
        lower = lower | (upper & ~skin & band & binary_dilation(lower, np.ones((3, 3), bool), iterations=4))
    return upper, lower, (px, float(yc))


def head_sprite(fig, upper, lower, P):
    """the head (upper / lower parts) at match scale, each an RGBA crop + the neck point inside it"""
    out = {}
    for name, m in (("upper", upper), ("lower", lower)):
        x = np.zeros_like(fig); x[m] = fig[m]
        d = down(x)
        out[name] = d
    return out, (P[0] * SCALE, P[1] * SCALE)


def load_fig(path, clean=False):
    a = np.asarray(Image.open(path).convert("RGBA")).copy()
    if clean:
        # /generate-8-rotations-v3 sometimes adds a detached curved arrow above the figure (seen on the afro): keep the
        # figure (largest 8-connected patch) and the islands within 2 px of it
        from scipy.ndimage import label, binary_dilation
        op = a[..., 3] > 0
        lab, n = label(op, structure=np.ones((3, 3)))
        if n > 1:
            sizes = np.bincount(lab.ravel(), minlength=n + 1); sizes[0] = 0; big = lab == sizes.argmax()
            near = binary_dilation(big, np.ones((3, 3), bool), iterations=2)
            keep = np.zeros(n + 1, bool); keep[np.unique(lab[near & op])] = True; keep[0] = False
            a[~keep[lab]] = 0
    return a


def fig_path(head, seed, d):
    return os.path.join(HEADS_ART, head, "rot_s%s_%s.png" % (seed, d))


def base_templates(role):
    """the France base head per facing at match scale: RGBA (full 192 canvas), footprint mask, neck point"""
    T = {}
    for d in DIRS8:
        fig = load_fig(os.path.join(HEADS_ART, "base", ROLE_BASE[role], d + ".png"))
        up, lo, P = split_head(fig, "blue" if ROLE_BASE[role] == "player" else "yellow")
        sp, Ps = head_sprite(fig, up, lo, P)
        T[d] = dict(rgba=sp["upper"], P=Ps, yc=P[1] * SCALE)   # the drawn head above the collar line (the mullet ends there)
    return T


def rot_canvas(rgba, P, ang, R):
    """rgba rotated by ang degrees (clockwise on screen) about P into a (2R+1)^2 canvas with P at its centre"""
    import cv2
    a = rgba.astype(np.float32) / 255.; pm = a.copy(); pm[..., :3] *= a[..., 3:4]
    M = cv2.getRotationMatrix2D((P[0] - .5, P[1] - .5), -ang, 1.0)
    M[0, 2] += R - (P[0] - .5); M[1, 2] += R - (P[1] - .5)
    out = cv2.warpAffine(pm, M, (2 * R + 1, 2 * R + 1), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
    return out


# ---------------------------------------------------------------------------------------------------------------------
_T = None
def _init(role):
    global _T, _TR, _R, _ROLE
    import cv2
    _ROLE = role; _T = base_templates(role)
    _R = int(max(np.hypot(*(np.argwhere(t["rgba"][..., 3] > 0)[:, ::-1] - np.array(t["P"])).T).max() for t in _T.values())) + 2
    _TR = {}
    for d, t in _T.items():
        for ang in range(-180, 180, 5):
            c = rot_canvas(t["rgba"], t["P"], ang, _R)
            m = (c[..., 3] > .45).astype(np.float32)
            img = np.dstack([c[..., 0], c[..., 1], c[..., 2], c[..., 3] * 1.5]).astype(np.float32)
            _TR[(d, ang)] = (img, np.dstack([m] * 4), m.sum())


def _match(job):
    """one drawing: best (facing, angle, neck point) by masked SSD; job = (key, crop RGBA, head mask, content dir)"""
    import cv2
    key, crop, hm, cdir = job
    R = _R; h, w = crop.shape[:2]
    from scipy.ndimage import binary_dilation
    a = crop.astype(np.float32) / 255.; pm = a.copy(); pm[..., :3] *= a[..., 3:4]
    # only the head mask (grown 3 px: the neck and outline) is shown to the match, so the drawn head is never matched on
    # a knee or the shorts
    near = binary_dilation(hm, np.ones((3, 3), bool), iterations=3); pm[~near] = 0
    img = np.dstack([pm[..., 0], pm[..., 1], pm[..., 2], pm[..., 3] * 1.5]).astype(np.float32)
    pad = np.zeros((h + 2 * R, w + 2 * R, 4), np.float32); pad[R:R + h, R:R + w] = img
    ys, xs = np.nonzero(hm)
    if len(xs) < 12: return key, None
    hx0, hx1, hy0, hy1 = xs.min(), xs.max(), ys.min(), ys.max()
    # the neck point lies within the head mask's box grown by 10 px (any tilt)
    allow = np.zeros((h, w), bool); allow[max(0, hy0 - 10):hy1 + 11, max(0, hx0 - 10):hx1 + 11] = True
    i = DIRS8.index(cdir); cands = [cdir, DIRS8[(i + 1) % 8], DIRS8[(i - 1) % 8]]
    best = (1e9, None)
    def score(d, ang):
        t, m, ms = _TR[(d, ang)]
        r = cv2.matchTemplate(pad, t, cv2.TM_SQDIFF, mask=m) / max(ms, 1)
        r = np.where(allow, r[:h, :w], 1e9)
        k = int(np.argmin(r)); return float(r.flat[k]), (k % w, k // w)
    res = {}
    for d in cands:
        for ang in range(-180, 180, 10):
            s, p = score(d, ang); s *= 1.0 if d == cdir else 1.08
            res[(d, ang)] = (s, p)
            if s < best[0]: best = (s, (d, ang, p))
    s0, (d, ang, p) = best
    for da in (-5, 5):
        a2 = ((ang + da + 180) % 360) - 180
        s, pp = score(d, a2); s *= 1.0 if d == cdir else 1.08
        if s < s0: s0, ang, p = s, a2, pp
    # second best facing (for the board: how sure the facing is)
    alt = min(v[0] for (dd, aa), v in res.items() if dd != d)
    return key, dict(dir=d, ang=int(ang), P=[p[0], p[1]], s=round(s0, 5), alt=round(alt, 5))


def rects_with_dirs(js):
    out = {}
    for k, v in js["frames"].items():
        d = k.split("/")[0]; r = (v[0], v[1], v[3], v[4]); cd = MIRROR[d] if v[2] else d
        out.setdefault(r, set()).add(cd)
    return out


def head_mask(role, a, js):
    p = os.path.join(W98A, role + "_head.png")
    hm = np.asarray(Image.open(p)) > 0
    if hm.shape != a.shape[:2]:
        sys.path.insert(0, HERE); import kit_parts as kp
        hm = kp.head_of(a, kp.rects_of(js)) & (a[..., 3] > 0)
    return hm


def anchors(role):
    import multiprocessing as mp
    js = json.load(open(os.path.join(W98A, role + ".json")))
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    hm = head_mask(role, a, js)
    rd = rects_with_dirs(js)
    jobs = []
    for (x, y, w, h), ds in rd.items():
        cd = sorted(ds)[0]
        jobs.append(("%d,%d,%d,%d" % (x, y, w, h), a[y:y + h, x:x + w].copy(), hm[y:y + h, x:x + w].copy(), cd))
    print(role, len(jobs), "drawings", flush=True)
    with mp.Pool(max(2, os.cpu_count() - 2), initializer=_init, initargs=(role,)) as pool:
        res = dict(pool.imap_unordered(_match, jobs, chunksize=16))
    json.dump(res, open(os.path.join(HEADS_ART, "anchors_%s.json" % role), "w"))
    s = np.array([v["s"] for v in res.values() if v]); print(role, "scores p50 %.4f p90 %.4f p99 %.4f max %.4f" % tuple(np.percentile(s, [50, 90, 99, 100])), flush=True)
    return res



# ---------------------------------------------------------------------------------------------------------------------
# head cells: a head type's upper / lower part per facing, pre-rotated, at match scale
def rotate_down(part256, P, ang):
    """a head part (256 canvas RGBA) turned by ang degrees clockwise about P (continuous coords) and brought to match
    scale: 4x nearest up, bilinear turn, then the takes' Lanczos 0.75 down (so a tilted head is filtered like a drawn one)
    -> (RGBA crop, neck point inside the crop)"""
    import cv2
    ys, xs = np.nonzero(part256[..., 3] > 0)
    if not len(xs): return None, None
    m = 40; x0, y0 = max(0, int(min(xs.min(), P[0])) - m), max(0, int(min(ys.min(), P[1])) - m)
    x1, y1 = min(part256.shape[1], int(max(xs.max(), P[0])) + m), min(part256.shape[0], int(max(ys.max(), P[1])) + m)
    # a square crop centred on P so a turn never leaves it
    r = int(max(P[0] - x0, x1 - P[0], P[1] - y0, y1 - P[1])) + 2
    cx, cy = int(round(P[0])), int(round(P[1]))
    big = np.zeros((2 * r, 2 * r, 4), np.uint8)
    sx0, sy0 = cx - r, cy - r
    a0, b0 = max(0, sx0), max(0, sy0); a1, b1 = min(part256.shape[1], cx + r), min(part256.shape[0], cy + r)
    big[b0 - sy0:b1 - sy0, a0 - sx0:a1 - sx0] = part256[b0:b1, a0:a1]
    Pl = (P[0] - sx0, P[1] - sy0)
    k = 4
    up = big.repeat(k, 0).repeat(k, 1).astype(np.float32) / 255.; up[..., :3] *= up[..., 3:4]
    if ang:
        M = cv2.getRotationMatrix2D((Pl[0] * k - .5, Pl[1] * k - .5), -ang, 1.0)
        up = cv2.warpAffine(up, M, (up.shape[1], up.shape[0]), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
    # down to 0.75 of the 256 grid: area-average the 4x image to 1x, then the takes' Lanczos step
    n = up.shape[0] // k
    one = up.reshape(n, k, n, k, 4).mean((1, 3))
    al = np.clip(one[..., 3:4], 1e-6, 1); straight = np.dstack([one[..., :3] / al, one[..., 3:4]])
    one8 = np.clip(straight * 255, 0, 255).astype(np.uint8); one8[one[..., 3] < 1e-3] = 0
    # align the crop so P falls on the same sub-pixel phase as the 256 canvas (down() keeps the canvas grid)
    canvas = np.zeros((256, 256, 4), np.uint8)
    ox, oy = sx0, sy0
    ca0, cb0 = max(0, ox), max(0, oy); ca1, cb1 = min(256, ox + n), min(256, oy + n)
    canvas[cb0:cb1, ca0:ca1] = one8[cb0 - oy:cb1 - oy, ca0 - ox:ca1 - ox]
    d = down(canvas)
    ys, xs = np.nonzero(d[..., 3] > 0)
    if not len(xs): return None, None
    X0, Y0, X1, Y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    return d[Y0:Y1, X0:X1].copy(), (P[0] * SCALE - X0, P[1] * SCALE - Y0)


def head_parts256(head, seed, d, kind="blue"):
    """(upper RGBA 256, lower RGBA 256, P) of a drawn head type ('base_player' / 'base_keeper' = the France head)"""
    if head.startswith("base_"):
        fig = load_fig(os.path.join(HEADS_ART, "base", head[5:], d + ".png")); kind = "blue" if head == "base_player" else "yellow"
    else:
        fig = load_fig(fig_path(head, seed, d), clean=True)
    up, lo, P = split_head(fig, kind)
    if head.startswith("base_"): lo[:] = False
    U = np.zeros_like(fig); U[up] = fig[up]; L = np.zeros_like(fig); L[lo] = fig[lo]
    return U, L, P


def head_cells(head, seed, angles=None):
    """{(dir, ang): dict(upper=(rgba, P), lower=(rgba, P) or None)}"""
    out = {}
    for d in DIRS8:
        U, L, P = head_parts256(head, seed, d)
        for ang in (angles if angles is not None else ANGLES):
            u = rotate_down(U, P, ang); l = rotate_down(L, P, ang) if L[..., 3].any() else (None, None)
            out[(d, ang)] = dict(upper=u, lower=l if l[0] is not None else None)
    return out


# ---------------------------------------------------------------------------------------------------------------------
# erase ops and the Python replica of the game's draw
def warp_footprint(t, anc, shape):
    """the base template's alpha moved onto a drawing by its anchor (facing, tilt, neck point)"""
    import cv2
    R = int(np.ceil(np.hypot(*t["rgba"].shape[:2]))) + 2
    c = rot_canvas(t["rgba"], t["P"], anc["ang"], R)[..., 3]
    out = np.zeros(shape, np.float32)
    px, py = anc["P"]
    x0, y0 = px - R, py - R
    h, w = shape
    a0, b0 = max(0, x0), max(0, y0); a1, b1 = min(w, x0 + 2 * R + 1), min(h, y0 + 2 * R + 1)
    if a1 > a0 and b1 > b0: out[b0:b1, a0:a1] = c[b0 - y0:b1 - y0, a0 - x0:a1 - x0]
    return out


def erase_ops(crop, hm, anc, t):
    """per pixel of a drawing: 0 keep, 1 clear, 2 copy from (dx, dy). The drawn head = head mask inside the matched head
    (grown 2 px); the part of it under the collar line (along the head's own axis) is hair over the shoulders, which takes
    the body pixel below it (along the axis), else it is cleared."""
    from scipy.ndimage import binary_dilation
    h, w = hm.shape
    fp = warp_footprint(t, anc, (h, w)) > .2
    E = hm & binary_dilation(fp, np.ones((3, 3), bool), iterations=2) & (crop[..., 3] > 0)
    # the drawn hair (dark brown and its outline) may reach further than the matched head (a mullet's tail swinging in a
    # run): the head mask's hair-coloured pixels joined to it, up to 6 px further, go too (never its skin: a hand at the face)
    hh, ch, l = hsv(crop); hairish = hm & (crop[..., 3] > 0) & (((l < .36) & (hh < 35)) | (l < .2))
    reach = binary_dilation(fp, np.ones((3, 3), bool), iterations=8)
    for _ in range(6): E |= binary_dilation(E, np.ones((3, 3), bool)) & hairish & reach
    op = np.zeros((h, w), np.uint8); dx = np.zeros((h, w), np.int8); dy = np.zeros((h, w), np.int8)
    th = math.radians(anc["ang"]); ux, uy = -math.sin(th), math.cos(th)        # the head's "down" (toward the body) on screen
    Px, Py = anc["P"][0] + .5, anc["P"][1] + .5
    keep = (crop[..., 3] > 0) & ~E
    for y, x in zip(*np.nonzero(E)):
        along = (x + .5 - Px) * ux + (y + .5 - Py) * uy
        if along < 0: op[y, x] = 1; continue
        src = None
        for s in range(1, 9):
            xx, yy = int(round(x + ux * s)), int(round(y + uy * s))
            if 0 <= xx < w and 0 <= yy < h and keep[yy, xx]: src = (xx - x, yy - y); break
        if src: op[y, x] = 2; dx[y, x], dy[y, x] = src
        else: op[y, x] = 1
    return op, dx, dy


def apply_ops(img, op, dx, dy):
    o = img.copy(); ys, xs = np.nonzero(op == 2)
    o[ys, xs] = img[ys + dy[ys, xs], xs + dx[ys, xs]]
    o[op == 1] = 0
    return o


def paste(dst, src, at):
    """alpha-over src (RGBA uint8) onto dst (RGBA float 0..1 premultiplied) at integer (x, y)"""
    x, y = at; h, w = src.shape[:2]; H, W = dst.shape[:2]
    a0, b0 = max(0, x), max(0, y); a1, b1 = min(W, x + w), min(H, y + h)
    if a1 <= a0 or b1 <= b0: return
    s = src[b0 - y:b1 - y, a0 - x:a1 - x].astype(np.float32) / 255.; al = s[..., 3:4]
    d = dst[b0:b1, a0:a1]; d[..., :3] = s[..., :3] * al + d[..., :3] * (1 - al); d[..., 3:4] = al + d[..., 3:4] * (1 - al)


def compose(crop, ops, cell, anc, pad=24):
    """the game's draw of one drawing with a new head: upper head, the body (head erased), then the hanging hair.
    Returns RGBA uint8 of the crop grown by pad px each side (big heads reach past the drawing's rectangle)."""
    h, w = crop.shape[:2]
    out = np.zeros((h + 2 * pad, w + 2 * pad, 4), np.float32)
    Px, Py = anc["P"][0] + .5 + pad, anc["P"][1] + .5 + pad
    def at(part):
        rgba, P = part; return (int(round(Px - P[0])), int(round(Py - P[1])))
    if cell and cell["upper"] and cell["upper"][0] is not None: paste(out, cell["upper"][0], at(cell["upper"]))
    body = apply_ops(crop, *ops) if ops is not None else crop
    paste(out, body, (pad, pad))
    if cell and cell.get("lower"): paste(out, cell["lower"][0], at(cell["lower"]))
    al = np.clip(out[..., 3:4], 1e-6, 1); rgb = np.where(out[..., 3:4] > 0, out[..., :3] / al, 0)
    return (np.clip(np.dstack([rgb, out[..., 3:4]]), 0, 1) * 255).astype(np.uint8)


# ---------------------------------------------------------------------------------------------------------------------
# which anchors to trust; the takes fill the gaps
SMAX = {"player": .20, "keeper": .23, "keeper_back": .20}


def metrics(crop, hm, anc, t):
    """(precision: the matched head lies on the head mask, cover: the head mask under it, hair: its share of dark hair)"""
    from scipy.ndimage import binary_dilation
    h, w = hm.shape
    fp = warp_footprint(t, anc, (h, w)) > .5
    if fp.sum() < 8: return 0., 0., 0.
    hmd = binary_dilation(hm, np.ones((3, 3), bool), iterations=2)
    prec = float((fp & hmd).sum() / fp.sum())
    E = hm & binary_dilation(fp, np.ones((3, 3), bool), iterations=2)
    cov = float(E.sum() / fp.sum())
    hh, ch, l = hsv(crop); hair = E & (l < .36) & (hh < 35)
    return prec, cov, float(hair.sum() / max(1, E.sum()))


def takes_of(js):
    """the takes as sequences of drawings: (content dir, take) -> (rect key per frame, ...)"""
    import re
    seqs = {}
    for k, v in js["frames"].items():
        d, pose = k.split("/"); m = re.match(r"(.+)_f(\d+)$", pose)
        if not m: continue
        cd = MIRROR[d] if v[2] else d
        seqs.setdefault((cd, m.group(1)), {})[int(m.group(2))] = "%d,%d,%d,%d" % (v[0], v[1], v[3], v[4])
    out, seen = {}, set()
    for key, fr in seqs.items():
        seq = tuple(fr[i] for i in sorted(fr))
        if seq not in seen: seen.add(seq); out[key] = seq
    return out


def finalize(role):
    """anchors_<role>.json -> trusted per drawing (score, the head mask under the matched head, its hair), then the gaps
    of a take filled from its neighbours (a head hidden behind crossed arms keeps its place); heads_final_<role>.json"""
    js = json.load(open(os.path.join(W98A, role + ".json")))
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    hm = head_mask(role, a, js)
    anc = json.load(open(os.path.join(HEADS_ART, "anchors_%s.json" % role)))
    T = base_templates(role)
    ok, met = {}, {}
    for rk, v in anc.items():
        if not v: ok[rk] = False; continue
        x, y, w, h = map(int, rk.split(","))
        pr, cov, hf = metrics(a[y:y + h, x:x + w], hm[y:y + h, x:x + w], v, T[v["dir"]])
        met[rk] = (round(pr, 3), round(cov, 3), round(hf, 3))
        ok[rk] = v["s"] <= SMAX[role] and pr >= .6 and cov >= .4 and hf >= .2
    final = {rk: dict(v, src="match") for rk, v in anc.items() if v and ok[rk]}
    seqs = takes_of(js)
    # a trusted drawing whose neck point is > 6 px off both its neighbours' in the take is not trusted
    for key, seq in seqs.items():
        for i, rk in enumerate(seq):
            if rk not in final or len(seq) < 3: continue
            nb = [seq[j] for j in (i - 1, i + 1) if 0 <= j < len(seq) and seq[j] in final and seq[j] != rk]
            if len(nb) == 2 and all(math.hypot(final[rk]["P"][0] - final[n]["P"][0], final[rk]["P"][1] - final[n]["P"][1]) > 6 for n in nb):
                final.pop(rk)
    filled = 0
    for key, seq in seqs.items():
        for i, rk in enumerate(seq):
            if rk in final: continue
            lo = next((j for j in range(i - 1, max(-1, i - 4), -1) if seq[j] in final and final[seq[j]]["src"] == "match"), None)
            hi = next((j for j in range(i + 1, min(len(seq), i + 4)) if seq[j] in final and final[seq[j]]["src"] == "match"), None)
            if lo is None and hi is None: continue
            if lo is None or hi is None:
                j = lo if lo is not None else hi
                if abs(j - i) > 2: continue
                v = dict(final[seq[j]]); v["src"] = "hold"; final[rk] = v; filled += 1; continue
            A, B = final[seq[lo]], final[seq[hi]]; q = (i - lo) / (hi - lo)
            da = ((B["ang"] - A["ang"] + 180) % 360) - 180
            final[rk] = dict(A, ang=int(round(A["ang"] + da * q)), P=[int(round(A["P"][0] * (1 - q) + B["P"][0] * q)), int(round(A["P"][1] * (1 - q) + B["P"][1] * q))],
                             src="lerp", dir=A["dir"] if q < .5 else B["dir"])
            filled += 1
    n = len(anc); nm = sum(1 for v in final.values() if v["src"] == "match")
    print(role, "drawings %d: matched %d, filled from the take %d, drawn head kept %d" % (n, nm, filled, n - len(final)), flush=True)
    json.dump({"final": final, "metrics": met}, open(os.path.join(HEADS_ART, "heads_final_%s.json" % role), "w"))
    return final


# ---------------------------------------------------------------------------------------------------------------------
# the game's files
def write_role(role):
    """W98A/<role>_hdops.png (R op 1 clear / 2 copy, G dx + 128, B dy + 128, A 255 on an op) and W98A/<role>_heads.json
    ({"frames": {"<dir>/<pose>": [facing index (DIRS8), tilt degrees, neck x, neck y]}}, the neck point in the drawing's
    own rectangle, unflipped; a flipped frame mirrors it in the game)"""
    js = json.load(open(os.path.join(W98A, role + ".json")))
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    hm = head_mask(role, a, js)
    final = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % role)))["final"]
    T = base_templates(role)
    ops = np.zeros(a.shape, np.uint8); n_px = 0
    for rk, v in final.items():
        x, y, w, h = map(int, rk.split(","))
        op, dx, dy = erase_ops(a[y:y + h, x:x + w], hm[y:y + h, x:x + w], v, T[v["dir"]])
        m = op > 0; n_px += int(m.sum())
        sub = ops[y:y + h, x:x + w]
        sub[..., 0][m] = op[m]; sub[..., 1][m] = (dx[m].astype(int) + 128).astype(np.uint8); sub[..., 2][m] = (dy[m].astype(int) + 128).astype(np.uint8); sub[..., 3][m] = 255
    Image.fromarray(ops, "RGBA").save(os.path.join(W98A, role + "_hdops.png"), optimize=True)
    frames = {}
    for k, v in js["frames"].items():
        rk = "%d,%d,%d,%d" % (v[0], v[1], v[3], v[4])
        f = final.get(rk)
        if f: frames[k] = [DIRS8.index(f["dir"]), int(f["ang"]), round(f["P"][0] + .5, 2), round(f["P"][1] + .5, 2)]
    json.dump({"role": role, "dirs": DIRS8, "frames": frames}, open(os.path.join(W98A, role + "_heads.json"), "w"), separators=(",", ":"))
    print(role, "ops on %d px, %d of %d frames with a head anchor" % (n_px, len(frames), len(js["frames"])), flush=True)


def head_look(rgba, own, skin_ok=True, th=45):
    """the look map of a head cell (looks.py's encoding: R skin weight, G hair weight, B/A their levels in the France
    drawing's ramps): his skin where the cell is the France skin (within th of its ramp: 45, 28 on blond, orange or red hair: PixelLab kept the face, so a new
    head's face and scalp are that skin; an afro's gold or a mane's orange is not), less specks under 5 px; the hair only on
    a basic head (a distinctive head keeps its colour). skin_ok False (a ginger mane, too near the skin to tell apart): no
    skin either, the head as drawn"""
    from scipy.ndimage import binary_fill_holes, label as cc
    data = json.load(open(os.path.join(W98A, "looks.json")))
    cs, chh = np.array(data["cdf_skin"]), np.array(data["cdf_hair"])
    ramp = np.array(data["france_skin"], float)
    pts = np.concatenate([ramp[i] + (ramp[i + 1] - ramp[i]) * t[:, None] for i in range(len(ramp) - 1) for t in [np.linspace(0, 1, 20)]])
    h, ch, l = hsv(rgba); op = rgba[..., 3] > 0
    dist = np.sqrt(((rgba[..., None, :3].astype(float) - pts[None, None]) ** 2).sum(-1)).min(-1)
    skin = op & (dist < th) & skin_ok
    lab, n = cc(skin, np.ones((3, 3), bool))
    for i in range(1, n + 1):
        if (lab == i).sum() < 5: skin[lab == i] = False
    face = binary_fill_holes(skin)
    skin = skin | (face & op & (dist < th + 30))   # the specks inside his face (shading, nose, lips) are his skin too
    hair = op & ~skin & ~face & (l > .03) & (l < .62) & (ch > .04) if not own else np.zeros_like(op)
    L = np.round(.299 * rgba[..., 0] + .587 * rgba[..., 1] + .114 * rgba[..., 2]).astype(int).clip(0, 255)
    o = np.zeros(rgba.shape, np.uint8)
    o[..., 0] = np.where(skin, 255, 0); o[..., 1] = np.where(hair, 255, 0)
    o[..., 2] = np.where(skin, np.round(cs[L] * 255), 0); o[..., 3] = np.where(hair, np.round(chh[L] * 255), 0)
    return o


def library(heads=None):
    """GameData/Sprites/W98A/heads.png (+ heads_looks.png, heads.json): every head type's cells, 8 facings x 24 tilts, an
    upper part (drawn before the body) and a lower one (hanging hair, after it), shelf-packed with 2 px of air"""
    sys.path.insert(0, HERE); from heads_catalogue import HEADS, PICKS
    names = heads or [h for h in HEADS if h == "mullet" or h in PICKS]
    cells = []
    for nm in names:
        src, seed = ("base_player", 0) if nm == "mullet" else (nm, PICKS[nm])
        cs = head_cells(src, seed)
        for di, d in enumerate(DIRS8):
            for ai, ang in enumerate(ANGLES):
                c = cs[(d, ang)]
                for part in ("upper", "lower"):
                    p = c.get(part)
                    if p and p[0] is not None: cells.append((nm, di, ai, part, p[0], p[1]))
        print("head", nm, flush=True)
    # shelf pack, tallest first
    W = 4096; order = sorted(range(len(cells)), key=lambda i: -cells[i][4].shape[0])
    x = y = sh = 0; pos = {}
    for i in order:
        h, w = cells[i][4].shape[:2]
        if x + w + 2 > W: x = 0; y += sh + 2; sh = 0
        pos[i] = (x + 1, y + 1); x += w + 2; sh = max(sh, h)
    H = 1 << int(math.ceil(math.log2(y + sh + 2)))
    atlas = np.zeros((H, W, 4), np.uint8); look = np.zeros((H, W, 4), np.uint8)
    table = {nm: [[None, None] for _ in range(len(DIRS8) * len(ANGLES))] for nm in names}
    for i, (nm, di, ai, part, img, P) in enumerate(cells):
        px, py = pos[i]; h, w = img.shape[:2]
        atlas[py:py + h, px:px + w] = img
        look[py:py + h, px:px + w] = head_look(img, HEADS[nm].get("own", False) if nm != "mullet" else False, HEADS[nm].get("skin", True), HEADS[nm].get("skin_th", 45))
        table[nm][di * len(ANGLES) + ai][0 if part == "upper" else 1] = [px, py, w, h, round(P[0], 2), round(P[1], 2)]
    Image.fromarray(atlas, "RGBA").save(os.path.join(W98A, "heads.png"), optimize=True)
    Image.fromarray(look, "RGBA").save(os.path.join(W98A, "heads_looks.png"), optimize=True)
    json.dump({"size": [W, H], "dirs": DIRS8, "angles": list(ANGLES), "heads": table}, open(os.path.join(W98A, "heads.json"), "w"), separators=(",", ":"))
    print("heads.png %dx%d, %d cells, %d heads" % (W, H, len(cells), len(names)), flush=True)


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "write":
        for r in sys.argv[2:] or ["player", "keeper", "keeper_back"]: write_role(r)
    elif cmd == "library": library(sys.argv[2:] or None)
    if cmd == "anchors":
        for r in sys.argv[2:] or ["player", "keeper", "keeper_back"]: anchors(r)
    elif cmd == "finalize":
        for r in sys.argv[2:] or ["player", "keeper", "keeper_back"]: finalize(r)
