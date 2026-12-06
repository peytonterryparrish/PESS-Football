"""v0.17 looks (behind -pflooks, owner approval pending): every match player with his own skin tone and hair colour.

Owner (v0.17 round): "more skin tones and hairstyles". Today every man in a match is the one France-drawn figure: the same
skin, the same brown hair. The approved takes are ~11,000 drawings, so nothing is redrawn: each atlas gets a look map, and
the engine (M_PFSpriteLooks, -pflooks only) moves the skin and hair pixels of each man to his own ramps as it draws him.

  GameData/Sprites/W98A/<role>_looks.png   RGBA, the atlas's size (player, keeper, keeper_back):
        R = 255 on his skin, G = 255 on his hair, B = the skin pixel's level, A = the hair pixel's level (0 elsewhere).
        Level = the pixel's place in the France drawing's own ramp (its luma's rank among all his skin, or hair, pixels).
        Never a kit, boot, glove, eye or outline pixel: skin is the engine's Skin() hue (12-45; keepers 12-37) off the kit
        maps (<role>_uv.png garment, the keepers' part maps), hair the head's brown patch (kit_parts.hair_of) with some
        colour in it (its dark outline stays as drawn).
  GameData/Sprites/W98A/looks.json         the ramps and every man's look:
        france_skin / france_hair: the drawing's own ramps (5 stops, sRGB, at levels 0, .25, .5, .75, 1);
        skins / hairs: the target ramps, measured on the owner's 1998 T-pose models (ArtSource/Owner_1998_2nd IMG_2079-2111);
        players: "<nation>_<squad place>" -> [skin, hair], read off his own portrait (GameData/Portraits), so the man on the
        pitch is the man on the sticker. A man with no portrait (an edited picture) takes the look of a squad mate by name.
A pixel's colour, in linear light: lerp(drawn, target(level), min(1, 2 w)), w the look map's R (then G for the hair).
The level is the drawing's own shading, so his ramp keeps it. The same arithmetic runs per texel in the material and
here (replica, for the board and the checks).

  python -I Tools/coupe/looks.py build          -> the look maps, looks.json and the checks
  python -I Tools/coupe/looks.py roles R ...    -> the look maps of the keeper candidate sets (-pfgkhold, -pfgkdive2)
  python -I Tools/coupe/looks.py check          -> the untouched-pixel checks only
  python -I Tools/coupe/looks.py board OUT_DIR  -> the approval sheets
"""
import json, os, sys, hashlib
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import label, binary_dilation, binary_erosion
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kit_parts as kp
import kits2 as K2
ROOT = kp.ROOT
W98 = K2.W98
OWNER = os.path.join(ROOT, "ArtSource", "Owner_1998_2nd")
if not os.path.exists(os.path.join(OWNER, "IMG_2081.PNG")): OWNER = r"D:/PIXFootball/PESS-Football/ArtSource/Owner_1998_2nd"
PORTRAITS = os.path.join(ROOT, "GameData", "Portraits")
ROLES = K2.ROLES
S3 = np.ones((3, 3), bool)
LEVELS = (0., .25, .5, .75, 1.)

# the owner's models the ramps are measured on (outfield T-poses: bare arms; the hair on top of the head)
SKINS = [("pale", 2094), ("fair", 2083), ("olive", 2100), ("tan", 2101), ("brown", 2088), ("dark", 2081), ("deep", 2087)]
HAIRS = [("black", 2094), ("dark brown", 2105), ("brown", 2080), ("blond", 2083), ("ginger", 2089), ("grey", None)]

# ------------------------------------------------------------------------------------------------------------ colour
def lin(c):
    c = np.asarray(c, np.float64) / 255.
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)

def srgb(l):
    l = np.clip(l, 0, 1)
    return np.where(l <= .0031308, l * 12.92, 1.055 * l ** (1 / 2.4) - .055) * 255.

def luma(c): return .299 * c[..., 0] + .587 * c[..., 1] + .114 * c[..., 2]

