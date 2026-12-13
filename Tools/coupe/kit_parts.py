"""v0.15 kit parts: which part of the kit every pixel of the France takes atlas is, so the load-time recolour (PFSprites.cpp
RecolourTakes) moves each part to the nation's colour without touching hair, skin or boots.
Owner (v0.14.1, USA): "they all have gray ... white hair, and there's a lot of white bleed through on the shorts." The
old per-colour kit maps matched the nearest France colour within 40, so brown hair near France's dark red took the
socks' colour and shorts shades that had no key stayed white.

  python Tools/coupe/kit_parts.py            -> GameData/Sprites/W98A/player_parts.png (8-bit grey, same size as player.png)
                                                and <role>_head.png for player, keeper, keeper_back (255 = his head)
  python Tools/coupe/kit_parts.py --preview usa brazil ...  -> ArtWork/coupe/kit_bleed_v015/<nation>.parts.png

A value is part * 16 + source:
  part   0 none (skin, hair, boots, outline), 1 shirt, 2 trim (chest stripe, shorts badge, sock band), 3 shorts, 4 socks,
         5 number (white print on the shirt)
  source 0 France blue, 1 France white, 2 France red: the shading is the pixel's brightness against that colour's own
The engine: colour = the nation kit's part colour x K, K = luma(pixel) / ref[source] (refs .25 .945 .354); a light
target (luma > .59) takes K' = clamp(.45 + .55 K, .55, 1.04), any other clamp(K, .35, 1.3). A number takes the trim
colour unless it is too close to the shirt, then black or white, whichever shows.
v0.16 (owner: "their heads are still changing color on the top of the hair"): the red-brown highlights on top of his hair
(about 7b1d15) are in France red's hue, so they were socks; his hair is now found in every drawing (hair_of) and is never
kit. The keepers keep the per-colour maps, which move France's black and dark greys, so their heads (head_of) are kept
as drawn through <role>_head.png."""
import json, os, sys
import numpy as np
from PIL import Image
from scipy.ndimage import uniform_filter
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
W = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")
REF = (.25, .945, .354)

def classes(a):
    """per pixel: 0 blue, 1 white, 2 red, 3 pale blue-grey shade (white or nothing, by its neighbours), -1 none (France
    home kit families); and the chroma and the skin mask (as the engine's Skin())"""
    rgb = a[..., :3].astype(np.float32); al = a[..., 3]
    mx, mn = rgb.max(-1), rgb.min(-1); d = np.maximum(mx - mn, 1e-3); ch = (mx - mn) / 255; l = (mx + mn) / 510
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    h = np.where(mx == r, 60 * (((g - b) / d) % 6), np.where(mx == g, 60 * ((b - r) / d + 2), 60 * ((r - g) / d + 4)))
    h = np.where(mx == mn, 0, h)
    out = np.full(al.shape, -1, np.int8)
    out[(h >= 180) & (h <= 300) & (ch < .18) & (l >= .35) & (l < .62)] = 3
    out[(h >= 195) & (h <= 258) & (ch >= .18) & (l < .78)] = 0
    out[(l >= .62) & ((ch < .06) | ((h >= 180) & (h <= 300) & (ch < .3)))] = 1
    out[((h >= 340) | (h <= 8)) & (ch >= .40)] = 2
    out[al < 8] = -1
    skin = (h >= 12) & (h <= 45) & (ch > .1) & (l < .8) & (al >= 8)
    return out, ch, skin

def hlc(a):
    """hue (-180..180, so France red's 340-360 is just below 0), HSL lightness and chroma, 0..1"""
    rgb = a[..., :3].astype(np.float32); r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    mx, mn = rgb.max(-1), rgb.min(-1); d = np.maximum(mx - mn, 1e-3)
    h = np.where(mx == r, 60 * (((g - b) / d) % 6), np.where(mx == g, 60 * ((b - r) / d + 2), 60 * ((r - g) / d + 4)))
    h = np.where(mx == mn, 0, h); h = np.where(h > 180, h - 360, h)
    return h, (mx + mn) / 510, (mx - mn) / 255

def rects_of(js):
    """every drawing's rectangle in an atlas (x, y, w, h), once"""
    return sorted({(v[0], v[1], v[3], v[4]) for v in js["frames"].values()})

