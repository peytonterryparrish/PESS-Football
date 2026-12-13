"""v0.17 kits2 (behind -pfkits2, owner approval pending): every nation in its own kit, and the keeper fixed.

Owner: "work on all the goalkeepers ... fix all the speckled issues or boot change color issues ... make sure that the
goalkeeper jerseys are specific to their country"; "every nation needs to have their own jersey, which I already provided
to you. And I need to approve everything before it goes in the game."

The approved takes are drawn once, in the France kit. This script writes, for each atlas (player, keeper, keeper_back):
  <role>_uv.png   RGB, the atlas's size. B = garment * 16 + source, R = U, G = V (0..255). Garments: 0 none (skin,
                  hair, boots, gloves, outline: never touched), 1 torso, 2 sleeve, 3 shorts, 4 socks, 5 number. Source is
                  the France colour the pixel was drawn in (0 blue, 1 white, 2 red, 3 keeper yellow, 4 keeper black,
                  5 keeper grey); its shading is the pixel's brightness against that colour's own (REF2).
                  Torso and shorts: U = the angle round a cylinder (0 = back centre, 128 = chest centre; from the
                  drawing's facing and asin of the offset from the torso axis), V = collar (0) to hem (255).
                  Sleeve: U = shoulder (0) to cuff (255), V = the side angle as U above. Socks: U = side, V = top to foot.
and for the keepers the part map the old recolour reads (keeper_parts.png, keeper_back_parts.png: part * 16 + source).
Each nation's kit is a 64 x 64 strip, GameData/Kits/<nation>_<home|away|keeper>.png (Tools/coupe/kits2_designs.py):
  rows  0-31 torso  (x = U / 4, y = V / 8)      rows 32-39 sleeve (x = along / 4, y = 32 + side / 32)
  rows 40-47 shorts (x = U / 4, y = 40 + V/32)  rows 48-55 socks  (x = side / 4, y = 48 + V / 32)
  pixel (0, 56) the number colour.
A kit pixel's colour = strip colour x K, K = luma / REF2[source]; a light strip colour (luma > .59) takes
K' = clamp(.45 + .55 K, .55, 1.04), any other clamp(K, .35, 1.3) (as PFKitParts::Recolour). Everything else is as drawn.

  python -I Tools/coupe/kits2.py build      -> the uv maps and keeper part maps (and the checks)
  python -I Tools/coupe/kits2.py check      -> the untouched-pixel checks only
"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import (label, binary_dilation, binary_opening, binary_fill_holes, binary_erosion, binary_closing,
                           distance_transform_edt, uniform_filter)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit_parts as kp
ROOT = kp.ROOT
W98 = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")
KITS = os.path.join(ROOT, "GameData", "Kits")
S3 = np.ones((3, 3), bool)
# luma of each source colour as drawn: France blue, white, red (kit_parts.REF), then the keeper's yellow, black and grey
# (medians over the keeper atlas, measured by `kits2.py refs`)
REF2 = (.25, .945, .354, .705, .143, .364)
DIRS = ["south", "a015", "a030", "south-east", "a060", "a075", "east", "a105", "a120", "north-east", "a150", "a165", "north",
        "a195", "a210", "north-west", "a240", "a255", "west", "a285", "a300", "south-west", "a330", "a345"]
ROLES = ("player", "keeper", "keeper_back")
def is_player(role): return role == "player" or role.startswith("player_")   # v0.18: the outfield twins (player_drib18) are outfield sets

def load(role):
    js = json.load(open(os.path.join(W98, role + ".json")))
    a = np.array(Image.open(os.path.join(W98, role + ".png")).convert("RGBA"))
    return js, a

def head_mask(role, a, rects):
    p = os.path.join(W98, role + "_head.png")
    if os.path.exists(p):
        hd = np.array(Image.open(p)) > 127
        if hd.shape == a.shape[:2]: return hd
    # v0.17: keeper_back_head.png (8192 x 512) no longer matches its atlas (8192 x 1024): made again here, in memory
    return kp.head_of(a, rects) & (a[..., 3] > 0)

def geo(seed, op, cap=400):
    """geodesic distance (8-connected steps) from seed through op"""
    d = np.full(op.shape, cap, np.int32); fr = seed & op; d[fr] = 0; seen = fr.copy(); k = 0
    while fr.any() and k < cap:
        k += 1; fr = binary_dilation(fr, S3) & op & ~seen; d[fr] = k; seen |= fr
    return d

# ---------------------------------------------------------------------------------------------------------- the keeper
def kclasses(c):
    h, l, ch = kp.hlc(c); h = np.where(h < 0, h + 360, h); op = c[..., 3] >= 8
    Y = op & (h >= 38) & (h <= 72) & (ch > .42) & (l > .18)
    B = op & (h >= 195) & (h <= 265) & ((ch > .22) | ((ch > .10) & (l < .32)))
    K = op & (l < .2) & (ch < .30) & ~B
    G = op & (ch < .30) & (l >= .2) & (l < .80) & ~Y & ~B
    W = op & (l >= .80) & (ch < .35) & ~Y
    skin = op & (h >= 10) & (h < 38) & (ch > .1) & (l < .85)
    return op, Y, B, K, G, W, skin, l, h, ch

def keeper_drawing(c, head):
    """the keeper's kit in one drawing, from the France keeper (yellow shirt with a blue flash, grey shoulder panels and
    black elbow pads, black number, black shorts with grey side panels, yellow socks with grey and black bands): 0 not
    kit (skin, hair, gloves, boots, outline), 1 shirt, 2 shirt trim, 3 shorts, 4 socks, 5 number, 6 shorts trim,
    7 sock band. Shirt and socks are the same yellow and the shorts the boots' black, so it goes by where they are:
    the shirt is the yellow with the blue flash in it or next to the head; socks are yellow away from it (by geodesic
    distance from the head through the body, which a pose does not change) next to the legs' skin; the shorts are the
    black next to the shirt and the thighs; gloves are the thick light-grey blobs (and the dark details in them)"""
    op, Y, B, K, G, W, skin, l, hh, cc = kclasses(c)
    head = head & op
    # the head mask also keeps other hair-brown patches (a knee's shadow, a shaded torso): only the head and what lies
    # within 6 px of it count
    hl, hn = label(head, structure=S3)
    if hn > 1:
        hs = np.bincount(hl.ravel()); hs[0] = 0; hm = hl == np.argmax(hs)
        head = np.isin(hl, np.unique(hl[binary_dilation(hm, S3, iterations=6) & head]))
    bskin = skin & ~head
    p = np.zeros(op.shape, np.uint8)
    YB = (Y | B) & ~head
    # yellow joined by a thin bridge (a knee against the chest) is split: label the 1-px-eroded mask, give the rim back
    core = binary_erosion(YB, np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]], bool))
    lab, n = label(core)
    if n == 0: lab, n = label(YB)
    if n == 0: return p, head
    _, (iy, ix) = distance_transform_edt(lab == 0, return_indices=True)
    lab = np.where(YB, lab[iy, ix], 0)
    sz = np.bincount(lab.ravel(), minlength=n + 1); sz[0] = 0
    strongB = B & (cc > .30) & (hh >= 205) & (hh <= 255)
    nb = np.bincount(lab[strongB & ~head], minlength=n + 1); nb[0] = 0
    nb = np.where((nb >= 4) & (nb > .04 * sz), nb, 0)
    hl, hn = label(head, structure=S3)
    if hn: hs = np.bincount(hl.ravel()); hs[0] = 0; hmain = hl == np.argmax(hs)
    else: hmain = lab == np.argmax(sz)
    dH = geo(hmain, op); fin = op & (dH < 400)
    D = max(30., float(np.percentile(dH[fin], 99.5))) if fin.any() else 60.
    main = (nb >= 3)[lab] | (lab == np.argmax(sz)) | (binary_dilation(hmain, S3, iterations=2) & YB)
    main = np.isin(lab, np.unique(lab[main & (lab > 0)]))
    dS = geo(main, op)
    shirtY = np.zeros_like(Y); sockY = np.zeros_like(Y)
    for i in range(1, n + 1):
        m = lab == i
        if not m.any(): continue
        if m.sum() < 6 and (binary_dilation(m, S3) & bskin).sum() >= 3: continue   # a speck in the skin's shading
        ring = binary_dilation(m, S3) & ~m
        if (m & main).any(): shirtY |= m & Y; continue
        md = np.median(dH[m]) / D; ds = dS[ring & op].min(initial=400)
        sockish = (m & Y).sum() >= .5 * m.sum()   # a sock is yellow; a lone patch of navy by the feet is the boot's shine
        if (ring & bskin).sum() >= 2 and (md > .5 or ds > 4): sockY |= m & (Y if not sockish else m)
        elif ds <= 4: shirtY |= m & Y
        elif sockish: sockY |= m
    shirtCore = shirtY | (B & ~sockY)
    torso = binary_opening(binary_fill_holes(shirtCore | (K & binary_fill_holes(shirtCore))), np.ones((7, 7), bool))
    if not torso.any(): torso = shirtCore
    dT = geo(torso, op)
    p[shirtY] = 1; p[B & shirtCore & ~shirtY] = 2
    thin = lambda m: not binary_opening(m, S3).any()
    dark = (K | (G & (l < .42))) & ~head
    lab, n = label(dark, structure=S3)
    for i in range(1, n + 1):
        m = lab == i; ring = binary_dilation(m, S3) & ~m; rn = max(1, (ring & op).sum())
        fs = (ring & shirtCore).sum() / rn; fy = (ring & sockY).sum() / rn; fsk = (ring & bskin).sum() / rn
        fe = (ring & shirtCore).sum() / max(1, ring.sum()); md = np.median(dH[m]) / D
        if fe > .55 and m.sum() < 90: p[m] = 5 if (m & torso).sum() > .5 * m.sum() else 2   # number / elbow pad
        elif md > .72: p[m] = 7 if (fy > .08 and fsk > .08 and md < .85 and thin(m)) else 0      # a band, or a boot
        elif fs > .06 and m.sum() > 12 and fsk > .02 and .2 < md < .8: p[m] = 3                  # the shorts
        elif fy > .08 and fsk > .08 and m.sum() < 40 and thin(m): p[m] = 7
    light = ((G & (l >= .42)) | W) & ~head
    lab, n = label(light, structure=S3)
    glove = np.zeros_like(op)
    for i in range(1, n + 1):
        m = lab == i; ring = binary_dilation(m, S3) & ~m; rn = max(1, (ring & op).sum())
        if binary_opening(m, np.ones((5, 5), bool)).any() or (m.sum() >= 8 and (l[m] > .78).any()) or np.median(dH[m]) / D > .8:
            glove |= m; continue
        fs = (ring & ((p == 1) | (p == 2))).sum() / rn; fsh = (ring & (p == 3)).sum() / rn; fy = (ring & sockY).sum() / rn
        fsk = (ring & bskin).sum() / rn
        if fsh > .3: p[m] = 6
        elif fy > .25 and (fsk > .05 or (ring & (p == 7)).any()) and m.sum() < 40 and thin(m): p[m] = 7
        elif fs > .4 and np.median(dT[m]) <= 3: p[m] = 2
    if glove.any():   # the dark details inside a glove (grip, strap) are the glove's
        gz = binary_dilation(glove, S3, iterations=2)
        lab, n = label((p == 2) | (p == 5) | (p == 3) | (p == 0) & op & ~head, structure=S3)
        for i in range(1, n + 1):
            if not ((lab == i) & gz & ((p == 2) | (p == 5) | (p == 3))).any(): continue
            comp = lab == i; ring = binary_dilation(comp, S3) & ~comp
            if (ring & glove).sum() >= .4 * max(1, (ring & op).sum()) and comp.sum() < 40: p[comp] = 0
    p[sockY] = 4
    p[~op | bskin | head] = 0
    return p, head

def keeper_garments(a, rects, hd):
    """the keeper atlas: garment (1 shirt, 3 shorts, 4 socks, 5 number), source and the old-style part map"""
    g = np.zeros(a.shape[:2], np.uint8); src = np.zeros(a.shape[:2], np.uint8); part = np.zeros(a.shape[:2], np.uint8)
    head = np.zeros(a.shape[:2], bool)
    for (x, y, w, h) in rects:
        c = a[y:y + h, x:x + w]; p, hdm = keeper_drawing(c, hd[y:y + h, x:x + w])
        op, Y, B, K, G, W, skin, l, hh, cc = kclasses(c)
        gg = np.select([np.isin(p, (1, 2)), np.isin(p, (3, 6)), np.isin(p, (4, 7)), p == 5], [1, 3, 4, 5], 0).astype(np.uint8)
        ss = np.select([Y, B, l < .2, True], [3, 0, 4, 5], 5).astype(np.uint8)
        pp = np.select([p == 1, np.isin(p, (2, 6, 7)), p == 3, p == 4, p == 5], [1, 2, 3, 4, 5], 0).astype(np.uint8)
        sl = (slice(y, y + h), slice(x, x + w))
        g[sl] = np.where(gg > 0, gg, g[sl]); src[sl] = np.where(gg > 0, ss, src[sl]); part[sl] = np.where(pp > 0, pp, part[sl])
        head[sl] |= hdm
    return g, src, part, head

# ---------------------------------------------------------------------------------------------------------- outfield
def player_garments(a, rects, hd, role="player"):
    """the outfield atlas from player_parts.png (a twin set's own <role>_parts.png, v0.18 anim18_atlas.py): 1 shirt, 2 trim (to the garment round it), 3 shorts, 4 socks,
    5 number; and the shirt's unclassed light pixels (the France chest band's pink-white edge) closed into the shirt"""
    pmp = os.path.join(W98, role + "_parts.png")
    pm = np.array(Image.open(pmp if role != "player" and os.path.exists(pmp) else os.path.join(W98, "player_parts.png")))
    part, src = pm // 16, pm % 16
    cnt = lambda m, n: uniform_filter(m.astype(np.float32), n, mode="constant") * n * n
    c1, c3, c4 = cnt(part == 1, 9), cnt(part == 3, 9), cnt(part == 4, 9)
    g = np.zeros(part.shape, np.uint8)
    g[part == 1] = 1; g[part == 3] = 3; g[part == 4] = 4; g[part == 5] = 5
    t = part == 2
    g[t & (c1 >= c3) & (c1 >= c4)] = 1; g[t & (c3 > c1) & (c3 >= c4)] = 3; g[t & (c4 > c1) & (c4 > c3)] = 4
    # the white edges of the France chest band were taken for print (part 5): long thin lines are the band, the shirt's
    # source is the pixel's own: white only when it is pale and grey, the band's purple shading red or blue
    from scipy.ndimage import find_objects
    h_, l_, c_ = kp.hlc(a); h_ = np.where(h_ < 0, h_ + 360, h_)
    own = own_src(h_, l_, c_).astype(src.dtype)
    nl, nn = label(g == 5, structure=S3)
    for i, sl in enumerate(find_objects(nl), 1):
        hgt = sl[0].stop - sl[0].start; wid = sl[1].stop - sl[1].start
        if hgt <= 2 and wid >= 3 * hgt or wid >= 3 * hgt + 2:
            m = nl[sl] == i; g[sl][m] = 1; src[sl][m] = own[sl][m]
    cl, ch, skin = kp.classes(a)
    hair = hd
    lum = kp.luma(a[..., :3].astype(np.float32))
    edge = (g == 0) & ~skin & ~hair & (a[..., 3] > 8) & (lum > .3) & (cnt(g == 1, 5) >= 12)
    g[edge] = 1; src[edge] = own[edge]
    # the France shorts' blue hem piping and side panel no class took: blue pixels among the shorts are the shorts
    # (not the socks: the blue by the socks is the boots' sheen)
    hb = (h_ >= 200) & (h_ <= 262) & (c_ > .2) & (lum > .18)
    sh = (g == 0) & ~skin & ~hair & (a[..., 3] > 8) & hb & (cnt(g == 3, 5) >= 6)
    g[sh] = 3; src[sh] = 0
    g[skin | hair] = 0
    return g, src.astype(np.uint8)

def own_src(h, l, c):
    """the France source a pixel's own colour shades: white only when it is pale and grey, the purple where the chest
    band's red meets the blue red (hue 0..360)"""
    return np.where((c < .25) & (l > .55), 1, np.where((h > 280) | (h < 40), 2, 0)).astype(np.uint8)