def ramp_of(px, trim=0.):
    """5 stops (sRGB) of a set of pixels (N x 3), at levels 0 .. 1 of their luma rank: the mean colour (in linear light)
    of the pixels within an eighth either side of the level. trim drops that share of the darkest first (the owner's
    hair crops carry the black outline between the strands, which the game's hair map leaves out)"""
    px = np.asarray(px, np.float64); o = np.argsort(luma(px)); px = px[o][int(trim * len(px)):]; n = len(px); q = (np.arange(n) + .5) / n
    stops = []
    for t in LEVELS:
        m = np.abs(q - t) <= .125
        stops.append(srgb(lin(px[m]).mean(0)))
    return np.round(np.array(stops)).astype(int)

def ramp_at(stops, lv):
    """linear-light colour of a 5-stop ramp at levels lv (any shape), as the material: piecewise linear in linear light"""
    L = lin(np.asarray(stops)); x = np.clip(lv, 0, 1) * 4; i = np.minimum(x.astype(int), 3); f = (x - i)[..., None]
    return L[i] * (1 - f) + L[i + 1] * f

# ------------------------------------------------------------------------------------------------------------ owner ramps
def owner(n): return np.asarray(Image.open(os.path.join(OWNER, "IMG_%d.PNG" % n)).convert("RGB"))

def owner_skin_px(n):
    """the bare arms of an outfield T-pose (1254 px; the art is about 4 px a pixel, softened): skin hue, away from the
    edges (3 px in), so neither the black ground nor the shirt's sleeve bleeds in"""
    a = owner(n); H, W = a.shape[:2]
    h, l, ch = kp.hlc(np.dstack([a, np.full((H, W), 255, np.uint8)]))
    m = (h >= 3) & (h <= 45) & (ch > .08) & (l > .04) & (l < .9)
    box = np.zeros_like(m); y0, y1 = int(.22 * H), int(.32 * H)
    box[y0:y1, int(.03 * W):int(.33 * W)] = True; box[y0:y1, int(.67 * W):int(.97 * W)] = True
    m = binary_erosion(m & box, S3, iterations=3)
    return a[m]

def owner_hair_px(n):
    """the hair on top of his head: the 44 rows (1254 scale) from the first row of the head down, inside the head's
    columns, without the black ground round it (black hair is darker than that ground's soft edge, so the ground is
    the near-black joined to the crop's border)"""
    a = owner(n); s = a.shape[0] / 1254.
    c = a[int(30 * s):int(240 * s), int(527 * s):int(727 * s)]
    dk = c.max(-1) < 16; lab, _ = label(dk)
    bg = np.isin(lab, np.unique(np.r_[lab[0], lab[:, 0], lab[:, -1]])) & dk
    rows = np.nonzero((~bg[:, 60:140]).sum(1) > 20)[0]
    top = rows.min()
    m = ~binary_dilation(bg, S3, iterations=1)
    m[:top] = False; m[top + int(44 * s):] = False
    # the models' red halo (a soft red fringe round the figure, hue 340-6, strong colour) is not hair
    h, l, ch = kp.hlc(np.dstack([c, np.full(c.shape[:2], 255, np.uint8)]))
    m &= ~((h > -20) & (h < 7) & (ch > .45))
    return c[m]

def ramps():
    out = {"skins": [], "hairs": []}
    for nm, n in SKINS:
        out["skins"].append({"name": nm, "src": "IMG_%d" % n, "stops": ramp_of(owner_skin_px(n)).tolist()})
    for nm, n in HAIRS:
        if n is None:
            # grey: no model has it; the brown model's ramp without its colour, lifted (silver at the top, slate below)
            b = ramp_of(owner_hair_px(2080), .1); g = luma(b.astype(float))
            st = [[int(min(255, 40 + .95 * v)), int(min(255, 40 + .95 * v)), int(min(255, 44 + .95 * v))] for v in g]
            out["hairs"].append({"name": nm, "src": "IMG_2080 without colour", "stops": st})
        else:
            out["hairs"].append({"name": nm, "src": "IMG_%d" % n, "stops": ramp_of(owner_hair_px(n), .1).tolist()})
    return out

