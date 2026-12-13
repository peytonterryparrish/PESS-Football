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
import os, sys, json, math, re, collections
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
W98A = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")   # PF_W98A: a working copy, while the game is being packaged
_CV = None
def _cv():
    """OpenCV, or the three calls of it used here (cv2lite.py) where it is not installed. Looked for once: each failed look
    searched a path that grew by a line a call, and a long set of drawings spent all its time there"""
    global _CV
    if _CV is None:
        try: import cv2
        except ImportError:
            if HERE not in sys.path: sys.path.append(HERE)
            import cv2lite as cv2
        _CV = cv2
    return _CV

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


def collar_line(a, kind="blue"):
    """(first jersey row, collar line, jersey middle x) of a standing figure on the 256 canvas"""
    op = a[..., 3] > 100
    ys, xs = np.nonzero(op); top = ys.min()
    body, white = is_kit(a, kind)
    # the jersey's first row: 6+ jersey pixels in it and in each of the 3 rows below
    cnt = body.sum(1); yj = None
    for y in range(top + 6, a.shape[0] - 4):
        if all(cnt[y + k] >= 6 for k in range(4)): yj = y; break
    if yj is None: raise ValueError("no jersey")
    jx = np.nonzero(body[yj:yj + 10].any(0))[0]; cx = int(round((jx.min() + jx.max()) / 2))
    # the collar line: up from the jersey over the white collar rows next to the neck
    yc = yj
    while yc - 1 > top and white[yc - 1, cx - 9:cx + 10].sum() >= 2: yc -= 1
    return yj, yc, cx


def geo_neck(a, kind="blue", d="south"):
    """v0.17 heads_keepers (Fable audit H1): the neck point from geometry, not from skin: the middle of the neck column on
    the collar line (the run of non-kit pixels through the jersey middle in the 3 rows above it; facing the camera or
    side-on only its skin, so hair hanging behind the neck does not pull it; from behind the whole run). The old point (the
    mean of the skin two rows up) sat on one ear in the back views, 4.6 texels off the skull (N), 2.9 (NE), 3.5 (NW)."""
    yj, yc, cx = collar_line(a, kind)
    body, white = is_kit(a, kind); op = a[..., 3] > 100; skin = is_skin(a)
    out = []
    for y in (yc - 1, yc - 2, yc - 3):
        row = op[y] & ~(body[y] | white[y])
        xs = np.nonzero(row[cx - 14:cx + 15])[0] + cx - 14
        if not len(xs): continue
        runs = np.split(xs, np.nonzero(np.diff(xs) > 1)[0] + 1)
        r = min(runs, key=lambda r: 0 if r[0] <= cx <= r[-1] else min(abs(r[0] - cx), abs(r[-1] - cx)))
        if not d.startswith("north"):
            sk = [x for x in r if skin[y, x]]
            if len(sk) >= 3: r = np.array(sk)
        out.append((r[0] + r[-1] + 1) / 2)
    return (float(np.median(out)) if out else float(cx + .5)), float(yc)


def register(a, b, r=8):
    """the integer shift (dx, dy) that lays mask b best over mask a (intersection over union)"""
    best = (-1., (0, 0))
    ya, xa = np.nonzero(a)
    if not len(xa) or not b.any(): return 0, 0
    A = set(zip(ya.tolist(), xa.tolist()))
    yb, xb = np.nonzero(b)
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            n = sum((y + dy, x + dx) in A for y, x in zip(yb.tolist(), xb.tolist()))
            iou = n / (len(A) + len(yb) - n)
            if iou > best[0] + 1e-9 or (abs(iou - best[0]) < 1e-9 and abs(dx) + abs(dy) < sum(map(abs, best[1]))): best = (iou, (dx, dy))
    return best[1]


_BN = {}
def base_neck(role, d):
    """the base figure's neck point (256 px) for a role: the player figure's from geometry; the keeper figure's on its own
    collar line, its x the player's moved by the shift that lays the player's drawn head over the keeper's (side views:
    the keeper's mullet hangs to the collar, so its neck column is not its neck)"""
    base = ROLE_BASE.get(role, role)
    if (base, d) in _BN: return _BN[(base, d)]
    pf = load_fig(os.path.join(HEADS_ART, "base", "player", d + ".png"))
    Pp = geo_neck(pf, "blue", d)
    if base == "player": P = Pp
    else:
        kf = load_fig(os.path.join(HEADS_ART, "base", "keeper", d + ".png"))
        pu, _, _ = split_head(pf, "blue", P=Pp); ku, _, _ = split_head(kf, "yellow", P=(0., 0.))
        dx, dy = register(ku, pu)
        P = (Pp[0] + dx, collar_line(kf, "yellow")[1])
    _BN[(base, d)] = P
    return P


def body_shift(fig, kind, d):
    """the shift that lays a PixelLab figure's jersey over the France base figure's (the same body: the head is placed as
    PixelLab drew it on it)"""
    base = load_fig(os.path.join(HEADS_ART, "base", "player", d + ".png"))
    _, yb, _ = collar_line(base, "blue"); _, yf, _ = collar_line(fig, kind)
    mb = is_kit(base, "blue")[0].copy(); mb[:yb] = False; mb[yb + 40:] = False
    mf = is_kit(fig, kind)[0].copy(); mf[:yf] = False; mf[yf + 40:] = False
    return register(mf, mb, 6)


# v0.17 sign-off (Fable must-fix 3: England keeper 1's long ponytail was a short knot at the collar from behind): from
# behind, the hair just over the collar line of these heads was taken as the collar's shadow (kit), so nothing joined the
# hanging part to the head and it was left out (N, NE, NW). With bridge the hair-coloured texels in the 4 rows over the
# line may join them: the hanging part then starts over the collar and hangs down his back as drawn
BRIDGE = {"ponytail_long"}