def fill_specks(a, g, src, head, keeper):
    """pixels of no garment inside a garment (a fold's dark shade, the France chest band's pink-white edge, a shading
    colour no class took) join it, or they stay as drawn and speckle the new kit: a pixel joins the garment that holds
    at least 6 of its 8 neighbours (all 8 for a near-black or light-grey one, so a boot or glove pixel at a garment's
    edge never does), never skin or the head; twice, so 2-px specks close"""
    _, _, skin = kp.classes(a); h, l, ch = kp.hlc(a); h = np.where(h < 0, h + 360, h)
    op = a[..., 3] >= 8; free = op & ~skin & ~head
    neutral = (ch < .12) & ((l < .2) | (l > .45))
    for _ in range(3):
        best = np.zeros(g.shape, np.uint8); bc = np.zeros(g.shape, np.float32)
        for gi in (1, 3, 4):
            c = uniform_filter((g == gi).astype(np.float32), 3, mode="constant") * 9
            m = c > bc; best[m] = gi; bc[m] = c[m]
        take = free & (g == 0) & (best > 0) & ((bc >= 5.5) & ~neutral | (bc >= 7.5))
        g[take] = best[take]
        if keeper: src[take] = np.where((h[take] >= 30) & (h[take] <= 80) & (ch[take] > .12), 3, np.where(l[take] < .2, 4, 5))
        else: src[take] = own_src(h[take], l[take], ch[take])
    # and the holes a garment closes round (the outfield chest band's rows the part map left out); a keeper's hole
    # only up to 12 px and with no light grey in it, as a glove in front of his chest is a hole in his shirt
    for gi in (1, 3):
        m = (g == gi) | ((g == 5) if gi == 1 else False)
        holes = binary_fill_holes(m) & ~m & free & (g == 0)
        hl, hn = label(holes, structure=S3)
        if not hn: continue
        sz = np.bincount(hl.ravel()); okk = np.ones(hn + 1, bool); okk[0] = False
        if keeper:
            lightc = np.bincount(hl.ravel(), weights=((l > .45) & (ch < .2)).ravel().astype(float), minlength=hn + 1)
            okk &= (sz <= 12) & (lightc == 0)
        take = okk[hl]
        g[take] = gi
        if keeper: src[take] = np.where((h[take] >= 30) & (h[take] <= 80) & (ch[take] > .12), 3, np.where(l[take] < .2, 4, 5))
        else: src[take] = own_src(h[take], l[take], ch[take])
    return g, src