# ------------------------------------------------------------------------------------------------------------ the atlases
def kit_of(role, a):
    uv = np.array(Image.open(os.path.join(W98, role + "_uv.png")))
    kit = (uv[..., 2] >> 4) > 0
    pp = os.path.join(W98, role + "_parts.png")
    if os.path.exists(pp):
        p = np.array(Image.open(pp))
        if p.ndim == 3: p = p[..., 0]
        if p.shape == kit.shape: kit |= p > 0
    return kit

def classes(role):
    """skin and hair masks of an atlas (H x W bool each), and its France ramps' luma levels per pixel"""
    js, a = K2.load(role); rects = kp.rects_of(js)
    kit = kit_of(role, a)
    hair = kp.hair_of(a, rects)
    h, l, ch = kp.hlc(a); h = np.where(h < 0, h + 360, h); op = a[..., 3] >= 8
    hue_hi = 45 if K2.is_player(role) else 37   # the keeper's yellow shades run to hue 45
    # hair: the brown patch round his head with colour in it; its near-black outline (and the eyes' black) stay. The
    # near-black strands inside the hair (2 px or more in from the outside, all but 2 of their 8 neighbours hair) go
    # with it at the ramp's dark end: left as drawn they read as a black box round a light (blond, grey) back of head
    tint = hair & (ch > .06) & (l > .045) & ~kit & op
    from scipy.ndimage import distance_transform_cdt, uniform_filter
    d_out = distance_transform_cdt(np.pad(op, 1), metric="chessboard")[1:-1, 1:-1]
    nb = np.rint(uniform_filter(hair.astype(np.float32), 3, mode="constant") * 9) - hair
    tint |= hair & ~tint & op & ~kit & (d_out >= 2) & (nb >= 6)
    del d_out, nb
    # skin: the engine's Skin() hue, widened to the drawing's red-brown shadows (hue 345-12: the back of a knee, a shin's
    # shade) and its bright highlights (lightness to .9), which left as drawn are light flecks on a dark-skinned man.
    # The kit maps hold every kit pixel (the red socks, the keeper's yellow), so the wider hue never reaches a garment.
    # Light near-greys (chroma under .1 above lightness .55) are the keepers' gloves' shading: never.
    skin = op & ((h <= hue_hi) | (h >= 345)) & (ch > .08) & (l < .9) & ~kit & ~hair & ~((ch < .1) & (l > .55))
    # specks: skin-coloured pixels of fewer than 4 (a kit edge's blend) stay as drawn
    for m in (skin, tint):
        lab, n = label(m, structure=S3); sz = np.bincount(lab.ravel()); small = sz < 4; small[0] = False; m[small[lab]] = False
    # the standing drawings' lowest 4 rows are his boots: never
    feet = feet_of(js, a)
    skin &= ~feet; tint &= ~feet
    return js, a, kit, skin, tint, feet

def feet_of(js, a):
    feet = np.zeros(a.shape[:2], bool)
    for k, v in js["frames"].items():
        if "/idle" in k or "/gk_set" in k or "/gk_ready" in k:
            x, y, _, w, h = v[:5]; op = a[y:y + h, x:x + w, 3] > 8; rows = np.nonzero(op.any(1))[0]
            if len(rows): feet[y + rows.max() - 3:y + rows.max() + 1, x:x + w] |= op[rows.max() - 3:rows.max() + 1]
    _, _, cfe = kp.hlc(a); return feet & (cfe < .2)

def cdf_levels(a, m):
    """each masked pixel's rank (0..1) by luma among all of m"""
    L = np.round(luma(a[..., :3].astype(np.float32))).astype(int).clip(0, 255)
    hist = np.bincount(L[m], minlength=256).astype(np.float64)
    cdf = (np.cumsum(hist) - hist / 2) / max(1, hist.sum())
    return cdf, cdf[L]