def hair_of(a, rects):
    """v0.16 the hair of every drawing (owner: "their heads are still changing color on the top of the hair"): the largest
    patch of dark hair-brown in the drawing is his hair (checked on every take: the boots are grey-black, the skin lighter),
    with the patches of it within 4 px (long hair parted in the middle is two), grown 3 px over the hair's own colours (the
    red-brown highlights on top, about 7b1d15, are in France red's hue), its small holes filled"""
    from scipy.ndimage import label, binary_dilation, binary_fill_holes
    h, l, ch = hlc(a); op = a[..., 3] >= 8
    dark = op & (l < .25) & (h > -5) & (h < 30) & (ch > .06)
    lab, n = label(dark, structure=np.ones((3, 3)))
    sz = np.bincount(lab.ravel(), minlength=n + 1); sz[0] = 0
    keep = np.zeros(n + 1, bool)
    for x, y, w, hh in rects:
        u = np.unique(lab[y:y + hh, x:x + w]); u = u[u > 0]
        if len(u): keep[u[np.argmax(sz[u])]] = True
    hair = keep[lab]
    for _ in range(2):
        u = np.unique(lab[binary_dilation(hair, np.ones((9, 9), bool)) & dark]); keep[u[u > 0]] = True; hair = keep[lab]
    fam = op & (h > -12) & (h < 32) & (l < .40)
    for _ in range(3): hair |= binary_dilation(hair, np.ones((3, 3), bool)) & fam
    holes = binary_fill_holes(hair) & ~hair
    hl, hn = label(holes); hs = np.bincount(hl.ravel(), minlength=hn + 1); small = hs <= 8; small[0] = False
    return hair | small[hl]

def head_of(a, rects, hair=None):
    """the whole head, which the per-colour recolour (the keepers) leaves as drawn: the hair, the face's skin joined to it
    (within 10 px; hue up to 40, as the keeper's yellow shading from 41 up is kit), the eyes, brows and mouth they close
    round (holes up to 12 px), and the dark outline round it all. Every other patch of the hair's dark brown is kept
    too, with the brown round it (in a dive the arm can hide most of his hair, and then the biggest brown patch in the
    drawing is a knee's shadow, not his hair), but only near the head does the black round it go with it: further off
    that black is the keeper's shorts and boots, which are kit."""
    from scipy.ndimage import label, binary_dilation, binary_fill_holes
    if hair is None: hair = hair_of(a, rects)
    h, l, ch = hlc(a); op = a[..., 3] >= 8
    # hair_of grows over black too (the hair's outline); here black reaches 1 px past the brown, so a black elbow patch
    # on the keeper's sleeve next to his hair stays kit
    tint = hair & (ch > .06); hair = tint | (hair & binary_dilation(tint, np.ones((3, 3), bool)))
    skin = op & (h >= 12) & (h <= 40) & (ch > .1) & (l < .8)
    near = binary_dilation(hair, np.ones((3, 3), bool), iterations=10)
    sl, sn = label(skin & near, structure=np.ones((3, 3)))
    touch = np.zeros(sn + 1, bool); touch[np.unique(sl[binary_dilation(hair, np.ones((3, 3), bool))])] = True; touch[0] = False
    core = hair | touch[sl]
    dark = op & (l < .25) & (h > -5) & (h < 30) & (ch > .06)
    fam = op & (h > -12) & (h < 32) & (l < .40) & (ch > .06)
    other = dark.copy()
    for _ in range(3): other |= binary_dilation(other, np.ones((3, 3), bool)) & fam
    head = core | other
    holes = binary_fill_holes(head) & ~head
    hl, hn = label(holes); hs = np.bincount(hl.ravel(), minlength=hn + 1); small = hs <= 12; small[0] = False
    head |= small[hl]
    near = binary_dilation(core, np.ones((3, 3), bool), iterations=8)
    return head | (binary_dilation(head & near, np.ones((3, 3), bool)) & op & (l < .25))