# ---------------------------------------------------------------------------------------------------------- UV
def rect_dirs(js):
    """each drawing: its facing slot (a drawing every key of which is flipped is the mirror image) and its take"""
    out = {}
    for k, v in js["frames"].items():
        r = (v[0], v[1], v[3], v[4]); d, pose = k.split("/", 1); s = DIRS.index(d) if d in DIRS else 0
        if v[2] > .5: s = (24 - s) % 24
        take = pose.rsplit("_f", 1)[0]
        if r not in out or (v[2] < .5 and out[r][2]): out[r] = (s, take, v[2] > .5)
    return out

def asin_u(s, r, phic):
    phi = phic + np.degrees(np.arcsin(np.clip(s / max(r, 1.), -1, 1)))
    return (((phi + 180.) % 360.) / 360. * 256.).clip(0, 255).astype(np.uint8)

def cylinder(mask, axis, centre=None):
    """offsets across (s) and along (t, toward the head) the axis, the centre line per drawing, the half-width"""
    ys, xs = np.nonzero(mask); P = np.stack([xs, ys], 1).astype(np.float32)
    c = P.mean(0) if centre is None else centre
    n = np.array([-axis[1], axis[0]], np.float32)
    s = (P - c) @ n; t = (P - c) @ axis
    tb = np.round(t).astype(int); lo, hi = {}, {}
    for ti, si in zip(tb, s):
        lo[ti] = min(lo.get(ti, 1e9), si); hi[ti] = max(hi.get(ti, -1e9), si)
    rows = [ti for ti in lo if hi[ti] - lo[ti] >= 2]
    if rows:
        mid = float(np.median([(hi[ti] + lo[ti]) / 2 for ti in rows])); r = float(np.median([(hi[ti] - lo[ti] + 1) / 2 for ti in rows]))
    else: mid, r = 0., max(2., (s.max() - s.min() + 1) / 2)
    return ys, xs, s - mid, t, r