def build(write=True):
    data = ramps()
    # the France drawing's own ramps (measured on the outfield atlas; the keepers are the same man)
    js, a, kit, skin, tint, feet = classes("player")
    cdf_s, _ = cdf_levels(a, skin); cdf_h, _ = cdf_levels(a, tint)
    data["france_skin"] = ramp_of(a[skin][:, :3]).tolist(); data["france_hair"] = ramp_of(a[tint][:, :3]).tolist()
    data["cdf_skin"] = np.round(cdf_s, 4).tolist(); data["cdf_hair"] = np.round(cdf_h, 4).tolist()
    stats = {}
    for role in ROLES:
        if not K2.is_player(role): js, a, kit, skin, tint, feet = classes(role)
        L = np.round(luma(a[..., :3].astype(np.float32))).astype(int).clip(0, 255)
        o = np.zeros(a.shape, np.uint8)
        o[..., 0] = np.where(skin, 255, 0); o[..., 1] = np.where(tint, 255, 0)
        o[..., 2] = np.where(skin, np.round(cdf_s[L] * 255), 0); o[..., 3] = np.where(tint, np.round(cdf_h[L] * 255), 0)
        stats[role] = {"skin_px": int(skin.sum()), "hair_px": int(tint.sum())}
        print(role, stats[role])
        if write: Image.fromarray(o, "RGBA").save(os.path.join(W98, role + "_looks.png"), optimize=True)
    data["players"] = portraits(data)
    data["stats"] = stats
    if write:
        json.dump(data, open(os.path.join(W98, "looks.json"), "w"), indent=None, separators=(",", ":"))
    return data

# ------------------------------------------------------------------------------------------------------------ portraits
# light tones by family: the Northern European sides' lightest men take the pale model (IMG_2094), East Asia's light men
# the olive one (IMG_2100), everyone else's the fair one (IMG_2083)
PALE_NATIONS = {"germany", "norway", "denmark", "scotland", "england", "netherlands", "belgium", "austria", "usa", "croatia",
                "yugoslavia", "bulgaria", "romania", "south-africa"}
OLIVE_NATIONS = {"japan", "south-korea"}
SKIN_IX = {nm: i for i, (nm, _) in enumerate(SKINS)}
STYLES = ["as drawn", "shaved", "bald"]