def parts(a, rects=None, hair=None):
    """the part map; rects (the drawings' rectangles) lets it find each drawing's hair, which is never kit"""
    from scipy.ndimage import label, binary_dilation
    c, ch, skin = classes(a)
    cnt = lambda m, n: uniform_filter(m.astype(np.float32), n, mode="constant") * n * n
    b9, w9, r9 = cnt(c == 0, 9), cnt(c == 1, 9), cnt(c == 2, 9)
    b15, w15 = cnt(c == 0, 15), cnt(c == 1, 15)
    p = np.zeros(c.shape, np.uint8); src = np.where(c < 0, 0, c).astype(np.uint8)
    blue, white, red, pale = c == 0, c == 1, c == 2, c == 3
    p[blue] = 1
    inshorts = blue & (w9 > 1.3 * b9)
    p[inshorts & (ch >= .35)] = 2            # the badge and stripes on the white shorts
    p[inshorts & (ch < .35)] = 3; src[inshorts & (ch < .35)] = 1   # the shorts' own blue-grey shading
    p[blue & (r9 > 1.3 * b9)] = 2            # the band at the top of the socks
    p[white] = 3
    p[white & (b15 > 1.6 * w15)] = 5         # numbers and collar print on the shirt
    p[pale & (w9 > b9) & (w9 > 6)] = 3; src[pale] = 1
    p[red] = 4
    p[red & (b9 > r9)] = 2                   # the chest stripe
    # never on skin: a light fleck on an arm or a face has more skin than kit round it
    kit = p > 0
    p[kit & (cnt(skin, 5) > cnt(kit, 5))] = 0
    # never the hair (owner, v0.16: "their heads are still changing color on the top of the hair"): the hair's red-brown
    # highlights (about 7b1d15, lightness .28-.36, chroma .40-.48) fall in France red's hue, so the top of the head took the
    # socks' colour. France red as drawn (the socks, the chest band) has its bright red (about ef1b19) in the same patch,
    # its shading joined to it; a red patch with no bright red in it that touches the hair is hair. (One with no bright red
    # elsewhere stays kit: a sock in shadow on the far leg has none either.)
    if hair is None and rects is not None: hair = hair_of(a, rects)
    if hair is not None:
        _, l, _ = hlc(a)
        lab, n = label(red, structure=np.ones((3, 3)))
        lit = np.zeros(n + 1, bool); lit[np.unique(lab[red & (l > .40) & (ch > .70)])] = True
        near = np.zeros(n + 1, bool); near[np.unique(lab[red & binary_dilation(hair, np.ones((3, 3), bool))])] = True
        lit[0] = True
        p[(red & ~lit[lab] & near[lab]) | hair] = 0
    # specks: kit islands under 4 pixels go
    lab, n = label(p > 0); sz = np.bincount(lab.ravel()); small = sz < 4; small[0] = False
    p[small[lab]] = 0
    return np.where(p > 0, p * 16 + src, 0).astype(np.uint8)

def luma(c): return (.299 * c[..., 0] + .587 * c[..., 1] + .114 * c[..., 2]) / 255

def recolour(a, pm, kit):
    """the engine's recolour in numpy (kit: shirt, trim, shorts, socks as 0..255 RGB)"""
    shirt, trim, shorts, socks = [np.array(k, np.float32) for k in kit]
    lum = lambda c: (.299 * c[0] + .587 * c[1] + .114 * c[2]) / 255
    num = trim
    if abs(lum(trim) - lum(shirt)) < .22 and np.abs(trim - shirt).sum() < 160:
        num = np.array([24, 24, 28] if lum(shirt) > .5 else [244, 244, 244], np.float32)
    cols = {1: shirt, 2: trim, 3: shorts, 4: socks, 5: num}
    out = a.copy(); rgb = a[..., :3].astype(np.float32); L = luma(rgb)
    part, src = pm // 16, pm % 16
    for k, col in cols.items():
        m = part == k
        if not m.any(): continue
        K = L[m] / np.array(REF, np.float32)[src[m]]
        K = np.clip(.45 + .55 * K, .55, 1.04) if lum(col) > .59 else np.clip(K, .35, 1.3)
        out[..., :3][m] = np.clip(col[None, :] * K[:, None], 0, 255).astype(np.uint8)
    return out