BODY = {}   # rect -> where his body is in that drawing (run22_atlas.py, from its skeleton): an arm across the chest cuts the shirt in two, and the smaller half was taken for a sleeve

def uv_drawing(g, src, head, slot, open_px, rhint=None, keeper=False, body=None):
    """U, V and garment for one drawing (garment g 1 shirt, 3 shorts, 4 socks, 5 number); rhint: the take's torso
    half-width, so stripes keep their place on the body from frame to frame"""
    H, W = g.shape; U = np.zeros((H, W), np.uint8); V = np.zeros((H, W), np.uint8); G = np.zeros((H, W), np.uint8)
    phic = -15. * slot
    if body is not None: g = np.where((g == 1) & body[1], 3, g); body = body[0]   # (the stripe down the side of the shorts, in the shirt's blue)
    S = g == 1
    # a stray shirt-blue patch far from the shirt (the boots' blue sheen) is not the shirt
    sl_, sn_ = label(S, structure=S3)
    if sn_ > 1:
        szs = np.bincount(sl_.ravel()); szs[0] = 0; big = sl_ == np.argmax(szs)
        S = S & (np.isin(sl_, np.unique(sl_[binary_dilation(big, S3, iterations=3) & S])) | (szs >= 15)[sl_])
        # ... unless it lies on the shorts: the France shorts' blue hem and side panel, which the part map took for shirt
        stray = (g == 1) & ~S
        onsh = np.isin(sl_, np.unique(sl_[stray & binary_dilation(g == 3, S3, iterations=2)])) & stray if not keeper else np.zeros_like(stray)
        g = np.where(stray, np.where(onsh, 3, 0), g)
    info = {}
    if S.any():
        # the shirt with its number and folds filled in, so the opening keeps the whole torso and drops only the arms
        Se = binary_fill_holes(binary_closing(S | (g == 5), S3))
        op = binary_opening(Se, np.ones((open_px, open_px), bool))
        if op.sum() < 20: op = binary_opening(Se, np.ones((5, 5), bool))
        if op.sum() < 20: op = S
        lab, n = label(op)
        if n > 1: szs = np.bincount(lab.ravel()); szs[0] = 0; op = lab == np.argmax(szs)
        torso = S & binary_dilation(op if body is None else op | (S & body), S3)
        sleeve = S & ~torso
        tc = np.argwhere(torso)[:, ::-1].mean(0)
        if head.any():
            hc = np.argwhere(head)[:, ::-1].mean(0); ax = hc - tc; nrm = np.linalg.norm(ax)
            ax = ax / nrm if nrm > 3 else np.array([0., -1.])
        else: ax = np.array([0., -1.])
        ax = ax.astype(np.float32)
        ys, xs, s, t, r = cylinder(torso, ax)
        info["r"] = r
        if rhint: r = rhint
        U[ys, xs] = asin_u(s, r, phic)
        t0, t1 = np.percentile(t, 98), np.percentile(t, 2)
        V[ys, xs] = (np.clip((t0 - t) / max(t0 - t1, 1.), 0, 1) * 255).astype(np.uint8)
        G[ys, xs] = 1
        if sleeve.any():
            d = geo(torso, S | torso)
            sl, sn = label(sleeve, structure=S3)
            n_ = np.array([-ax[1], ax[0]])
            for i in range(1, sn + 1):
                m = sl == i; dm = d[m].astype(np.float32); dm = np.where(dm >= 400, 0, dm)
                yy, xx = np.nonzero(m)
                U[yy, xx] = (np.clip(dm / max(dm.max(), 3.), 0, 1) * 255).astype(np.uint8)
                sv = (np.stack([xx, yy], 1) - tc) @ n_
                V[yy, xx] = asin_u(sv - 0, r, phic)
                G[yy, xx] = 2
        info["ax"] = ax
    else:
        ax = np.array([0., -1.], np.float32)
    for gi in (3,):
        M = g == gi
        if M.any():
            # white boot stripes the part map took for shorts: only the shorts' own patch (and what is within 3 px of it)
            sl_, sn_ = label(M, structure=S3)
            if sn_ > 1:
                szs = np.bincount(sl_.ravel()); szs[0] = 0; big = sl_ == np.argmax(szs)
                M = M & (np.isin(sl_, np.unique(sl_[binary_dilation(big, S3, iterations=3) & M])) | (szs >= 25)[sl_])
                g = np.where((g == gi) & ~M, 0, g)
            ys, xs, s, t, r = cylinder(M, ax)
            U[ys, xs] = asin_u(s, r, phic)
            t0, t1 = np.percentile(t, 98), np.percentile(t, 2)
            V[ys, xs] = (np.clip((t0 - t) / max(t0 - t1, 1.), 0, 1) * 255).astype(np.uint8); G[ys, xs] = 3
    M = g == 4
    if M.any():
        sl, sn = label(M, structure=S3)
        tc = np.argwhere(g == 1)[:, ::-1].mean(0) if (g == 1).any() else np.array([W / 2, 0.])
        for i in range(1, sn + 1):
            m = sl == i; yy, xx = np.nonzero(m); P = np.stack([xx, yy], 1).astype(np.float32)
            if len(P) < 3:
                G[yy, xx] = 0 if (keeper and (src[yy, xx] == 0).all()) else 4; V[yy, xx] = 128; U[yy, xx] = 128; continue
            cc = P.mean(0); w, vecs = np.linalg.eigh(np.cov((P - cc).T)); a2 = vecs[:, -1]
            if (tc - cc) @ a2 < 0: a2 = -a2
            t = (P - cc) @ a2; s = (P - cc) @ np.array([-a2[1], a2[0]])
            t0, t1 = t.max(), t.min()
            vv = np.clip((t0 - t) / max(t0 - t1, 1.), 0, 1)
            V[yy, xx] = (vv * 255).astype(np.uint8)
            U[yy, xx] = asin_u(s, max(2., (s.max() - s.min() + 1) / 2), phic); G[yy, xx] = 4
            # France's socks are red below the band (the keeper's yellow): blue or white low on the sock is the boot's
            # sheen, black or grey low on the keeper's sock the boot's top
            # (the keeper's socks are never drawn blue: a navy pixel on them is the boot's shine wherever it sits)
            boot = (vv > .6) & np.isin(src[yy, xx], (0, 1)) if not keeper else ((vv > .7) & np.isin(src[yy, xx], (4, 5))) | (src[yy, xx] == 0)
            G[yy[boot], xx[boot]] = 0
    M = g == 5; G[M] = 5
    return U, V, G, info