def portrait_look(p, data, nation=None):
    """[skin, hair, style] of a portrait (280 x 420, face centred at x 140, eyes y 165, chin y 277).
    Skin: the median of the cheekbones' skin-hued pixels (beside and below the eyes, above any beard), by its luma:
    >= 168 the lightest (pale, olive or fair by nation), 155-168 fair, 143-155 tan, 130-143 brown, 115-130 dark,
    below that deep (East Asia: olive down to 143, then tan). Hair: the pixels of the top of his
    head (y 45-112) that are not his skin, against each hair ramp's middle stops. Style 1 (shaved) when under 60 % of
    the head's top is clearly not skin, 2 (bald) under 30 %."""
    a = np.asarray(Image.open(p).convert("RGBA")).astype(np.float64)
    op = a[..., 3] > 128
    h, l, ch = kp.hlc(a.astype(np.uint8))
    reg = np.zeros(op.shape, bool); reg[182:218, 98:120] = True; reg[182:218, 160:182] = True
    m = reg & op & (h >= 5) & (h <= 40) & (ch > .15)
    if m.sum() < 30: m = reg & op
    if not m.any(): return None
    sk = np.median(a[m][:, :3], 0); L = luma(sk[None])[0]
    # the portraits' tones run lighter and closer together than the models' (cheekbone luma 90-180): by bands
    if L >= 168: s = "olive" if nation in OLIVE_NATIONS else "pale" if nation in PALE_NATIONS else "fair"
    elif L >= 155: s = "olive" if nation in OLIVE_NATIONS else "fair"
    elif L >= 143: s = "olive" if nation in OLIVE_NATIONS else "tan"
    elif L >= 130: s = "brown" if nation not in OLIVE_NATIONS else "tan"
    elif L >= 115: s = "dark"
    else: s = "deep"
    top = a[45:112, 85:195]; tm = top[..., 3] > 128
    px = top[tm][:, :3]
    if not len(px): return [SKIN_IX[s], 0, 2]
    import colorsys
    def hls(c): hh, ll, ss = colorsys.rgb_to_hls(*(np.asarray(c, float) / 255.)); return hh * 360, ll, ss
    th, tl, tc = kp.hlc(top.astype(np.uint8)); th = np.where(th < 0, th + 360, th)[tm]; tc = tc[tm]
    sh, _, ss = hls(sk)
    pl = luma(px)
    # his scalp: skin hue, as light as his face (a lit bald head) ...
    skinlike = (np.abs(th - sh) < 10) & (pl >= .8 * L) & (tc > .12)
    hp = px[~skinlike] if (~skinlike).sum() >= 10 else px
    hc = np.median(hp, 0); hh, hl, hs = hls(hc); hL = luma(hc[None])[0]
    # ... or the same colour in its own shade (the top of a shaved head away from the light)
    scalp = abs(hh - sh) < 5 and abs(hs - ss) < .1 and hL > .5 * L
    style = 2 if skinlike.mean() > .6 or (scalp and skinlike.mean() > .25) else 1 if scalp or skinlike.mean() > .3 else 0
    # the colour, by its hue, lightness and saturation (the portraits' hair is drawn in a few tones per colour)
    if hc[1] > hc[0] + 25 or hc[2] > hc[0] + 25: name = "black" if hL < 60 else "dark brown" if hL < 100 else "blond"   # dyed (the green braids)
    elif hL < 30: name = "black"
    # v0.17 heads board (owner: "the Japan keeper must have black hair, not brown", and the other dark-haired men): a near-black
    # hair with no warmth in it (red over blue by 14 or less) is black; the warm ones (red-brown) stay dark brown
    elif hL < 38 and hc[0] - hc[2] <= 14: name = "black"
    elif hs < .15 and hL > 70: name = "grey"
    elif hh < 28 and hs > .58 and hL > 60: name = "ginger"
    elif hh >= 27 and hL > 105: name = "blond"
    elif hL >= 75: name = "brown"
    else: name = "dark brown"
    return [SKIN_IX[s], [n for n, _ in HAIRS].index(name), style]

# owner's corrections from the heads board (2026-12-05): "nigeria_2 (green ponytails) is a black player" (his portrait's
# cheekbones read light under the green dye's glow); the Japan keepers' hair is black. Same reading fault (a bald or lit scalp
# beside light cheekbones), found by the Fable audit and the skin sheet: nigeria_6 dark; jamaica_10 and _22 tan, not fair
OVERRIDE = {"nigeria_2": {"skin": "dark"}, "nigeria_6": {"skin": "dark"}, "jamaica_10": {"skin": "tan"}, "jamaica_22": {"skin": "tan"},
            "japan_1": {"hair": "black"}, "japan_12": {"hair": "black"}}

def portraits(data):
    out = {}; bare = []
    for f in sorted(os.listdir(PORTRAITS)):
        if not f.endswith(".png"): continue
        lk = portrait_look(os.path.join(PORTRAITS, f), data, f[:-4].rsplit("_", 1)[0])
        if lk is None: continue
        if lk[2]:
            # v0.17 board: the shaved and bald recolours were tried and dropped (the drawing's mullet keeps its shape, so a
            # scalp-coloured mullet reads as a mane, not a bare head). A shaved or bald man wears short-looking dark hair:
            # black on the brown, dark and deep tones, dark brown on the lighter ones (his stubble's colour is his scalp's)
            lk = [lk[0], HAIRS.index(("black", 2094)) if lk[0] >= SKIN_IX["brown"] else HAIRS.index(("dark brown", 2105)), 0]
            bare.append(f[:-4])
        o = OVERRIDE.get(f[:-4], {})
        if "skin" in o: lk = [SKIN_IX[o["skin"]], lk[1], lk[2]]
        if "hair" in o: lk = [lk[0], [n for n, _ in HAIRS].index(o["hair"]), lk[2]]
        out[f[:-4]] = lk
    data["bare_on_portrait"] = bare
    return out