def split_head(fig, kind="blue", P=None, base=None, bridge=False):
    """a standing figure on the 256 canvas -> (upper, lower, P): upper = the head and neck above the collar line, lower =
    hair hanging below it (ponytails, dreads, long hair), P = the neck point (x, y) on the collar line (given, or from
    geometry). v0.17 heads_keepers (H7): white is collar only within 3 rows of the collar line (it took white_spiky's hair
    and every near-white tip), and the collar's own shadow rows above the line (France's grey-olive) are kit, not head.
    base: (the France base figure laid over this one, its head mask): near the collar line and in the hanging hair, a pixel
    the base figure has too (within 30), where the base has no head, is the body (the collar's shadow, the number's outline
    under braids), not this head"""
    from scipy.ndimage import label, binary_dilation
    a = fig; op = a[..., 3] > 100
    ys, xs = np.nonzero(op); top = ys.min()
    body, white = is_kit(a, kind); skin = is_skin(a)
    yj, yc, cx = collar_line(a, kind)
    # a given neck point carries the collar line: the base figure's, laid over this one (PixelLab redrew the collar of each
    # figure a row or three lower or higher, and its own line left a strip of collar shadow in the back views)
    if P is not None and P[1] > 0: yc = int(round(P[1]))
    band = np.zeros_like(op); band[max(0, yc - 3):] = True
    white = white & band
    # the collar's colours (the rows at and under the line, round the neck, neither skin nor jersey) and the 2 rows above
    # the line that are within 30 of them
    cz = op.copy(); cz[:yc] = False; cz[yc + 3:] = False; cz[:, :cx - 12] = False; cz[:, cx + 13:] = False; cz &= ~skin & ~body
    ccol = a[cz][:, :3].astype(int)
    shadow = np.zeros_like(op)
    if len(ccol):
        sh = op.copy(); sh[:yc - 2] = False; sh[yc:] = False; sh &= ~skin & ~body
        if sh.any():
            sub = a[sh][:, :3].astype(int)
            near = np.abs(sub[:, None, :] - ccol[None, ::max(1, len(ccol) // 200), :]).sum(-1).min(1) <= 30
            shadow[sh] = near
    kit = body | white | shadow
    same = np.zeros_like(op)
    if base is not None:
        bf, bh = base
        same = (np.abs(a[..., :3].astype(int) - bf[..., :3].astype(int)).sum(-1) <= 30) & (bf[..., 3] > 100) & ~bh
        nb = np.zeros_like(op); nb[max(0, yc - 4):yc] = True
        kit = kit | (same & nb)
    if P is None: P = geo_neck(a, kind)
    px = P[0]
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
        # v0.17 heads_keepers (H7): never the shirt's red, and nothing within 2 px of its white (the number: braids left
        # loose dark specks on it)
        r_, g_, b_ = [a[..., k].astype(int) for k in range(3)]
        red = (r_ > g_ + 60) & (r_ > b_ + 60)
        nearwhite = binary_dilation(is_kit(a, kind)[1], np.ones((3, 3), bool), iterations=2)
        cand = op & ~kit & ~skin & ~red & ~nearwhite & ~same; cand[:yc] = False; cand[yc + 40:] = False
        sub = a[cand][:, :3].astype(int)
        if len(sub):
            # nearest hair colour (L1) within 60
            step = max(1, len(cols) // 400); cs = cols[::step]
            dmin = np.abs(sub[:, None, :] - cs[None, :, :]).sum(-1).min(1)
            ok = np.zeros_like(op); ok[cand] = dmin <= 60
            if bridge:
                br = op & ~skin & ~red & ~upper; br[:max(0, yc - 4)] = False; br[yc:] = False
                sb = a[br][:, :3].astype(int)
                if len(sb): okb = np.zeros_like(op); okb[br] = np.abs(sb[:, None, :] - cs[None, :, :]).sum(-1).min(1) <= 60; ok |= okb
            grow = upper.copy()
            for _ in range(40):
                nxt = (binary_dilation(grow, np.ones((3, 3), bool)) & (ok | upper))
                if (nxt == grow).all(): break
                grow = nxt
            lower = grow & ~upper
            lab, n = label(lower, structure=np.ones((3, 3)))
            if n:
                sizes = np.bincount(lab.ravel(), minlength=n + 1); keep = sizes >= 8; keep[0] = False; lower = keep[lab]
    if lower.any():
        # the hanging hair overlaps the head's hair by 4 rows above the cut, so the two parts (each resampled on its own,
        # with soft edges at the cut) leave no seam where the collar shows through; drawn after, it covers the same pixels
        band = np.zeros_like(op); band[max(0, yc - 4):yc] = True
        lower = lower | (upper & ~skin & band & binary_dilation(lower, np.ones((3, 3), bool), iterations=4))
    return upper, lower, (float(px), float(P[1]))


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
        up, lo, P = split_head(fig, "blue" if ROLE_BASE[role] == "player" else "yellow", P=base_neck(role, d))
        sp, Ps = head_sprite(fig, up, lo, P)
        T[d] = dict(rgba=sp["upper"], P=Ps, yc=P[1] * SCALE)   # the drawn head above the collar line (the mullet ends there)
    return T


def rot_canvas(rgba, P, ang, R):
    """rgba rotated by ang degrees (clockwise on screen) about P into a (2R+1)^2 canvas with P at its centre"""
    cv2 = _cv()
    a = rgba.astype(np.float32) / 255.; pm = a.copy(); pm[..., :3] *= a[..., 3:4]
    M = cv2.getRotationMatrix2D((P[0] - .5, P[1] - .5), -ang, 1.0)
    M[0, 2] += R - (P[0] - .5); M[1, 2] += R - (P[1] - .5)
    out = cv2.warpAffine(pm, M, (2 * R + 1, 2 * R + 1), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
    return out


# ---------------------------------------------------------------------------------------------------------------------
_T = None
def _init(role):
    global _T, _TR, _R, _ROLE
    cv2 = _cv()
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
    cv2 = _cv()
    key, crop, hm, cdir = job[:4]
    allf = len(job) > 4 and job[4]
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
    if allf: cands += [d for d in DIRS8 if d not in cands]
    pen = {d: 1.0 if d == cdir else 1.08 if d in cands[1:3] else 1.15 for d in cands}
    best = (1e9, None)
    def score(d, ang):
        t, m, ms = _TR[(d, ang)]
        r = cv2.matchTemplate(pad, t, cv2.TM_SQDIFF, mask=m) / max(ms, 1)
        r = np.where(allow, r[:h, :w], 1e9)
        k = int(np.argmin(r)); return float(r.flat[k]), (k % w, k // w)
    res = {}
    for d in cands:
        for ang in range(-180, 180, 10):
            s, p = score(d, ang); s *= pen[d]
            res[(d, ang)] = (s, p)
            if s < best[0]: best = (s, (d, ang, p))
    s0, (d, ang, p) = best
    for da in (-5, 5):
        a2 = ((ang + da + 180) % 360) - 180
        s, pp = score(d, a2); s *= pen[d]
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
    # v0.18 anim-fix (audit): a -pfgkmoves set made from a set whose own mask is not its atlas's (keeper_back_head.png: 512
    # rows for 1024) carries that mask's rows, not its drawings' heads: nothing of the drawn head was erased on its old
    # drawings (keeper_back_moves2, keeper_back_gkhold_{a,c}_moves2: the drawn head beside the new one with -pfgkdive2 off).
    # Its mask is made from its atlas, as keeper_back's is (a -pfgkdive2 one is not: its own mask is right)
    br = base_role(role)
    if role in MOVES2 and MOVES2[role] not in DIVE2 and Image.open(os.path.join(W98A, br + "_head.png")).size != Image.open(os.path.join(W98A, br + ".png")).size:
        hm = np.zeros((1, 1), bool)
    if hm.shape != a.shape[:2]:
        sys.path.insert(0, HERE); import kit_parts as kp
        hm = kp.head_of(a, kp.rects_of(js)) & (a[..., 3] > 0)
    return hm


# ---------------------------------------------------------------------------------------------------------------------
# head cells: a head type's upper / lower part per facing, pre-rotated, at match scale
def rotate_down(part256, P, ang):
    """a head part (256 canvas RGBA) turned by ang degrees clockwise about P (continuous coords) and brought to match
    scale: 4x nearest up, bilinear turn, then the takes' Lanczos 0.75 down (so a tilted head is filtered like a drawn one)
    -> (RGBA crop, neck point inside the crop)"""
    cv2 = _cv()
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
    """(upper RGBA 256, lower RGBA 256, P) of a drawn head type ('base_player' / 'base_keeper' = the France head).
    v0.17 heads_keepers: P is the France base figure's neck point moved by the shift that lays this figure's jersey over the
    base's (H1: every head on the same body point, so a head sits where PixelLab drew it on the neck), and the upper part
    gets a neck stub: the row above the collar line repeated 3 rows down under the neck (H8: drawn before the body, the
    collar covers it; it closes the gap a narrower new neck left between chin and collar)"""
    if head.startswith("base_"):
        fig = load_fig(os.path.join(HEADS_ART, "base", head[5:], d + ".png")); kind = "blue" if head == "base_player" else "yellow"
        P = base_neck(head[5:], d)
    else:
        fig = load_fig(fig_path(head, seed, d), clean=True)
        Pb = base_neck("player", d); dx, dy = body_shift(fig, kind, d)
        P = (Pb[0] + dx, Pb[1] + dy)
    base = None
    if not head.startswith("base_"):
        bf = load_fig(os.path.join(HEADS_ART, "base", "player", d + ".png"))
        bu, bl, _ = split_head(bf, "blue", P=base_neck("player", d))
        sh = lambda m: np.roll(np.roll(m, dy, 0), dx, 1)
        base = (sh(bf), sh(bu | bl))
    up, lo, P = split_head(fig, kind, P=P, base=base, bridge=head in BRIDGE)
    if head.startswith("base_"): lo[:] = False
    U = np.zeros_like(fig); U[up] = fig[up]; L = np.zeros_like(fig); L[lo] = fig[lo]
    if not head.startswith("base_"):
        yc = int(round(P[1])); px = int(round(P[0]))
        # the stub starts at the head's lowest row over the neck: from behind, PixelLab's dark collar band left the
        # afro / the nape 2-3 rows above the collar line (kit), and the erased old nape showed the grass there
        rows = [y for y in range(yc - 7, yc) if (U[y, px - 8:px + 9, 3] > 0).sum() >= 3]
        if d.startswith("north"):
            # from behind each column of the nape on its own (the afro's bottom slopes in the three-quarter views)
            for x in range(px - 8, px + 9):
                ys = [y for y in range(yc - 7, yc) if U[y, x, 3] > 0]
                if ys:
                    for y in range(max(ys) + 1, yc + 3): U[y, x] = U[max(ys), x]
        elif rows:
            yb = max(rows); src = U[yb].copy(); xs = [x for x in range(px - 8, px + 9) if src[x, 3] > 0]
            for y in range(yb + 1, yc + 3):
                for x in range(min(xs), max(xs) + 1):
                    if src[x, 3] > 0 and U[y, x, 3] == 0: U[y, x] = src[x]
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
# v0.17 heads_keepers: the roles. The three drawn sets; the -pfgkhold sets (the keeper's drawings, byte-identical at the
# same rectangles, plus the walk with the ball); the -pfgkdive2 sets (their atlas plus the redrawn dives, each carried
# over from the drawing it was turned from by the affine gkdive2.py stores). Variant b of gkhold is not in the ship state
# and gets no head data (the game then draws the drawn head on it).
HOLD = {"keeper_gkhold_a": "keeper", "keeper_back_gkhold_a": "keeper_back", "keeper_gkhold_c": "keeper", "keeper_back_gkhold_c": "keeper_back"}
DIVE2 = {r + "_gkdive2": r for r in ["keeper", "keeper_back"] + list(HOLD)}
ROLES = ["player", "keeper", "keeper_back"] + list(HOLD) + list(DIVE2)
# v0.17 integration: the -pfgkmoves sets (Tools/coupe/gk_moves_atlas.py: <role>_moves2 is its role's atlas as it is, every
# drawing at its rectangle, with the seven new moves' drawings in rows below; the game takes it after gkhold and gkdive2, so
# the ship state's keeper is keeper_gkhold_<v>_gkdive2_moves2). Its role's drawings keep that role's anchors; the new drawings
# are matched and finalized on their own (their takes are all new), at the role's head scale
MOVES2 = {r + "_moves2": r for r in ["keeper", "keeper_back"] + list(HOLD) + list(DIVE2)}
ROLES = ROLES + list(MOVES2)
# v0.18 anim-new (Tools/coupe/anim18_atlas.py, off until the owner picks): twins made the same way (a set as it is plus new
# drawings in rows below), so they are handled as -pfgkmoves sets are. Not in the default ROLES: name them on the command line
ANIM18 = {"player_drib18": "player", **{r + "_gk18": r for r in ["keeper_gkhold_a_gkdive2_moves2", "keeper_gkhold_c_gkdive2_moves2",
                                                                 "keeper_back_gkhold_a_gkdive2_moves2", "keeper_back_gkhold_c_gkdive2_moves2"]}}
MOVES2.update(ANIM18)
# v0.21 gkdive22 (Tools/coupe/gk22_atlas.py): the same sets with the drawings made for the match camera in rows below
GK22 = {r[:-5] + "_gk22": r for r in ANIM18 if r.endswith("_gk18")}
MOVES2.update(GK22)
# v0.21.2 gkstand22 (gk23_atlas.py; renamed to the _gk22 names when done) and v0.21.3 run22 (run22_atlas.py)
if os.path.exists(os.path.join(W98A, "keeper_gkhold_a_gkdive2_moves2_gk23.json")): MOVES2.update({r[:-5] + "_gk23": r for r in GK22})
MOVES2["player_run22"] = "player_drib18"
MOVES2["player_tk23"] = "player_run22"   # v0.23 (tackle23_atlas.py)
# H3 (1): a keeper's drawn head is bigger than the outfield head the cells are drawn from (erased / pasted area 1.29 on
# the keeper, 1.18 from behind, 1.10 on the player, with the candidate's erase): his head cells are drawn this much bigger
# about the neck point. Chosen so that D8 (median erased / pasted area, heads_checks.py) is in 0.95 .. 1.15 on every
# keeper set with this erase, the redrawn -pfgkdive2 dives (their erased heads are about 6% smaller) included: measured at
# 1.035 / 1.04, erased / unscaled pasted area is 1.18 keeper, 1.16 walk with the ball, 1.03 dives; from behind 1.17,
# 1.16, 1.02. So the window is 1.015 .. 1.041 in front and 1.007 .. 1.036 from behind.
HEAD_SCALE = {"player": 1.0, "keeper": 1.03, "keeper_back": 1.025}
SMAX = {"player": .20, "keeper": .23, "keeper_back": .20}


def NPROC():
    """worker processes for the match pools: all cores but two, or HEADS_PROCS (v0.18: a busy machine runs out of memory)"""
    return max(2, int(os.environ.get("HEADS_PROCS") or os.cpu_count() - 2))


def base_role(role):
    while role in DIVE2 or role in HOLD or role in MOVES2: role = MOVES2.get(role) or DIVE2.get(role) or HOLD[role]
    return role


# v0.17 dive mirror: a -pfgkdive2 set's redrawn dives are now its screen-left drawings only (screen-right is their mirror).
# From behind their erased heads are smaller than before (D8 0.933 at 1.025, under the gate), so the three back-set
# -pfgkdive2 sets draw the head at 1.012: D8 0.957 on their dives, 1.128 on their approved standing frames (gate 0.95 ..
# 1.15; the self test wants a keeper's scale over 1.01). Every other set keeps its base role's scale.
HEAD_SCALE_SET = {r: 1.012 for r in DIVE2 if r.startswith("keeper_back")}


def head_scale(role):
    if role in MOVES2: return head_scale(MOVES2[role])   # one scale per set: the new drawings take their role's
    return HEAD_SCALE_SET.get(role, HEAD_SCALE[base_role(role)])


def load_role(role):
    js = json.load(open(os.path.join(W98A, role + ".json")))
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA"))
    return js, a, head_mask(role, a, js)


def rk_of(v): return "%d,%d,%d,%d" % (v[0], v[1], v[3], v[4])


def takes_v2(js):
    """the takes in frame order: (content dir, take) -> [(rect key, ox, oy)] with (ox, oy) the unflipped drawing's top left
    from his feet (a flipped frame is the drawing mirrored about the feet). A take shown in two directions by a flip is
    one sequence of drawings, kept once."""
    import re
    seqs = {}
    for k, v in js["frames"].items():
        d, pose = k.split("/"); m = re.match(r"(.+)_f(\d+)(_d[lr])?$", pose)
        if not m: continue
        fl = v[2] > .5; cd = MIRROR[d] if fl else d
        ox = -(v[5] + v[3]) if fl else v[5]
        seqs.setdefault((cd, m.group(1) + (m.group(3) or "")), {})[int(m.group(2))] = (rk_of(v), ox, v[6])
    out, seen = {}, set()
    for key, fr in sorted(seqs.items()):
        seq = tuple(fr[i] for i in sorted(fr))
        sig = tuple(s[0] for s in seq)
        if sig not in seen: seen.add(sig); out[key] = list(seq)
    return out


def _refine(job):
    """a restricted match round a guess: job = (key, crop, head mask, facing, tilt, P, radius px, tilt range); the
    facing fixed, the tilt within the range, the neck point within the radius"""
    cv2 = _cv()
    from scipy.ndimage import binary_dilation
    key, crop, hm, d, ang0, P0, rp, ra = job
    R = _R; h, w = crop.shape[:2]
    a = crop.astype(np.float32) / 255.; pm = a.copy(); pm[..., :3] *= a[..., 3:4]
    if hm.sum() >= 6:
        near = binary_dilation(hm, np.ones((3, 3), bool), iterations=3); pm[~near] = 0
    img = np.dstack([pm[..., 0], pm[..., 1], pm[..., 2], pm[..., 3] * 1.5]).astype(np.float32)
    pad = np.zeros((h + 2 * R, w + 2 * R, 4), np.float32); pad[R:R + h, R:R + w] = img
    yy, xx = np.mgrid[:h, :w]
    allow = np.hypot(xx - P0[0], yy - P0[1]) <= rp
    if not allow.any(): return key, None
    best = (1e9, None)
    a0 = int(round(ang0 / 5.)) * 5
    for ang in range(a0 - ra, a0 + ra + 1, 5):
        aa = ((ang + 180) % 360) - 180
        t, m, ms = _TR[(d, aa)]
        r = cv2.matchTemplate(pad, t, cv2.TM_SQDIFF, mask=m) / max(ms, 1)
        r = np.where(allow, r[:h, :w], 1e9)
        k = int(np.argmin(r))
        if r.flat[k] < best[0]: best = (float(r.flat[k]), dict(dir=d, ang=aa, P=[k % w, k // w], s=round(float(r.flat[k]), 5)))
    return key, best[1]


def anchors(role):
    """every drawing's match (anchors_<role>.json); a -pfgkhold set matches only its own drawings (the walk with the
    ball) and takes the keeper's for the rest. H3 (3): a keeper drawing is matched over all 8 facings (the dives turn the
    head every way), the drawing's own facing first"""
    import multiprocessing as mp
    if role in DIVE2: return {}
    br = base_role(role)
    js, a, hm = load_role(role)
    rd = rects_with_dirs(js)
    known = {}
    if role in HOLD:
        known = json.load(open(os.path.join(HEADS_ART, "anchors_%s.json" % HOLD[role])))
    skip = set()
    if role in MOVES2:   # its role's drawings keep that role's anchors (heads_final_<role>); only the new ones are matched
        skip = {rk_of(v) for v in json.load(open(os.path.join(W98A, MOVES2[role] + ".json")))["frames"].values()}
    jobs = []
    for (x, y, w, h), ds in rd.items():
        k = "%d,%d,%d,%d" % (x, y, w, h)
        if k in known or k in skip: continue
        jobs.append((k, a[y:y + h, x:x + w].copy(), hm[y:y + h, x:x + w].copy(), sorted(ds)[0], br != "player"))
    print(role, len(jobs), "drawings to match", flush=True)
    res = dict(known)
    if jobs:
        with mp.Pool(nproc(), initializer=_init, initargs=(br,)) as pool:
            res.update(dict(pool.imap_unordered(_match, jobs, chunksize=8)))
    json.dump(res, open(os.path.join(HEADS_ART, "anchors_%s.json" % role), "w"))
    s = np.array([v["s"] for v in res.values() if v])
    print(role, "scores p50 %.4f p90 %.4f p99 %.4f max %.4f" % tuple(np.percentile(s, [50, 90, 99, 100])), flush=True)
    return res


def _cen(m):
    ys, xs = np.nonzero(m)
    return (float(xs.mean()), float(ys.mean())) if len(xs) >= 6 else None


def finalize(role):
    """the anchors a game draw uses (heads_final_<role>.json), per drawing:
    - a match is trusted on its score, the head mask under the matched head and its hair (as before);
    - H2: the gaps of a take are filled in feet space (the drawing's offset from his feet added, so a trimmed rectangle
      does not move the head), from the trusted frames on either side, then matched again round that guess (the facing
      fixed, 6 px, 20 degrees) and taken if that match passes a looser limit; else the guess stays ("fill");
    - H6: a take is all or nothing: every frame of a take with any anchor gets one (repeated until no take changes);
    - H5: per take, the facing is the mode of 5 frames and a switch must hold 3 (frames whose facing changes are matched
      again with it); then the neck point's offset from the drawn head's middle and the tilt are a running median of 3
      (single-frame pops go; real motion stays, the drawn head carries it)"""
    import multiprocessing as mp
    if role in DIVE2: return finalize_dive2(role)
    br = base_role(role)
    js, a, hm = load_role(role)
    atlas = a   # (a is a pair of points further down)
    src_final = None; old = set(); js_full = js
    if role in MOVES2:
        # a -pfgkmoves set: its role's drawings take that role's final anchors as they are; the rest of this runs on the new
        # drawings and their takes only
        old = {rk_of(v) for v in json.load(open(os.path.join(W98A, MOVES2[role] + ".json")))["frames"].values()}
        src_final = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % MOVES2[role])))["final"]
        js = dict(js, frames={k: v for k, v in js["frames"].items() if rk_of(v) not in old})
        # (integration) but the takes are the whole set's: a new drawing in an old take (a re-packed gk_hold_walk frame)
        # is filled from its role's anchors either side, and old drawings are never changed here
    anc = json.load(open(os.path.join(HEADS_ART, "anchors_%s.json" % role)))
    T = base_templates(br)
    crops = {}
    for v in js_full["frames"].values():
        k = rk_of(v)
        if k not in crops: x, y, w, h = v[0], v[1], v[3], v[4]; crops[k] = (a[y:y + h, x:x + w], hm[y:y + h, x:x + w])
    met, ok = {}, {}
    for rk, v in anc.items():
        if not v or rk not in crops: ok[rk] = False; continue
        pr, cov, hf = metrics(crops[rk][0], crops[rk][1], v, T[v["dir"]])
        met[rk] = (round(pr, 3), round(cov, 3), round(hf, 3))
        ok[rk] = v["s"] <= SMAX[br] and pr >= .6 and cov >= .4 and hf >= .2
    final = {rk: dict(dir=v["dir"], ang=float(v["ang"]), P=[float(v["P"][0]), float(v["P"][1])], s=v["s"], src="match") for rk, v in anc.items() if v and ok.get(rk) and rk not in old}
    if src_final is not None: final.update({rk: dict(v) for rk, v in src_final.items() if rk in old})
    cen = {rk: _cen(c[1]) for rk, c in crops.items()}
    seqs = takes_v2(js_full)
    feet = lambda P, ox, oy: (P[0] + ox, P[1] + oy)
    # a trusted frame whose offset from the drawn head is > 4 px off both trusted neighbours' in its take is not trusted
    for key, seq in seqs.items():
        for i, (rk, ox, oy) in enumerate(seq):
            if rk not in final or cen[rk] is None or rk in old: continue
            nb = [seq[j] for j in (i - 1, i + 1) if 0 <= j < len(seq) and seq[j][0] in final and seq[j][0] != rk and cen[seq[j][0]] is not None]
            if len(nb) < 2: continue
            r0 = np.subtract(final[rk]["P"], cen[rk])
            if all(np.hypot(*(r0 - np.subtract(final[n[0]]["P"], cen[n[0]]))) > 4 for n in nb): final.pop(rk)
    pool = mp.Pool(nproc(), initializer=_init, initargs=(br,))
    def rematch(guesses, rp, ra, limit):
        jobs = [(rk, crops[rk][0], crops[rk][1], g["dir"], g["ang"], g["P"], rp, ra) for rk, g in guesses.items()]
        got = dict(pool.imap_unordered(_refine, jobs, chunksize=8)) if jobs else {}
        out = {}
        for rk, g in guesses.items():
            r = got.get(rk)
            if r and r["s"] <= limit:
                pr, cov, hf = metrics(crops[rk][0], crops[rk][1], r, T[r["dir"]])
                if pr >= .5: out[rk] = dict(dir=r["dir"], ang=float(r["ang"]), P=[float(r["P"][0]), float(r["P"][1])], s=r["s"], src=g["src"] + "+match"); continue
            out[rk] = g
        return out
    # fill, in feet space; repeated while a take gains anchors through a drawing it shares with another
    for _ in range(4):
        guesses = {}
        for key, seq in seqs.items():
            have = [i for i, s in enumerate(seq) if s[0] in final]
            if not have or len(have) == len(seq): continue
            for i, (rk, ox, oy) in enumerate(seq):
                if rk in final or rk in guesses or rk in old: continue
                lo = max((j for j in have if j < i), default=None); hi = min((j for j in have if j > i), default=None)
                if lo is None or hi is None:
                    j = lo if lo is not None else hi; A = final[seq[j][0]]
                    Pf = feet(A["P"], seq[j][1], seq[j][2])
                    guesses[rk] = dict(dir=A["dir"], ang=A["ang"], P=[Pf[0] - ox, Pf[1] - oy], src="hold"); continue
                A, B = final[seq[lo][0]], final[seq[hi][0]]; q = (i - lo) / (hi - lo)
                PA, PB = feet(A["P"], seq[lo][1], seq[lo][2]), feet(B["P"], seq[hi][1], seq[hi][2])
                da = ((B["ang"] - A["ang"] + 180) % 360) - 180
                guesses[rk] = dict(dir=A["dir"] if q < .5 else B["dir"], ang=((A["ang"] + da * q + 180) % 360) - 180,
                                   P=[PA[0] * (1 - q) + PB[0] * q - ox, PA[1] * (1 - q) + PB[1] * q - oy], src="lerp")
        if not guesses: break
        final.update(rematch(guesses, 6, 20, SMAX[br] * 1.5))
    # H5: facing, then offset and tilt
    locked = set()
    for key, seq in seqs.items():
        rks = [s[0] for s in seq]
        if not all(rk in final for rk in rks) or len(rks) < 3: continue
        f0 = [final[rk]["dir"] for rk in rks]
        n = len(f0); fm = []
        for i in range(n):
            win = f0[max(0, i - 2):i + 3]
            fm.append(max(set(win), key=lambda d: (win.count(d), d == f0[i])))
        # runs shorter than 3 frames take the longer neighbour's facing
        changed = True
        while changed:
            changed = False
            runs = []; i = 0
            while i < n:
                j = i
                while j + 1 < n and fm[j + 1] == fm[i]: j += 1
                runs.append((i, j)); i = j + 1
            if len(runs) < 2: break
            for ri, (i, j) in enumerate(runs):
                if j - i + 1 >= 3: continue
                nbs = [runs[k] for k in (ri - 1, ri + 1) if 0 <= k < len(runs)]
                bi, bj = max(nbs, key=lambda r: r[1] - r[0])
                for k in range(i, j + 1): fm[k] = fm[bi]
                changed = True; break
        redo = {}
        for i, rk in enumerate(rks):
            if rk in locked or rk in old: continue
            if fm[i] != final[rk]["dir"]:
                g = dict(final[rk]); g["dir"] = fm[i]; g["src"] = final[rk]["src"] + "+facing"; redo[rk] = g
        final.update(rematch(redo, 3, 30, 9.))
        locked.update(rks)
    # single-frame pops (H5): a frame whose neck point (feet space) is more than 2.5 px off the middle of its two
    # neighbours while they agree (within 4 px), or whose tilt is more than 20 degrees off both, is matched again round
    # that middle (3 px, 15 degrees) and else takes it. (A running median against the head mask's centre was tried: the
    # head mask also holds a knee's shadow or the shorts' dark folds, and its centre jumps.)
    guesses, seen = {}, set()
    for key, seq in seqs.items():
        rks = [s_[0] for s_ in seq]
        if len(rks) < 3 or not all(rk in final for rk in rks): continue
        Pf = [feet(final[rk]["P"], ox, oy) for rk, ox, oy in seq]
        for i in range(1, len(seq) - 1):
            rk = rks[i]
            if rk in seen or rk in old or rk in (rks[i - 1], rks[i + 1]): continue
            a, b = Pf[i - 1], Pf[i + 1]
            mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            ta, tb, t0 = final[rks[i - 1]]["ang"], final[rks[i + 1]]["ang"], final[rk]["ang"]
            dab = ((tb - ta + 180) % 360) - 180; tm = ((ta + dab / 2 + 180) % 360) - 180
            spikeP = math.hypot(a[0] - b[0], a[1] - b[1]) < 4 and math.hypot(Pf[i][0] - mid[0], Pf[i][1] - mid[1]) > 2.5
            spikeT = abs(dab) <= 20 and abs(((t0 - tm + 180) % 360) - 180) > 20
            if not (spikeP or spikeT): continue
            seen.add(rk); ox, oy = seq[i][1], seq[i][2]
            g = dict(final[rk]); g["src"] = final[rk]["src"] + "+pop"
            if spikeP: g["P"] = [mid[0] - ox, mid[1] - oy]
            if spikeT: g["ang"] = tm
            guesses[rk] = g
    if guesses:
        got = rematch({rk: dict(g, src=g["src"]) for rk, g in guesses.items()}, 3, 15, SMAX[br] * 1.5)
        final.update(got)
        print(role, "single-frame pops matched again: %d (%d matched)" % (len(guesses), sum(1 for v in got.values() if v["src"].endswith("+match"))), flush=True)
    pool.close(); pool.join()
    if src_final is not None: final = {rk: v for rk, v in final.items() if rk not in old}
    for v in final.values():
        v["ang"] = round(v["ang"], 1); v["P"] = [round(v["P"][0], 2), round(v["P"][1], 2)]
    snap(role, final)
    refit(role, final, js, atlas, hm, br)
    fix(role, final)
    # takes the checks failed (heads_checks.py writes heads_drop_<role>.json): their drawings keep the drawn head, the
    # whole take, unless another (passing) take uses the drawing too. A -pfgkhold set takes its keeper set's list too (the
    # same drawings at the same keys; its own checks look at the new drawings only)
    dropped = 0
    drop = set()
    for r in [role] + ([HOLD[role]] if role in HOLD else []):
        dp = os.path.join(HEADS_ART, "heads_drop_%s.json" % r)
        if os.path.exists(dp): drop |= set(map(tuple, json.load(open(dp))))
    if drop:
        keep = {s[0] for key, seq in seqs.items() if tuple(key) not in drop for s in seq}
        for key, seq in seqs.items():
            if tuple(key) not in drop: continue
            for rk, _, _ in seq:
                if rk in final and rk not in keep: final.pop(rk); dropped += 1
    ndbl = drop_doubles(role, final, js, atlas, hm, br)
    n = len({rk_of(v) for v in js["frames"].values()}); src = {}
    for v in final.values(): src[v["src"]] = src.get(v["src"], 0) + 1
    print(role, "drawings %d: anchored %d %s, drawn head kept %d (%d dropped by the checks, %d by the double-heads rule)" % (n, len(final), src, n - len(final), dropped, ndbl), flush=True)
    if src_final is not None:
        allf = dict(src_final); allf.update(final); final = allf
        # no take half anchored (D7): a take with a drawing left without an anchor puts its new drawings on the drawn head
        nmix, changed = 0, True
        while changed:
            changed = False
            for key, seq in seqs.items():
                r = [s_[0] for s_ in seq]
                if any(x in final for x in r) and not all(x in final for x in r):
                    for x in r:
                        if x not in old and final.pop(x, None) is not None: nmix += 1; changed = True
        print(role, "with its role's drawings: anchored %d (%d new drawings of half-anchored takes on the drawn head)" % (len(final), nmix), flush=True)
    json.dump({"final": final, "metrics": met}, open(os.path.join(HEADS_ART, "heads_final_%s.json" % role), "w"))
    return final


def _dbl(job):
    """one drawing for drop_doubles: (rk, erased texels, of them under the pasted France head, hidden flag)"""
    rk, crop, hmc, v, scale = job
    t = _T[v["dir"]]
    o = erase_ops(crop, hmc, v, t)
    fl = head_flags(crop, hmc, o, v, t)
    o, _ = plug_holes(crop, o, v, fl, scale)
    E1 = o[0] == 1
    import heads_checks as HC
    c = HC.cell("mullet", DIRS8.index(v["dir"]), int(round(v["ang"])), False, scale)
    ov = 0
    if c is not None:
        im, (px, py) = c
        x0, y0 = int(round(v["P"][0] + .5 - px)), int(round(v["P"][1] + .5 - py))
        h, w = E1.shape; U = np.zeros((h, w), bool)
        a0, b0, a1, b1 = max(0, x0), max(0, y0), min(w, x0 + im.shape[1]), min(h, y0 + im.shape[0])
        if a1 > a0 and b1 > b0: U[b0:b1, a0:a1] = im[b0 - y0:b1 - y0, a0 - x0:a1 - x0, 3] > 100
        ov = int((U & E1).sum())
    return rk, int(E1.sum()), ov, bool(fl & 4)


DBL_MIN = 30


def drop_doubles(role, final, js, a, hm, br, only=None):
    """v0.17 sign-off (Fable, must-fix 1: double heads the checks could not see). Where the drawn head is hidden behind his
    arms or seen from above, an anchor with no hidden flag erases next to nothing and the new head is pasted beside his body,
    the drawn head still there between his arms. Such a drawing (an anchor, not flagged hidden, under DBL_MIN texels erased or
    none of them under the pasted France head, as heads_checks.py DH counts it) puts its whole take on the drawn head, and so
    does any take that shares a drawing with it (no take is left half anchored: D7). only: the drawings to test (a -pfgkdive2
    set's redrawn ones; the rest were tested in their own set). Returns how many drawings lost their anchor"""
    import multiprocessing as mp
    rks = [rk for rk in final if only is None or rk in only]
    if not rks: return 0
    sc = head_scale(role); jobs = []
    for rk in rks:
        x, y, w, h = map(int, rk.split(","))
        jobs.append((rk, a[y:y + h, x:x + w], hm[y:y + h, x:x + w], final[rk], sc))
    with mp.Pool(nproc(), initializer=_init, initargs=(br,)) as pool:
        got = list(pool.imap_unordered(_dbl, jobs, chunksize=16))
    bad = {rk for rk, e1, ov, hid in got if not hid and ((e1 < DBL_MIN and not final[rk].get("small")) or ov == 0)}   # (v0.18: a small one cleared whole, refit)
    if not bad: return 0
    seqs = takes_v2(js)
    off = set(bad); changed = True
    while changed:
        changed = False
        for key, seq in seqs.items():
            r = [s_[0] for s_ in seq]
            if any(x in off for x in r) and not all(x in off for x in r): off.update(r); changed = True
    n = 0
    for rk in off:
        if final.pop(rk, None) is not None: n += 1
    takes = sorted({"/".join(k) for k, seq in seqs.items() if any(s_[0] in off for s_ in seq)})
    print(role, "double heads: %d drawings (%s) -> %d takes on the drawn head: %s" % (len(bad), ", ".join(sorted(bad)[:4]), len(takes), takes[:12]), flush=True)
    return n


def nproc():
    """worker processes (each holds the atlas: about 1.5 GB for the player set); HEADS_WORKERS caps them (v0.18: other
    helpers run on this PC too)"""
    return int(os.environ.get("HEADS_WORKERS") or max(2, os.cpu_count() - 2))


REFIT_NEAR = 40   # v0.18: texels a small drawn head's refit neck point may be from each neighbouring frame's (from his feet)
REFIT_LEFT = 20   # v0.18: texels of the drawn head's hair a drawing may keep after its erase before its anchor is fitted again


def look_hair(role):
    """v0.18 anim-fix: the drawn (France) hair of a set, as the game recolours it: its look map's hair weight (looks.py: G).
    Any of it left after the erase is drawn in the man's own hair colour in the mullet's shape (the owner's "brown hair")"""
    return np.asarray(Image.open(os.path.join(W98A, role + "_looks.png")).convert("RGBA"))[..., 1] >= 128


def _hair_left(crop, hmc, hairc, v):
    """(drawn hair texels the game still shows with anchor v (all of them without one), texels the erase clears)"""
    vis = hairc & (crop[..., 3] >= 96)
    if v is None: return int(vis.sum()), 0
    o = erase_ops(crop, hmc, v, _T[v["dir"]])[0]
    return int((vis & (o == 0)).sum()), int((o == 1).sum())


def _refit(job):
    """one drawing for refit: (rk, new anchor or None, hair left before, after)"""
    from scipy.ndimage import label, binary_dilation
    rk, crop, hmc, hairc, cdir, cur = job
    l0, e0 = _hair_left(crop, hmc, hairc, cur)
    # (or the drawing shows drawn hair and next to nothing is cleared: the head pasted beside him, the drawn one between his
    # arms or smeared over with the body copied onto it)
    if not (l0 >= REFIT_LEFT or (e0 < DBL_MIN and _hair_left(crop, hmc, hairc, None)[0] >= 6)): return rk, None, l0, l0, False, False
    # the drawn head is the part of the head mask that holds his drawn hair: the atlas's head mask also takes a bent knee or a
    # thigh (skin next to the dark shorts reads as a face under hair), and the first match sat there on 150 lying keeper
    # drawings (the new head drawn behind his knee, the drawn head left as it was)
    lab, n = label(binary_dilation(hmc | hairc, np.ones((3, 3), bool)), np.ones((3, 3)))
    keep = np.zeros(hmc.shape, bool)
    for i in range(1, n + 1):
        c = lab == i
        if (c & hairc).sum() >= 6: keep |= c
    hm2 = keep & (hmc | hairc) & (crop[..., 3] > 0)
    small = bool(hm2.sum() < 2 * DBL_MIN)
    if hm2.sum() < 12: return rk, None, l0, l0, True, small
    _, r = _match((rk, crop, hm2, cdir, True))
    if r is None: return rk, None, l0, l0, True, small
    v = dict(dir=r["dir"], ang=float(r["ang"]), P=[float(r["P"][0]), float(r["P"][1])], s=r["s"])
    l1, e1 = _hair_left(crop, hmc, hairc, v)
    ok = e1 >= DBL_MIN and l1 < REFIT_LEFT and (l1 < l0 or (e0 < DBL_MIN and l1 <= l0))
    if not ok and hm2.sum() < 2 * DBL_MIN and l1 <= 2:
        # a drawn head that shows only a little (S volley_01 f11: under his legs, 17 texels of hair): the erase can not clear
        # DBL_MIN, so it counts as small, and is taken when it clears it all (no drawn head is left beside the new one)
        o = erase_ops(crop, hmc, v, _T[v["dir"]])[0]
        if int((hm2 & (o == 0)).sum()) <= 3: v["small"] = True; ok = True
    return rk, (v if ok else None), l0, l1, True, small


def refit(role, final, js, a, hm, br, only=None):
    """v0.18 anim-fix (owner: "fix the brown hair dives", "make sure all the hairs look good"): a drawing whose erase leaves
    REFIT_LEFT or more texels of the drawn hair (its anchor is off the drawn head: on a knee, or beside the body) is matched
    again on the drawn head alone (the head mask's parts holding drawn hair, every facing), and takes that anchor when it
    leaves less of the drawn hair and under REFIT_LEFT. only: the drawings to look at. Returns how many changed"""
    import multiprocessing as mp
    hair = look_hair(role)
    rks = [rk for rk in final if only is None or rk in only]
    if not rks: return 0
    dirs = {}
    for k, v in js["frames"].items():
        d = k.split("/")[0]; dirs.setdefault(rk_of(v), MIRROR[d] if v[2] > .5 else d)
    jobs = []
    for rk in rks:
        x, y, w, h = map(int, rk.split(","))
        jobs.append((rk, a[y:y + h, x:x + w], hm[y:y + h, x:x + w], hair[y:y + h, x:x + w], dirs.get(rk, final[rk]["dir"]), final[rk]))
    with mp.Pool(nproc(), initializer=_init, initargs=(br,)) as pool:
        got = list(pool.imap_unordered(_refit, jobs, chunksize=16))
    # a new neck point of a small drawn head far from either neighbour's in its take (texels from his feet, as drawn) is on
    # something else that reads as hair (E throwin_03 f05: his head hidden behind his arms, the dark of his boot in the look
    # map and the head mask; S volley_01 f11: upside down, his head under his body, the fit on his boots at the top)
    feet = lambda k, P: (js["frames"][k][5] + (js["frames"][k][3] - P[0] if js["frames"][k][2] > .5 else P[0]), js["frames"][k][6] + P[1])
    seqs = collections.defaultdict(list)
    for k in js["frames"]:
        d_, p_ = k.split("/"); m_ = re.match(r"(.+)_f(\d+)(_d[lr])?$", p_)
        if m_: seqs[(d_, m_.group(1) + (m_.group(3) or ""))].append((int(m_.group(2)), k))
    near = collections.defaultdict(list)   # rk -> (its key, the neighbour keys)
    for s_ in seqs.values():
        s_.sort()
        for i_, (_, k) in enumerate(s_):
            near[rk_of(js["frames"][k])].append((k, [s_[j][1] for j in (i_ - 1, i_ + 1) if 0 <= j < len(s_)]))
    # (against the neighbours' anchors as they are after their own refit: the big drawn heads are fitted first, so a take
    # whose frames either side were off the head too (front gk_dive_low_00 f07 / f09 round f08) is measured on its new heads)
    def far(rk, v):
        ds = []
        for k, nb in near.get(rk, []):
            for kn in nb:
                a_ = final.get(rk_of(js["frames"][kn]))
                if a_ and rk_of(js["frames"][kn]) != rk:
                    p, q = feet(k, v["P"]), feet(kn, a_["P"]); ds.append(math.hypot(p[0] - q[0], p[1] - q[1]))
        return bool(ds) and max(ds) > REFIT_NEAR
    n = 0; tried = 0; left0 = left1 = 0; nfar = 0
    nhid = 0
    for rk, v, l0, l1, tr, small in sorted(got, key=lambda g: g[5]):
        if not tr: continue
        tried += 1; left0 += l0
        # (a small drawn head only: a fit on 2 * DBL_MIN or more texels of drawn head and hair is on his head, and its take's
        # other frames may be the ones off it, E throwin_01 f05-f06 with the ball behind his head)
        if v is not None and small and far(rk, v): v = None; nfar += 1
        if v is None and small and rk in final:
            # no fit, and the drawn head shows only a little (E throwin_03 f05: behind his arms; S volley_01 f11: under his
            # legs): the anchor it has (from the take's frames either side) is flagged hidden, so the new head stays behind
            # him as the drawn one does (head_flags), not pasted beside him as a second head
            final[rk] = dict(final[rk], hidden=True); nhid += 1
        if v is not None:
            final[rk] = dict(v, src="refit", hl=[l0, l1]); n += 1; left1 += l1
        else: left1 += l0
    print(role, "refit: %d drawings show the drawn hair, %d fitted again (hair shown %d -> %d texels; %d fits far from the take's heads left out; %d small drawn heads flagged hidden)" % (tried, n, left0, left1, nfar, nhid), flush=True)
    return n


def fix(role, final):
    """v0.21.2: what the checks still measured after the refit (heads_checks.py --fix writes heads_fix_<role>.json): a refit or held
    drawing is never moved by snap (the refit throws the snap away), so six dives lost their own heads over ten drawings 4 to 8
    texels off. Their neck points move by that rest here, last"""
    p = os.path.join(HEADS_ART, "heads_fix_%s.json" % role); n = 0
    if not os.path.exists(p): return 0
    for rk, (ex, ey) in json.load(open(p)).items():
        v = final.get(rk)
        if v is not None: v["P"] = [round(v["P"][0] - ex, 2), round(v["P"][1] - ey, 2)]; v["src"] += "+fix"; n += 1
    print(role, "neck points moved after the refit: %d" % n, flush=True); return n


def snap(role, final):
    """v0.17 heads_keepers (D2): the checks' offsets (heads_checks.py --snap writes heads_snap_<role>.json: per drawing, how far
    the pasted France head's middle sat from the middle of the head the erase took, when 1.5 to 24 texels, or how far a
    floating head is from the body): the neck point moves back by it. A -pfgkhold set takes its keeper set's offsets too (the shared drawings)"""
    n = 0
    for r in [role] + ([HOLD[role]] if role in HOLD else []):
        sp = os.path.join(HEADS_ART, "heads_snap_%s.json" % r)
        if not os.path.exists(sp): continue
        for rk, (ex, ey) in json.load(open(sp)).items():
            v = final.get(rk)
            if v is None: continue
            v.setdefault("P0", list(v["P"]))   # before the checks moved it (a -pfgkdive2 redraw starts from here: its own snaps)
            v["P"] = [round(v["P"][0] - ex, 2), round(v["P"][1] - ey, 2)]; v["src"] += "+snap"; n += 1
    if n: print(role, "neck points moved by the checks' offsets: %d" % n, flush=True)
    return n


def finalize_dive2(role):
    """a -pfgkdive2 set: the approved drawings keep their set's anchors (same rectangles); a redrawn one gets the anchor
    of the drawing it was turned from, through gkdive2_xf (the affine from that rectangle to the new one; the tilt turns
    the other way to the drawing's turn, a mirrored drawing mirrors facing and tilt)"""
    srole = DIVE2[role]
    js = json.load(open(os.path.join(W98A, role + ".json")))
    sjs = json.load(open(os.path.join(W98A, srole + ".json")))
    sfin = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % srole)))["final"]
    xf = js.get("gkdive2_xf", {})
    final = {}
    for k, v in js["frames"].items():
        rk = rk_of(v)
        if rk in final: continue
        if rk in sfin: final[rk] = dict(sfin[rk]); continue
        x = xf.get(k)
        if not x or x[3] is None: continue
        se = sjs["frames"].get(x[0])
        A = sfin.get(rk_of(se)) if se else None
        if not A: continue
        M = x[3]; mir = bool(x[1]); deg = float(x[2])
        # the source anchor before its own set's snap: the redraw is measured and snapped on its own (heads_snap_<role>),
        # so a snap of the source drawing must not move it again
        P0 = A.get("P0", A["P"]); px, py = P0[0] + .5, P0[1] + .5
        X, Y = M[0] * px + M[1] * py + M[2], M[3] * px + M[4] * py + M[5]
        ang = ((((-A["ang"]) if mir else A["ang"]) - deg + 180) % 360) - 180
        final[rk] = dict(dir=MIRROR[A["dir"]] if mir else A["dir"], ang=round(ang, 1), P=[round(X - .5, 2), round(Y - .5, 2)], src="xf:" + A["src"].replace("+snap", ""))
        if A.get("small"): final[rk]["small"] = True
    # (v0.18 anim-fix: not a drawing turned from a refit one: its set's snap was measured against the anchor before the refit)
    snap(role, {rk: v for rk, v in final.items() if v["src"].startswith("xf") and not v["src"].startswith("xf:refit")})
    # takes the checks failed keep the drawn head (as finalize)
    dp = os.path.join(HEADS_ART, "heads_drop_%s.json" % role)
    if os.path.exists(dp):
        drop = set(map(tuple, json.load(open(dp)))); seqs = takes_v2(js)
        keep = {s[0] for key, seq in seqs.items() if tuple(key) not in drop for s in seq}
        for key, seq in seqs.items():
            if tuple(key) in drop:
                for rk, _, _ in seq:
                    if rk not in keep: final.pop(rk, None)
    a = np.asarray(Image.open(os.path.join(W98A, role + ".png")).convert("RGBA")); hm = head_mask(role, a, js)
    refit(role, final, js, a, hm, base_role(role), only={rk for rk, v in final.items() if v["src"].startswith("xf")})
    ndbl = drop_doubles(role, final, js, a, hm, base_role(role), only={rk for rk, v in final.items() if v["src"].startswith("xf") or v["src"] == "refit"})
    n = len({rk_of(v) for v in js["frames"].values()})
    print(role, "drawings %d: anchored %d (redrawn: %d), drawn head kept %d (%d by the double-heads rule)" % (n, len(final), sum(1 for v in final.values() if v["src"].startswith("xf")), n - len(final), ndbl), flush=True)
    json.dump({"final": final, "metrics": {}}, open(os.path.join(HEADS_ART, "heads_final_%s.json" % role), "w"))
    return final


# ---------------------------------------------------------------------------------------------------------------------
# erase ops and the Python replica of the game's draw
def warp_footprint(t, anc, shape):
    """the base template's alpha moved onto a drawing by its anchor (facing, tilt, neck point)"""
    return warp_rgba(t, anc, shape)[..., 3]


def warp_rgba(t, anc, shape):
    """the base template (the drawn head) moved onto a drawing by its anchor: premultiplied RGBA float"""
    R = int(np.ceil(np.hypot(*t["rgba"].shape[:2]))) + 2
    c = rot_canvas(t["rgba"], t["P"], anc["ang"], R)
    out = np.zeros(shape + (4,), np.float32)
    px, py = int(round(anc["P"][0])), int(round(anc["P"][1]))
    x0, y0 = px - R, py - R
    h, w = shape
    a0, b0 = max(0, x0), max(0, y0); a1, b1 = min(w, x0 + 2 * R + 1), min(h, y0 + 2 * R + 1)
    if a1 > a0 and b1 > b0: out[b0:b1, a0:a1] = c[b0 - y0:b1 - y0, a0 - x0:a1 - x0]
    return out


def erase_ops(crop, hm, anc, t, band=True):
    """per pixel of a drawing: 0 keep, 1 clear, 2 copy from (dx, dy). The drawn head = head mask inside the matched head
    (grown 2 px); the part of it under the collar line (along the head's own axis) is hair over the shoulders, which takes
    the body pixel below it (along the axis), else it is cleared.
    v0.17 heads_keepers: H4: the erase also takes the head mask's soft outline ring and its hair colours within 3 px of
    it, and then any bit of the body the erase cut off (under 40 px, mostly head mask or hair: the specks that sat on the
    new head); H8: the neck skin in the 2 rows just above the collar line (within 4 px of the neck) stays, so a narrower
    new neck closes on it and no grass shows between chin and collar (band=False: no band)"""
    from scipy.ndimage import binary_dilation, label
    h, w = hm.shape
    fp = warp_footprint(t, anc, (h, w)) > .2
    opq = crop[..., 3] > 0
    # a hand or arm raised by his head is skin the head mask took with the face: skin more than 1 px outside the matched
    # head is never erased (a throw-in's hands, a celebration's fists stay whole)
    out = is_skin(crop) & ~binary_dilation(fp, np.ones((3, 3), bool))
    lab_l, n_l = label(out, np.ones((3, 3)))
    big = np.bincount(lab_l.ravel(), minlength=n_l + 1) >= 12; big[0] = False
    limb = big[lab_l]   # 12 px or more of skin past the head: a hand or an arm (a strip of the old face's edge or an ear is less)
    if limb.any():
        # ... and its hand in front of the head (a throw-in's, a celebration's): the limb's skin carried on where the drawn
        # head (the France head laid on by the anchor) has no skin, so the hand stays whole and covers the new head; the
        # face and the neck (the template's skin, grown 1 px) are never taken
        tw = warp_rgba(t, anc, (h, w)); ta = tw[..., 3]
        t8 = np.dstack([np.clip(tw[..., :3] / np.maximum(ta[..., None], 1e-3) * 255, 0, 255), (ta > .5) * 255]).astype(np.uint8)
        tface = binary_dilation((ta > .5) & is_skin(t8), np.ones((3, 3), bool))
        ok = is_skin(crop) & ~tface
        for _ in range(12):
            nxt = limb | (binary_dilation(limb, np.ones((3, 3), bool)) & ok)
            if (nxt == limb).all(): break
            limb = nxt
    E = hm & binary_dilation(fp, np.ones((3, 3), bool), iterations=2) & opq & ~limb
    hh, ch, l = hsv(crop); hairish = hm & opq & (((l < .36) & (hh < 35)) | (l < .2))
    reach = binary_dilation(fp, np.ones((3, 3), bool), iterations=8)
    for _ in range(6): E |= binary_dilation(E, np.ones((3, 3), bool)) & hairish & reach
    # H4: the outline ring and the erased hair's colours next to it (never his skin)
    if E.any():
        ring = binary_dilation(E, np.ones((3, 3), bool), iterations=3) & hm & opq & ~E & ~limb
        pal = crop[E & hairish][:, :3].astype(int)
        if len(pal): pal = pal[::max(1, len(pal) // 160)]
        if ring.any():
            ys, xs = np.nonzero(ring)
            soft = (crop[ys, xs, 3] < 255) & ~is_skin(crop)[ys, xs]
            near = (np.abs(crop[ys, xs, None, :3].astype(int) - pal[None]).sum(-1).min(1) <= 24) if len(pal) else np.zeros(len(ys), bool)
            sel = soft | near; E[ys[sel], xs[sel]] = True
    th = math.radians(anc["ang"]); ux, uy = -math.sin(th), math.cos(th)        # the head's "down" (toward the body) on screen
    Px, Py = anc["P"][0] + .5, anc["P"][1] + .5
    yy, xx = np.mgrid[:h, :w]
    along = (xx + .5 - Px) * ux + (yy + .5 - Py) * uy
    across = (xx + .5 - Px) * uy - (yy + .5 - Py) * ux
    if band:
        E &= ~(is_skin(crop) & (along >= -2.5) & (along < 0) & (np.abs(across) <= 4))
    # the old head's faint outline just past its head mask (alpha under 128 next to the erase: a ghost line by the neck)
    if E.any():
        E |= binary_dilation(E, np.ones((3, 3), bool)) & opq & (crop[..., 3] < 128) & ~limb & ~(is_skin(crop) & (along >= -2.5) & (along < 0) & (np.abs(across) <= 4))
    op = np.zeros((h, w), np.uint8); dx = np.zeros((h, w), np.int8); dy = np.zeros((h, w), np.int8)
    keep = opq & ~E
    solid = keep & (crop[..., 3] >= 200)   # a copy takes a solid pixel (a soft one left a see-through ghost of the collar)
    for y, x in zip(*np.nonzero(E)):
        if along[y, x] < 0: op[y, x] = 1; continue
        src = None
        for s in range(1, 9):
            xq, yq = int(round(x + ux * s)), int(round(y + uy * s))
            if 0 <= xq < w and 0 <= yq < h and solid[yq, xq]: src = (xq - x, yq - y); break
        if src: op[y, x] = 2; dx[y, x], dy[y, x] = src
        else: op[y, x] = 1
    # H4: the specks the erase left: parts of the figure's main body now cut off from it
    body = apply_ops(crop, op, dx, dy)[..., 3] > 0
    lab, n = label(body, np.ones((3, 3)))
    if n > 1:
        sz = np.bincount(lab.ravel()); sz[0] = 0; main = sz.argmax()
        lo, no = label(opq, np.ones((3, 3))); so = np.bincount(lo.ravel()); so[0] = 0; mainO = lo == so.argmax()
        sk = is_skin(crop)
        kb, kw = is_kit(crop, "blue"); ky, _ = is_kit(crop, "yellow"); kitc = (kb | kw | ky) & (crop[..., 3] >= 128)   # jersey, collar (a sleeve's bit stays)
        for i in range(1, n + 1):
            if i == main or sz[i] >= 40: continue
            c = lab == i
            if not (c & mainO).any() or not (c & reach).any(): continue
            # old hair, not a hand or a sleeve: little skin, little kit; or a crumb (under 6 px: an ear's edge, a lock); or
            # mostly the head mask (the old face where the anchor sat off it: a hand is joined to its arm, not cut off)
            cs = c & (crop[..., 3] >= 128); ns = max(1, int(cs.sum()))
            if sz[i] < 6 or ((cs & sk).sum() < .3 * ns and (cs & kitc).sum() < .3 * ns) or (c & hm).sum() >= .6 * c.sum():
                op[c] = 1; dx[c] = 0; dy[c] = 0
        # a hand the erase cut off from its arm (a fist before the face: the forearm crossed the old face): the shortest
        # way back to the body through the erased pixels stays as drawn (grown 1 px over the erased skin), so the forearm
        # crosses the new head as it crossed the old one
        body = apply_ops(crop, op, dx, dy)[..., 3] > 0
        lab, n = label(body, np.ones((3, 3)))
        if n > 1:
            sz = np.bincount(lab.ravel()); sz[0] = 0; main = sz.argmax()
            gone = (op > 0) & opq
            for i in range(1, n + 1):
                if i == main: continue
                c = lab == i
                if (c & sk).sum() < .3 * c.sum() or not (c & mainO).any(): continue
                path = _shortest(c, lab == main, gone, 12)
                if path is None: continue
                path |= binary_dilation(path, np.ones((3, 3), bool)) & gone & sk
                op[path] = 0; dx[path] = 0; dy[path] = 0
    return op, dx, dy


def _shortest(src, dst, through, limit):
    """the pixels of the shortest 8-connected way from mask src to mask dst through mask through (at most limit steps)"""
    from collections import deque
    h, w = src.shape; prev = {}; q = deque()
    for y, x in zip(*np.nonzero(src)): prev[(y, x)] = None; q.append((y, x, 0))
    while q:
        y, x, k = q.popleft()
        if k >= limit: continue
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                yq, xq = y + oy, x + ox
                if (oy or ox) and 0 <= yq < h and 0 <= xq < w and (yq, xq) not in prev:
                    if dst[yq, xq]:
                        out = np.zeros_like(src); p = (y, x)
                        while p is not None and not src[p]: out[p] = True; p = prev[p]
                        return out
                    if through[yq, xq]: prev[(yq, xq)] = (y, x); q.append((yq, xq, k + 1))
    return None


def head_flags(crop, hm, ops, anc, t):
    """bit 0: his head is drawn in front of the body (the drawn head lay over his torso or arm: its erased area is ringed
    by the body and its own dark outline runs along that edge); bit 1: the hanging hair goes behind the body (he faces
    the camera, or his head is hidden); bit 2: the head is hidden behind his arms or body in the drawing (the drawn head
    replica under the body is covered over 35%), so the new one stays behind them (H3 (2), H6, H9 (2))"""
    from scipy.ndimage import binary_dilation
    op, dx, dy = ops
    flags = 2 if anc["dir"] in ("south", "south-east", "south-west") else 0
    if anc.get("hidden"): return flags | 4 | 2   # (v0.18 refit: the drawn head shows only a little, behind his arms or legs)
    body = apply_ops(crop, op, dx, dy)
    B = body[..., 3] > 100; E = op > 0
    fp = warp_footprint(t, anc, hm.shape) > .5
    if fp.sum() < 8: return flags
    hid = float((fp & B).sum() / fp.sum())
    if hid > .35: return flags | 4 | 2
    # in front only where he lies or tumbles (an upright man's head is never before his own torso; his raised arms are
    # beside it or in front of it)
    if E.sum() < 8 or abs(anc["ang"]) < 45: return flags
    out1 = binary_dilation(E, np.ones((3, 3), bool)) & ~E
    ringed = float((out1 & B).sum() / max(1, out1.sum()))
    if ringed < .65: return flags
    L = .299 * crop[..., 0] + .587 * crop[..., 1] + .114 * crop[..., 2]
    eE = E & binary_dilation(B & ~E, np.ones((3, 3), bool)); eB = B & ~E & binary_dilation(E, np.ones((3, 3), bool))
    if eE.sum() >= 4 and eB.sum() >= 4 and L[eE].mean() < L[eB].mean() - 8: return (flags | 1) & ~2
    return flags


# the checked heads and the basic heads most men wear; a plug covers the drawn head of the two most worn (short 329 men,
# crop 76) only within 2 px of the collar line (there it reads as the collar a texel higher; higher up it would be a bite
# out of his jaw, drawn before the body)
PLUG_HEADS = ["short", "crop", "bald", "curly", "spiky", "long", "afro_big", "dreads_headband"]
PLUG_KEEP = ["short", "crop"]


def plug_holes(crop, ops, anc, flags, scale):
    """H8 (2): the notches the erase left by the neck. The old head (the mullet) covered the collar and the shoulder beside
    the neck; a new head with a narrower neck leaves grass there, ringed by jaw, collar and shoulder. Each erased pixel that
    is such a hole within 7 px of the neck point with any of the checked heads (drawn as the game does, at the role's head
    scale) takes the body pixel below it along the head's axis (the collar / the jersey), so the hole closes on every head;
    a wider head that covered it loses that pixel of its edge under the collar. Needs the head library (W98A/heads.*)."""
    if HERE not in sys.path: sys.path.insert(0, HERE)
    import heads_checks as HC
    from scipy.ndimage import binary_dilation
    op, dx, dy = ops
    op = op.copy(); dx = dx.copy(); dy = dy.copy()
    h, w = op.shape; pad = 30
    th = math.radians(anc["ang"]); ux, uy = -math.sin(th), math.cos(th)
    Px, Py = anc["P"][0] + .5, anc["P"][1] + .5
    yy, xx = np.mgrid[:h + 2 * pad, :w + 2 * pad]
    near = np.hypot(xx - (Px + pad), yy - (Py + pad)) <= 7
    keep = (crop[..., 3] >= 200) & (op == 0)
    cells = []
    for hd in PLUG_HEADS:
        cs = []
        for lower in (False, True):
            ang = anc["ang"]
            if lower:
                if abs(ang) > 120: continue
                ang = max(-30, min(30, ang))
            c = HC.cell(hd, DIRS8.index(anc["dir"]), ang, lower, scale)
            if c is not None: cs.append(c)
        cells.append(cs)
    cover = np.zeros((h + 2 * pad, w + 2 * pad), bool)
    for hd, cs in zip(PLUG_HEADS, cells):
        if hd not in PLUG_KEEP: continue
        for im, (px, py) in cs:
            t = np.zeros((h + 2 * pad, w + 2 * pad, 4), np.float32); paste(t, im, (int(round(Px + pad - px)), int(round(Py + pad - py))))
            cover |= t[..., 3] > 100 / 255.
    cover = cover[pad:pad + h, pad:pad + w]
    yc_, xc_ = np.mgrid[:h, :w]
    along = (xc_ + .5 - Px) * ux + (yc_ + .5 - Py) * uy   # down the head's axis from the neck point
    n = 0
    for _ in range(2):
        body = apply_ops(crop, op, dx, dy)
        holes = np.zeros((h + 2 * pad, w + 2 * pad), bool)
        for cs in cells:
            can = np.zeros((h + 2 * pad, w + 2 * pad, 4), np.float32)
            paste(can, body, (pad, pad))
            for im, (px, py) in cs: paste(can, im, (int(round(Px + pad - px)), int(round(Py + pad - py))))
            C = can[..., 3] > 100 / 255.
            holes |= HC.enclosed(~C, C, 3) & near
        hole = holes[pad:pad + h, pad:pad + w] & (op == 1) & (~cover | (along >= -2))
        if not hole.any(): break
        # each plugged pixel joins the body (8-neighbours, growing in from it): one cut off would be a dot of jersey
        # drawn over a wider head's neck
        B = body[..., 3] > 0; cand = np.zeros_like(hole)
        for _ in range(4):
            g = hole & ~cand & binary_dilation(B | cand, np.ones((3, 3), bool))
            if not g.any(): break
            cand |= g
        for y, x in zip(*np.nonzero(cand)):
            src = None
            for s in range(1, 9):
                xq, yq = int(round(x + ux * s)), int(round(y + uy * s))
                if 0 <= xq < w and 0 <= yq < h and keep[yq, xq]: src = (xq - x, yq - y); break
            if src is None:
                best = None
                for qy in range(max(0, y - 3), min(h, y + 4)):
                    for qx in range(max(0, x - 3), min(w, x + 4)):
                        if keep[qy, qx]:
                            dd = (qx - x) ** 2 + (qy - y) ** 2 - .5 * ((qx - x) * ux + (qy - y) * uy)
                            if best is None or dd < best[0]: best = (dd, (qx - x, qy - y))
                src = best[1] if best else None
            if src: op[y, x] = 2; dx[y, x], dy[y, x] = src; n += 1
    return (op, dx, dy), n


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


# ---------------------------------------------------------------------------------------------------------------------
# the game's files
ORIG_W = 2048


def write_role(role):
    """W98A/<role>_hdops.png (R op 1 clear / 2 copy, G dx + 128, B dy + 128, A 255 on an op) and W98A/<role>_heads.json:
    {"scale": the role's head scale, "orig": [w, h], "frames": {"<dir>/<pose>": [facing (DIRS8), tilt, neck x, neck y,
    flags, ox, oy, w, h, rx, ry]}}: the neck point in the drawing's own rectangle, unflipped (a flipped frame mirrors it in
    the game); flags as head_flags; (ox, oy, w, h) the box round the erased pixels (grown 1 px) in that rectangle and
    (rx, ry) where the game copies it to in the drawn-head overlay it builds from the atlas before the erase (H12: a man
    on the France head, "mullet", gets that overlay instead of a head cell, so he is drawn as drawn)"""
    from scipy.ndimage import binary_dilation
    br = base_role(role)
    js, a, hm = load_role(role)
    final = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % role)))["final"]
    T = base_templates(br)
    ops = np.zeros(a.shape, np.uint8); n_px = 0; n_plug = 0
    info = {}
    boxes = []
    for rk, v in final.items():
        x, y, w, h = map(int, rk.split(","))
        crop, hmc = a[y:y + h, x:x + w], hm[y:y + h, x:x + w]
        o = erase_ops(crop, hmc, v, T[v["dir"]])
        fl = head_flags(crop, hmc, o, v, T[v["dir"]])
        o, np_ = plug_holes(crop, o, v, fl, head_scale(role)); n_plug += np_
        op, dx, dy = o
        m = op > 0; n_px += int(m.sum())
        sub = ops[y:y + h, x:x + w]
        sub[..., 0][m] = op[m]; sub[..., 1][m] = (dx[m].astype(int) + 128).astype(np.uint8); sub[..., 2][m] = (dy[m].astype(int) + 128).astype(np.uint8); sub[..., 3][m] = 255
        g = binary_dilation(m, np.ones((3, 3), bool)) if m.any() else m
        if g.any():
            ys, xs = np.nonzero(g); bx = (int(xs.min()), int(ys.min()), int(xs.max()) + 1 - int(xs.min()), int(ys.max()) + 1 - int(ys.min()))
            boxes.append((rk, bx))
        info[rk] = [fl, None]
    # pack the overlay boxes (shelves, tallest first, 1 px apart)
    boxes.sort(key=lambda b: -b[1][3])
    X = Y = sh = 0
    for rk, (bx, by, bw, bh) in boxes:
        if X + bw + 1 > ORIG_W: X = 0; Y += sh + 1; sh = 0
        info[rk][1] = (bx, by, bw, bh, X, Y); X += bw + 1; sh = max(sh, bh)
    OH = 1 << int(math.ceil(math.log2(max(2, Y + sh + 1))))
    Image.fromarray(ops, "RGBA").save(os.path.join(W98A, role + "_hdops.png"), optimize=True)
    frames = {}
    for k, v in js["frames"].items():
        rk = rk_of(v)
        f = final.get(rk)
        if not f: continue
        fl, ob = info[rk]
        ob = ob or (0, 0, 0, 0, 0, 0)
        frames[k] = [DIRS8.index(f["dir"]), int(round(f["ang"])), round(f["P"][0] + .5, 2), round(f["P"][1] + .5, 2), fl] + list(ob)
    json.dump({"role": role, "dirs": DIRS8, "scale": head_scale(role), "orig": [ORIG_W, OH], "frames": frames},
              open(os.path.join(W98A, role + "_heads.json"), "w"), separators=(",", ":"))
    nf = {}
    for v in info.values(): nf[v[0] & 5] = nf.get(v[0] & 5, 0) + 1
    print(role, "ops on %d px (%d neck holes plugged), %d of %d frames with a head anchor; front %d, hidden %d; overlay %dx%d" % (
        n_px, n_plug, len(frames), len(js["frames"]), sum(1 for v in info.values() if v[0] & 1), sum(1 for v in info.values() if v[0] & 4), ORIG_W, OH), flush=True)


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
    # v0.17 heads_keepers (H7): skin only where it is his face, neck or ears: patches of 8 px or more, or joined to the neck
    # (the mullet's red-brown highlights fell within the ramp and took his skin colour on the Japan keeper)
    for i in range(1, n + 1):
        if (lab == i).sum() < 8: skin[lab == i] = False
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


def share(src, dst):
    """the gkhold c twin has the same new drawings at the same places as the a twin (both are packed by the same tool): its new
    drawings take the a twin's finished anchors, its old ones its own role's. One write instead of four rounds"""
    new = lambda r: {rk_of(v): 1 for v in json.load(open(os.path.join(W98A, r + ".json")))["frames"].values()}
    old = new(MOVES2[dst]); a = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % src))); b = json.load(open(os.path.join(HEADS_ART, "heads_final_%s.json" % MOVES2[dst])))
    want = [k for k in new(dst) if k not in old]; miss = [k for k in want if k not in a["final"] and k in new(src)]
    assert all(k in new(src) for k in want), "the two twins are packed differently: run the rounds on " + dst
    fin = {k: v for k, v in b["final"].items() if k in old}; fin.update({k: a["final"][k] for k in want if k in a["final"]})
    met = dict(b.get("metrics", {})); met.update({k: v for k, v in a.get("metrics", {}).items() if k in want})
    json.dump({"final": fin, "metrics": met}, open(os.path.join(HEADS_ART, "heads_final_%s.json" % dst), "w"))
    print(dst, "takes %d anchors from %s (%d drawings without one)" % (len(want) - len(miss), src, len(miss)), flush=True)
    write_role(dst)


if __name__ == "__main__":
    cmd = sys.argv[1]
    roles = sys.argv[2:] or ROLES
    if cmd == "library": library(sys.argv[2:] or None)
    elif cmd == "anchors":
        for r in roles: anchors(r)
    elif cmd == "finalize":
        for r in roles: finalize(r)
    elif cmd == "write":
        for r in roles: write_role(r)
    elif cmd == "share": share(sys.argv[2], sys.argv[3])
    elif cmd == "all":
        for r in roles: finalize(r); write_role(r)