def build_uv(role, write=True):
    js, a = load(role); rects = kp.rects_of(js); hd = head_mask(role, a, rects); dirs = rect_dirs(js)
    if is_player(role):
        g, src = player_garments(a, rects, hd, role); part = None; head = hd
    else:
        g, src, part, head = keeper_garments(a, rects, hd)
    g, src = fill_specks(a, g, src, head, keeper=not is_player(role))
    out = np.zeros(a.shape[:3 - 1] + (3,), np.uint8)
    openpx = 7 if is_player(role) else 9
    # pass 1: each drawing's torso half-width; pass 2: the take's median (per facing) drawn with it
    rs = {}
    for r in rects:
        x, y, w, h = r; sl = (slice(y, y + h), slice(x, x + w)); slot, take, _ = dirs.get(r, (0, "", False))
        _, _, _, info = uv_drawing(g[sl], src[sl], head[sl], slot, openpx, keeper=not is_player(role), body=BODY.get(tuple(r)))
        if "r" in info: rs.setdefault((slot, take), []).append(info["r"])
    med = {k: float(np.median(v)) for k, v in rs.items()}
    for r in rects:
        x, y, w, h = r; sl = (slice(y, y + h), slice(x, x + w)); slot, take, _ = dirs.get(r, (0, "", False))
        U, V, G, info = uv_drawing(g[sl], src[sl], head[sl], slot, openpx, med.get((slot, take)), keeper=not is_player(role), body=BODY.get(tuple(r)))
        o = out[sl]; m = G > 0
        o[..., 0] = np.where(m, U, o[..., 0]); o[..., 1] = np.where(m, V, o[..., 1]); o[..., 2] = np.where(m, G * 16 + src[sl], o[..., 2])
    if write:
        Image.fromarray(out, "RGB").save(os.path.join(W98, role + "_uv.png"), optimize=True)
        if part is not None: Image.fromarray(np.where(part > 0, part * 16 + src, 0).astype(np.uint8), "L").save(os.path.join(W98, role + "_parts.png"), optimize=True)
        print(role + "_uv.png", out.shape, "kit pixels", int((out[..., 2] > 0).sum()))
    return out