# ------------------------------------------------------------------------------------------------------------ the replica
def hair_target(data, skin, hair, style=0):
    """the hair's target ramp (5 stops, linear light). Style 1 shaved: his scalp (his skin ramp from .1 to .6, a shade
    down) with a third of the hair colour in it for the stubble; 2 bald: the scalp alone (skin .2 to .8)"""
    H = lin(np.array(data["hairs"][hair]["stops"], float))
    if style == 0: return H
    S = np.array(data["skins"][skin]["stops"], float); lv = np.array(LEVELS)
    if style == 1: return .65 * ramp_at(S, .1 + .5 * lv) * .85 + .35 * H
    return ramp_at(S, .2 + .6 * lv)

def targets(data, skin, hair, style=0):
    """the material's 10 parameters: his skin and hair target ramps, 5 stops each, linear light; PFLooks::Ramps"""
    return lin(np.array(data["skins"][skin]["stops"], float)), hair_target(data, skin, hair, style)

def ramp_d(D, lv):
    x = np.clip(lv, 0, 1) * 4; i = np.minimum(x.astype(int), 3); f = (x - i)[..., None]
    return D[i] * (1 - f) + D[i + 1] * f

def apply(px, look, data, lk):
    """px RGBA (H x W x 4) as drawn (any kit), look its look map crop (RGBA), lk = [skin, hair(, style)]: the material
    per texel. A look pixel takes his ramp's colour at its level outright (the level is the drawing's own shading, so
    the shading stays); the weight is doubled so that a filtered texel half his skin, at the figure's edge or the kit's,
    is his colour too and no rim of the France skin shows (the board's 1:1 texels have weights 0 or 1 only)"""
    if lk is None: return px.copy()
    ts, th = targets(data, lk[0], lk[1], lk[2] if len(lk) > 2 else 0)
    c = lin(px[..., :3]); w = look.astype(np.float64) / 255.
    ws, wh = w[..., 0:1], w[..., 1:2]
    ls = np.where(ws[..., 0] > .002, w[..., 2] / np.maximum(ws[..., 0], 1e-6), 0)
    lh = np.where(wh[..., 0] > .002, w[..., 3] / np.maximum(wh[..., 0], 1e-6), 0)
    o = c + np.clip(2 * ws, 0, 1) * (ramp_d(ts, ls) - c)
    o = o + np.clip(2 * wh, 0, 1) * (ramp_d(th, lh) - o)
    out = px.copy(); out[..., :3] = np.round(srgb(o)).astype(np.uint8)
    return out

def load_data(): return json.load(open(os.path.join(W98, "looks.json")))

_maps = {}
def look_map(role):
    if role not in _maps: _maps[role] = np.array(Image.open(os.path.join(W98, role + "_looks.png")).convert("RGBA"))
    return _maps[role]