def kit_of(nat, kind="home"):
    n = {x["id"]: x for x in json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json")))["items"]}[nat]
    k = n["kits"][kind]; hx = lambda h: tuple(int(h[1 + i:3 + i], 16) for i in (0, 2, 4))
    return [hx(k[x]) for x in ("shirt", "trim", "shorts", "socks")]

def model(atlas, pm, hair=None):
    """v0.15 the Name & Kit picker: the man standing, front and back, side by side, and his part map
    (GameData/Sprites/W98A/kit_model.png, kit_model_parts.png). The game keeps only the kit and blows it up."""
    js = json.load(open(os.path.join(W, "player.json")))
    if hair is None: hair = np.zeros(pm.shape, bool)
    out = []
    for d in ("south", "north"):
        k = next(k for k in ("%s/idle_00_f00" % d, "%s/walk_00_f00" % d) if k in js["frames"])
        x, y, _, w, h = js["frames"][k][:5]; out.append((atlas[y:y + h, x:x + w], pm[y:y + h, x:x + w], hair[y:y + h, x:x + w]))
    H = max(a.shape[0] for a, _, _ in out) + 4; Wd = sum(a.shape[1] for a, _, _ in out) + 12
    img = np.zeros((H, Wd, 4), np.uint8); prt = np.zeros((H, Wd), np.uint8); hr = np.zeros((H, Wd), bool); x0 = 2
    for a, p, hm in out:
        h, w = p.shape; img[H - 2 - h:H - 2, x0:x0 + w] = a; prt[H - 2 - h:H - 2, x0:x0 + w] = p; hr[H - 2 - h:H - 2, x0:x0 + w] = hm; x0 += w + 8
    # part 7: kit pixels of no family (the pink-white edge of the chest band) kept as drawn, where kit surrounds them
    # (never the hair at the collar)
    c, ch, skin = classes(img); kit = prt > 0
    nb = uniform_filter(kit.astype(np.float32), 5, mode="constant") * 25
    keep = (prt == 0) & ~skin & ~hr & (img[..., 3] > 8) & (nb >= 10) & (luma(img[..., :3].astype(np.float32)) > .3)
    prt[keep] = 7 * 16
    Image.fromarray(img, "RGBA").save(os.path.join(W, "kit_model.png")); Image.fromarray(prt, "L").save(os.path.join(W, "kit_model_parts.png"))
    print("kit_model.png", img.shape)

def heads(role):
    """v0.16 <role>_head.png (8-bit grey, the atlas's size): 255 where a drawing's head is (hair, face, eyes, and the outline
    round them), which the per-colour recolour (the keepers, and -pfoldkits) leaves as drawn: the keeper kit maps move
    France's black and dark greys, and his hair and its outline are as dark"""
    p = os.path.join(W, role + ".png")
    if not os.path.exists(p): return
    a = np.array(Image.open(p).convert("RGBA"))
    hd = head_of(a, rects_of(json.load(open(os.path.join(W, role + ".json"))))) & (a[..., 3] > 0)
    Image.fromarray(np.where(hd, 255, 0).astype(np.uint8), "L").save(os.path.join(W, role + "_head.png"), optimize=True)
    print(role + "_head.png", hd.shape, "head pixels %d" % hd.sum())

def main():
    atlas = np.array(Image.open(os.path.join(W, "player.png")).convert("RGBA"))
    hair = hair_of(atlas, rects_of(json.load(open(os.path.join(W, "player.json")))))
    pm = parts(atlas, hair=hair)
    if "--preview" not in sys.argv:
        Image.fromarray(pm, "L").save(os.path.join(W, "player_parts.png"), optimize=True)
        print("player_parts.png", pm.shape, "kit pixels %.1f%%" % (100 * (pm > 0).sum() / max(1, (atlas[..., 3] > 8).sum())))
        model(atlas, pm, hair)
        for role in ("player", "keeper", "keeper_back"): heads(role)
        return
    js = json.load(open(os.path.join(W, "player.json")))
    picks = [(d, a) for a in ("walk_00_f03", "run_00_f04", "shot_00_f05", "idle_00_f00") for d in ("south", "east", "north", "north-west")]
    rects = [js["frames"]["%s/%s" % p][:5] for p in picks if "%s/%s" % p in js["frames"]]
    out = os.path.join(ROOT, "ArtWork", "coupe", "kit_bleed_v015"); os.makedirs(out, exist_ok=True)
    for arg in [x for x in sys.argv[1:] if not x.startswith("--")]:
        nat, _, kind = arg.partition(":"); kit = kit_of(nat, kind or "home")
        cw = max(r[3] for r in rects); ch = max(r[4] for r in rects)
        sheet = Image.new("RGBA", (cw * len(rects), ch * 2), (60, 120, 60, 255))
        for i, (x, y, _, w, h) in enumerate(rects):
            a = atlas[y:y + h, x:x + w]; o = recolour(a, pm[y:y + h, x:x + w], kit)
            sheet.alpha_composite(Image.fromarray(a), (i * cw, 0)); sheet.alpha_composite(Image.fromarray(o), (i * cw, ch))
        sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(os.path.join(out, "%s%s.parts.png" % (nat, "_" + kind if kind else "")))
        print(arg)

if __name__ == "__main__":
    main()