# ---------------------------------------------------------------------------------------------------------- replica
def luma(c): return (.299 * c[..., 0] + .587 * c[..., 1] + .114 * c[..., 2]) / 255

def strip_sample(uv, strip):
    """the strip colour of every kit pixel (H x W x 3 float) and the kit mask, as PFKitParts::RecolourStrip"""
    G = uv[..., 2] >> 4; U = uv[..., 0].astype(int); V = uv[..., 1].astype(int)
    sx = U >> 2; sy = np.zeros_like(sx)
    sy = np.where(G == 1, V >> 3, sy); sy = np.where(G == 2, 32 + (V >> 5), sy)
    sy = np.where(G == 3, 40 + (V >> 5), sy); sy = np.where(G == 4, 48 + (V >> 5), sy)
    sy = np.where(G == 5, 56, sy); sx = np.where(G == 5, 0, sx)
    col = strip[sy.clip(0, 63), sx.clip(0, 63), :3].astype(np.float32)
    return col, (G >= 1) & (G <= 5)

def recolour2(px, uv, strip):
    """the engine's kits2 recolour in numpy: px RGBA (H x W x 4), uv the drawing's uv map, strip 64 x 64 x 4"""
    out = px.copy(); col, kit = strip_sample(uv, strip)
    kit &= px[..., 3] > 0
    L = luma(px[..., :3].astype(np.float32)); srcv = (uv[..., 2] & 15).clip(0, 5)
    K = L / np.array(REF2, np.float32)[srcv]
    light = luma(col) > .59
    K = np.where(light, np.clip(.45 + .55 * K, .55, 1.04), np.clip(K, .35, 1.3))
    o = np.clip(col * K[..., None], 0, 255).astype(np.uint8)
    out[..., :3] = np.where(kit[..., None], o, px[..., :3])
    return out