# ------------------------------------------------------------------------------------------------------------ checks
def checks(data=None, verbose=True, roles=None):
    """for every atlas, every skin x hair look: the pixels it changes are all look pixels, and none is kit (uv / part
    maps), a boot (the standing drawings' lowest 4 rows), a glove or any pixel outside the look map. Raises if not."""
    data = data or load_data(); res = {}
    for role in roles or ROLES:
        js, a = K2.load(role)
        kit = kit_of(role, a); feet = feet_of(js, a); lm = look_map(role)
        look = (lm[..., 0] > 0) | (lm[..., 1] > 0)
        # the keepers' gloves: light, colourless, thick blobs at the arm ends (never skin hue: kept out by construction)
        h, l, ch = kp.hlc(a); glove = (a[..., 3] > 8) & (ch < .1) & (l > .55)
        if K2.is_player(role): glove[:] = False
        bad = {"look_on_kit": int((look & kit).sum()), "look_on_boots": int((look & feet).sum()), "look_on_gloves": int((look & glove).sum())}
        # a pixel of weight 0 comes back through linear light as it went in: every 8-bit value, exactly
        v = np.arange(256, dtype=np.float64)
        bad["roundtrip_8bit"] = int((np.round(srgb(lin(v))) != v).sum())
        # and looks over every drawing of the atlas. The sum is per pixel and its weight-0 term is an exact 0, so a pixel
        # outside the map comes back the same for any look once the round trip holds; four far-apart looks are run in full
        changed_outside = 0; n = 0
        looks_all = [[0, 0, 0], [len(data["skins"]) - 1, 3, 1], [5, 4, 2], [2, len(data["hairs"]) - 1, 0]]
        band = 256
        for y0 in range(0, a.shape[0], band):
            sl = slice(y0, y0 + band); aa = a[sl]; ll = lm[sl]; out_m = ~look[sl]
            if not (ll[..., :2] > 0).any(): continue
            for lk in looks_all:
                o = apply(aa, ll, data, lk)
                changed_outside += int(((o != aa).any(-1) & out_m).sum())
        n = len(looks_all)
        bad["changed_outside_look"] = changed_outside
        res[role] = dict(bad, looks_checked=n, look_px=int(look.sum()))
        if verbose: print("check", role, res[role])
        assert all(v == 0 for v in bad.values()), "looks: %s touches pixels it must not: %s" % (role, bad)
    return res

def build_roles(roles):
    """v0.17 heads_keepers: the look maps of the keeper candidate sets (-pfgkhold keeper_gkhold_<v>, -pfgkdive2
    keeper_gkdive2, both keeper_gkhold_<v>_gkdive2; front and back). The game takes a set's own <role>_looks.png, so
    without one their keeper had no looks at all (France skin, brown hair). Same classes on their own atlas, levels on the
    France ramps already in looks.json (looks.json and the three approved maps untouched)"""
    data = load_data(); cdf_s, cdf_h = np.array(data["cdf_skin"]), np.array(data["cdf_hair"])
    for role in roles:
        js, a, kit, skin, tint, feet = classes(role)
        L = np.round(luma(a[..., :3].astype(np.float32))).astype(int).clip(0, 255)
        o = np.zeros(a.shape, np.uint8)
        o[..., 0] = np.where(skin, 255, 0); o[..., 1] = np.where(tint, 255, 0)
        o[..., 2] = np.where(skin, np.round(cdf_s[L] * 255), 0); o[..., 3] = np.where(tint, np.round(cdf_h[L] * 255), 0)
        Image.fromarray(o, "RGBA").save(os.path.join(W98, role + "_looks.png"), optimize=True)
        print(role, {"skin_px": int(skin.sum()), "hair_px": int(tint.sum())}, flush=True)

if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "build"
    if cmd == "roles":   # python -I Tools/coupe/looks.py roles keeper_gkhold_a keeper_gkhold_a_gkdive2 ...
        build_roles(sys.argv[2:])
    elif cmd == "build":
        d = build()
        r = checks(d); json.dump(r, open(os.path.join(ROOT, "ArtWork", "coupe", "looks_checks.json"), "w"), indent=1)
    elif cmd == "check" and len(sys.argv) > 2:   # v0.18: named roles only (the twins), the committed results file untouched
        checks(roles=sys.argv[2:])
    elif cmd == "check":
        r = checks(); json.dump(r, open(os.path.join(ROOT, "ArtWork", "coupe", "looks_checks.json"), "w"), indent=1)
    elif cmd == "ramps":
        print(json.dumps(ramps(), indent=1))
    elif cmd == "portraits":
        d = load_data(); d["players"] = portraits(d)
        json.dump(d, open(os.path.join(W98, "looks.json"), "w"), indent=None, separators=(",", ":"))