def strip_of(nation, kind):
    return np.array(Image.open(os.path.join(KITS, "%s_%s.png" % (nation, kind))).convert("RGBA"))

# ---------------------------------------------------------------------------------------------------------- checks
def checks(roles=ROLES, nations=None, kinds=None, verbose=True):
    """boots, gloves, skin and hair untouched in every frame: for every atlas and every nation's kit, the pixels the
    recolour changes must all be garment pixels, and none of them skin (the engine's Skin(); hue 12-37 on the keepers), the head (hair, face,
    outline), or a boot or glove (the keeper classifier's not-kit blobs; and in the standing takes, the lowest 4 rows of
    each drawing, his boots). Returns the counts; raises if any is not 0."""
    res = {}
    for role in roles:
        js, a = load(role); rects = kp.rects_of(js)
        uv = np.array(Image.open(os.path.join(W98, role + "_uv.png")))
        hd = head_mask(role, a, rects)
        _, _, skin = kp.classes(a); kit = (uv[..., 2] >> 4) > 0
        if not is_player(role):
            # the keeper's yellow shades run to hue 45, inside the engine's skin test (12-45): his skin here is hue
            # 12-37; and his head is the head mask's patch round his hair (the mask also keeps knee and shirt shadows)
            h_, l_, c_ = kp.hlc(a); h_ = np.where(h_ < 0, h_ + 360, h_)
            skin = (a[..., 3] >= 8) & (h_ >= 12) & (h_ <= 37) & (c_ > .1) & (l_ < .8)
            hd2 = np.zeros_like(hd)
            for (x, y, w, h) in rects:
                m = hd[y:y + h, x:x + w]; hl, hn = label(m, structure=S3)
                if hn:
                    hs = np.bincount(hl.ravel()); hs[0] = 0; hm = hl == np.argmax(hs)
                    hd2[y:y + h, x:x + w] |= np.isin(hl, np.unique(hl[binary_dilation(hm, S3, iterations=6) & m]))
            hd = hd2
        feet = np.zeros(kit.shape, bool)
        for k, v in js["frames"].items():
            if "/idle" in k or "/gk_set" in k or "/gk_ready" in k:
                x, y, _, w, h = v[:5]; op = a[y:y + h, x:x + w, 3] > 8; rows = np.nonzero(op.any(1))[0]
                if len(rows): feet[y + rows.max() - 3:y + rows.max() + 1, x:x + w] |= op[rows.max() - 3:rows.max() + 1]
        _, _, cfe = kp.hlc(a); feet &= cfe < .2   # the boots' colours (black, grey, white): a sock's yellow or red at the ankle is sock
        bad = {"skin": int((kit & skin).sum()), "head": int((kit & hd).sum()), "feet_standing": int((kit & feet).sum())}
        kinds_r = kinds or (("home", "away") if is_player(role) else ("keeper",))
        changed_outside = 0; n = 0
        for f in sorted(os.listdir(KITS)) if os.path.isdir(KITS) else []:
            if not f.endswith(".png"): continue
            nat, _, kd = f[:-4].rpartition("_")
            if kd not in kinds_r or (nations and nat not in nations): continue
            st = strip_of(nat, kd); o = recolour2(a, uv, st); n += 1
            changed_outside += int(((o != a).any(-1) & ~kit).sum())
        bad["changed_outside_kit"] = changed_outside
        res[role] = dict(bad, kits_checked=n, kit_pixels=int(kit.sum()))
        if verbose: print("check", role, res[role])
        assert all(v == 0 for k, v in bad.items()), "kits2: %s touches pixels it must not: %s" % (role, bad)
    return res

def refs():
    js, a = load("keeper"); rects = kp.rects_of(js); hd = head_mask("keeper", a, rects)
    g, src, part, head = keeper_garments(a, rects, hd)
    L = luma(a[..., :3].astype(np.float32))
    for s in (3, 4, 5): print("source", s, "median luma %.3f" % np.median(L[(g > 0) & (src == s)]))

if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "build"
    if cmd == "refs": refs()
    elif cmd == "build":
        for role in (sys.argv[2:] or ROLES): build_uv(role)
    elif cmd == "check" and len(sys.argv) > 2:   # v0.18: named roles only (the twins), the committed results file untouched
        checks(tuple(sys.argv[2:]))
    elif cmd == "check":
        r = checks(); json.dump(r, open(os.path.join(ROOT, "ArtWork", "coupe", "kits2_checks.json"), "w"), indent=1)
