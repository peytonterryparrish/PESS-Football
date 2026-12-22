"""v0.27 looks27: fifty more men with a head of their own (owner, 22 Dec 2026: "create 50 more character sprites with Pixel
Lab referencing 50 more cards that are in the game ... just them alone, will have their own look").

  python -I Tools/coupe/heads27.py draw [player ...]     the front drawing: his card stands beside the figure as the reference
  python -I Tools/coupe/heads27.py turn [player ...]     the picked front drawing turned to 8 directions
  python -I Tools/coupe/heads27.py library               the new heads appended under the old ones in W98A/heads.png, heads.json, heads_players.json "looks27"

One head per man, named after him (own_<player>); his hair keeps its drawn colour, his skin takes his own ramp as always.
Token: env PIXELLAB_API_TOKEN (never printed or stored)."""
import os, sys, json, math, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import numpy as np
from PIL import Image
import heads_catalogue as HC
import heads_draw as HD

S, M, L = (4, 5, 4, 2), (6, 6, 6, 5), (8, 6, 8, 12)   # how far past the drawn head the hair may reach
# player: (reach, face, words)   face: "" kept as drawn, "m" moustache rows open, "b" the whole lower face open
MEN = {
    "argentina_10": (L, "b", "long wavy golden brown hair parted in the middle falling to the shoulders, small brown goatee"),
    "argentina_18": (L, "", "very long thick black dreadlock curls hanging over the shoulders"),
    "austria_2": (L, "b", "long straight very dark brown, nearly black hair to the shoulders and a full thick very dark brown beard and moustache, no red"),
    "austria_22": ((3, 9, 3, 2), "", "tall black mohawk of sharp spikes standing straight up in the middle, sides shaved short"),
    "belgium_15": ((4, 7, 4, 1), "", "light brown hair swept up and back in a high side-swept quiff, short sides"),
    "brazil_9": ((6, 6, 6, 2), "", "rounded thick tight dark brown curls, a small round curly afro"),
    "bulgaria_2": (L, "b", "long wild shaggy light brown hair over the shoulders and a big full brown beard"),
    "bulgaria_22": ((4, 8, 4, 1), "", "tall spiky brown hair with pale frosted tips, spikes standing straight up"),
    "cameroon_7": ((1, 1, 1, 1), "b", "nearly bald shaved head with a thin black widow's peak of hair on top, thick black goatee and moustache circling the mouth"),
    "chile_7": ((8, 7, 8, 4), "", "big round very dark brown, almost black curly hair, a wide ball of curls covering the ears, no red"),
    "chile_11": (L, "", "long wavy jet black hair flowing over the shoulders, parted in the middle"),
    "colombia_10": ((7, 6, 7, 7), "b", "curly black hair to the neck, wet-look ringlets, pointed black chin goatee"),
    "croatia_9": ((4, 5, 4, 1), "", "short tight strawberry blond curls all over the head"),
    "denmark_11": ((7, 6, 7, 6), "b", "shaggy messy black hair over the ears to the neck, dark stubble beard"),
    "england_8": ((3, 3, 3, 1), "", "short bright ginger orange hair, neat short ginger crop"),
    "england_14": ((9, 7, 9, 7), "", "big wide wavy light brown hair, a voluminous mane down to the neck"),
    "france_15": (L, "", "long wavy golden blond hair falling to the shoulders, parted in the middle"),
    "germany_2": ((4, 8, 4, 1), "", "spiky pale yellow blond hair standing up in short spikes, short sides"),
    "germany_20": ((6, 6, 6, 5), "", "shaggy layered golden blond hair with strands over the forehead and ears, to the neck"),
    "iran_10": ((4, 5, 4, 1), "m", "thick bushy black hair and a very big thick black moustache"),
    "italy_16": ((1, 1, 1, 1), "b", "completely shaved bald head with only a dark shadow of hair, long black horseshoe moustache going down to the chin"),
    "italy_15": ((6, 6, 6, 4), "", "light brown bowl-shaped long fringe parted in the middle, straight hair covering the ears"),
    "jamaica_21": ((3, 3, 3, 3), "", "very dark brown cornrow braids tight to the head, thin rows of scalp seen between them, short braid ends beside the ears, clean shaven"),
    "japan_8": ((3, 5, 3, 1), "b", "short spiky dark red dyed hair and a small black goatee"),
    "japan_20": ((4, 7, 4, 1), "", "spiky copper orange-brown dyed hair brushed up into spikes, short sides"),
    "mexico_1": ((5, 6, 5, 4), "", "glossy jet black hair combed up in a high wavy pompadour, longer at the neck"),
    "mexico_16": (L, "", "very long wavy chestnut brown hair flowing over the shoulders"),
    "morocco_1": ((3, 4, 3, 3), "m", "slicked back shiny black hair, long sideburns and a wide thick black moustache"),
    "morocco_7": ((9, 6, 9, 12), "", "very long dark brown spiral curls over the shoulders, big and wide"),
    "morocco_16": ((6, 8, 6, 3), "", "messy black hair in long uneven tufts sticking out up and sideways"),
    "netherlands_19": ((5, 5, 5, 3), "", "golden brown wavy curly hair with loose curls over the forehead and ears"),
    "nigeria_20": ((5, 5, 5, 1), "", "short full black afro of small curls, straight hairline low over the forehead, close cut at the ears"),
    "norway_7": (L, "b", "long dark brown hair parted in the middle to the shoulders, brown goatee and moustache"),
    "norway_10": ((6, 6, 6, 2), "", "big mop of sandy blond curly hair, a thick curly top over the ears"),
    "paraguay_3": ((8, 5, 8, 14), "", "very long straight-to-wavy black hair hanging far down past the shoulders"),
    "romania_10": ((8, 8, 8, 5), "b", "big bleached pale blond curly hair standing up high, dark goatee"),
    "romania_13": ((8, 6, 8, 8), "", "long bleached yellow blond ringlet curls with dark roots, down to the neck"),
    "saudi-arabia_11": ((7, 6, 7, 6), "m", "thick wavy black hair to the neck and a black moustache"),
    "scotland_2": ((8, 5, 8, 13), "", "very long smooth golden blond hair falling over the shoulders like curtains"),
    "scotland_8": ((3, 4, 3, 1), "b", "short thick ginger orange hair and a full short ginger orange beard"),
    "south-africa_10": ((3, 8, 3, 0), "", "short black curly hair standing up high on top, sides shaved to the skin"),
    "south-korea_12": ((3, 5, 3, 1), "b", "short brushed-up copper brown dyed hair and a dark stubble beard"),
    "spain_1": ((4, 8, 4, 1), "", "pale straw blond bleached hair in short uneven upright spikes of different heights with darker roots, rounded outline, natural blond, not neon yellow"),
    "spain_2": ((10, 7, 10, 12), "", "huge long curly golden blond hair, very wide spiral curls over the shoulders"),
    "spain_6": ((5, 5, 5, 3), "", "straight jet black bowl cut with a thick straight fringe over the eyebrows, covering the ears"),
    "tunisia_1": ((5, 8, 5, 1), "", "dark brown curly hair, loose round curls, higher in the middle with a rounded domed outline, close at the sides"),
    "usa_6": ((8, 7, 8, 7), "", "shaggy thick pale straw blond mop of hair, long fringe and layers down to the neck"),
    "usa_20": ((8, 7, 8, 8), "", "wild messy very dark brown hair down to the shoulders, ragged long pointed strands beside the cheeks and neck"),
    "yugoslavia_5": ((9, 8, 9, 6), "", "very big bushy very dark brown curly hair, a tall wide curly mane down to the neck, no red"),
    "yugoslavia_6": ((4, 5, 4, 2), "b", "wavy reddish brown hair and a full reddish brown beard and moustache"),
}
LIGHT = "croatia_9 england_8 france_15 germany_2 germany_20 italy_15 romania_10 romania_13 scotland_2 scotland_8 spain_1 spain_2 usa_6 norway_10 argentina_10 japan_20 bulgaria_22 netherlands_19 belgium_15 mexico_16 morocco_7 norway_7 yugoslavia_6".split()
DARK = ("mexico_16", "morocco_7", "norway_7", "yugoslavia_6")   # drawn auburn, dark brown on their cards: their hair is browned in library()
RED = ("england_8", "scotland_8", "japan_20", "croatia_9") + DARK
PICK = {}   # player: seed of the picked front drawing (1 when not named)
P27 = os.path.join(HERE, "heads27_picks.json")
if os.path.exists(P27): PICK = json.load(open(P27))
name = lambda p: "own_" + p
for p, (g, f, w) in MEN.items(): HC.HEADS[name(p)] = dict(words=w, grow=g, basic=False, own=True, **({"skin_th": 28} if p in LIGHT else {"skin_th": 85} if p == "italy_16" else {}))   # (Roccaforte: shaved, all of his head is skin)


def mask(im, g, face):
    m = HD.hair_mask(im, g); a = np.asarray(im).astype(int)
    if face:
        r, gg, b = a[..., 0], a[..., 1], a[..., 2]; skin = (r > 150) & (r > gg + 25) & (gg > b) & (a[..., 3] > 0)
        z = np.zeros_like(m)
        if face == "m": z[100:103, 122:136] = True
        else: z[100:109, 121:137] = True
        m = (m | (z & skin))
    return m


def draw(p, seed):
    import plclient as pl
    g, face, w = MEN[p]; d = os.path.join(HD.OUT, name(p)); os.makedirs(d, exist_ok=True); f = os.path.join(d, "south_s%d.png" % seed)
    if os.path.exists(f): return f
    im = HD.base_fig(); m = mask(im, g, face); W, H = im.size
    card = Image.open(os.path.join(ROOT, "GameData", "Portraits", p + ".png")).convert("RGBA")
    card = card.crop(card.getbbox()); k = min(92 / card.width, 112 / card.height); card = card.resize((round(card.width * k), round(card.height * k)), Image.LANCZOS)
    can = im.copy(); can.paste(card, (1, 1), card)
    mk = Image.fromarray(np.where(m, 255, 0).astype(np.uint8)).convert("RGB")
    words = "1998 football video game pixel art. The small footballer on the right is the same man as the big portrait at the top left: give him that man's hair%s: %s. Blue polo jersey with a white collar, same face and skin as before" % (" and facial hair" if face else "", w)
    r = pl.run_job("/inpaint-v3", {"description": words[:1900], "inpainting_image": {"image": pl.b64img(can), "size": {"width": W, "height": H}},
                                   "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}}, "seed": seed, "no_background": True}, tag="v027_looks_%s_s%d" % (p, seed))
    k = np.asarray(pl.to_img((r.get("images") or [r.get("image")])[0]).convert("RGBA").resize((W, H), Image.NEAREST)).copy()
    o = np.asarray(im).copy(); o[m] = k[m]; o[o[..., 3] < 128] = 0   # only the open zone is taken from the answer
    Image.fromarray(o).save(f); return f


# (three answers grew the hair into a tree: "tall", "high" and "mane" are left out of the turn's words, for the drawing already has it)
TURN = {"austria_22": "short small black mohawk, sides shaved, the same size as in the first picture", "romania_10": "short blond curly hair, dark goatee, the same size as in the first picture",
        # (and these came out straight and blown to one side)
        "spain_2": "very curly golden blond hair, small tight spiral curls all over, hanging straight down to the shoulders on both sides, no wind, standing still",
        "romania_13": "very curly blond hair, small tight ringlet curls all over with dark roots, hanging down to the neck, no wind, standing still",
        "argentina_18": "long thin black dreadlocks hanging straight down over the shoulders, no wind, standing still",
        "yugoslavia_5": "dark brown curly hair down to the neck, the same size as in the first picture"}


def turn(p):
    s = PICK.get(p, 1); HC.HEADS[name(p)]["words"] = TURN.get(p, HC.HEADS[name(p)]["words"]); HD.rot(name(p), s)


def palettes(p):
    """his hair's colours (the picked front drawing, where it was drawn anew) and the colours of the face under it"""
    im = HD.base_fig(); g, face, w = MEN[p]; m = mask(im, g, face); b = np.asarray(im).astype(int); a = np.asarray(Image.open(os.path.join(HD.OUT, name(p), "south_s%d.png" % PICK.get(p, 1))).convert("RGBA")).astype(int)
    ys, xs = np.nonzero(m); top = np.zeros_like(m); top[:ys.min() + (ys.max() - ys.min()) // 2] = True
    h = a[m & top & (a[..., 3] > 0)][:, :3]; r, gg, bb = b[..., 0], b[..., 1], b[..., 2]; f = np.zeros_like(m); f[88:112, 118:140] = True
    k = b[f & ~HD.hair_mask(im, g) & (r > 120) & (r > gg + 20) & (gg > bb) & (b[..., 3] > 0)][:, :3]
    for v in ("south-east", "east", "north-east", "north", "north-west", "west", "south-west") if p in RED else ():   # the top of his head in the turned drawings
        q = np.asarray(Image.open(os.path.join(HD.OUT, name(p), "rot_s%d_%s.png" % (PICK.get(p, 1), v))).convert("RGBA")).astype(int); y = np.nonzero(q[..., 3].any(1))[0][0]; t = q[y:y + (12 if v == "north" else 6)]
        h = np.concatenate([h, t[t[..., 3] > 200][:, :3]])
    return h, k


def look_of(p, img, pal):
    """heads.head_look, and for blond, orange and red hair: a texel is his skin only when it is nearer his face's colours than his hair's (Nairn's and
    Larkspur's hair took their pale skin from the front)"""
    import heads as H
    from scipy.ndimage import convolve
    o = H.head_look(img, True, True, HC.HEADS[name(p)].get("skin_th", 45))
    if p not in LIGHT or not len(pal[0]) or not len(pal[1]): return o
    c = img[..., :3].astype(float); wt = np.array([.6, 1., 1.3])   # (their difference is in the blue)
    d = lambda P: np.partition(np.sqrt((((c[..., None, :] - P[None, None]) * wt) ** 2).sum(-1)), min(3, len(P) - 1), -1)[..., :4].mean(-1)
    op = img[..., 3] > 0; q = np.where(op, d(pal[1]) - d(pal[0]), 0.); K = np.ones((3, 3)); K[1, 1] = 3; v = convolve(np.clip(q, -30, 30), K, mode="constant") / np.maximum(convolve(op.astype(float), K, mode="constant"), 1)
    hair = op & (o[..., 0] > 0) & (v > 2); o[hair] = 0; return o


def cells_of(p):
    import heads as H
    cs = H.head_cells(name(p), PICK.get(p, 1)); r = []
    for di, d in enumerate(H.DIRS8):
        for ai, ang in enumerate(H.ANGLES):
            for part in ("upper", "lower"):
                c = cs[(d, ang)].get(part)
                if c and c[0] is not None: r.append((name(p), di, ai, part, c[0], c[1]))
    return p, r


def library():
    import heads as H
    W98A = H.W98A; js = json.load(open(os.path.join(W98A, "heads.json"))); pj = json.load(open(os.path.join(W98A, "heads_players.json")))
    old = {k: v for k, v in js["heads"].items() if not k.startswith("own_")}
    A, K = [np.asarray(Image.open(os.path.join(W98A, n)).convert("RGBA")) for n in ("heads.png", "heads_looks.png")]
    y0 = max(c[1] + c[3] for t in old.values() for s in t for c in s if c) + 2
    todo = [p for p in MEN if os.path.exists(os.path.join(HD.OUT, name(p), "rot_s%d_east.png" % PICK.get(p, 1)))]
    cells = []
    with cf.ProcessPoolExecutor(10) as ex:
        for p, r in ex.map(cells_of, todo): cells += r; print("head", p, flush=True)
    W = 4096; x, y, sh, pos = 0, y0, 0, {}
    for i in sorted(range(len(cells)), key=lambda i: -cells[i][4].shape[0]):
        h, w = cells[i][4].shape[:2]
        if x + w + 2 > W: x = 0; y += sh + 2; sh = 0
        pos[i] = (x + 1, y + 1); x += w + 2; sh = max(sh, h)
    Ht = int(math.ceil((y + sh + 2) / 256.)) * 256; Ht = max(Ht, 1024)
    at, lk = np.zeros((Ht, W, 4), np.uint8), np.zeros((Ht, W, 4), np.uint8)
    at[:y0 - 1] = A[:y0 - 1]; lk[:y0 - 1] = K[:y0 - 1]
    pal = {name(p): (p, palettes(p)) for p in todo}
    tab = {name(p): [[None, None] for _ in range(len(H.DIRS8) * len(H.ANGLES))] for p in todo}
    for i, (nm, di, ai, part, img, P) in enumerate(cells):
        px, py = pos[i]; h, w = img.shape[:2]; at[py:py + h, px:px + w] = img
        lk[py:py + h, px:px + w] = L = look_of(pal[nm][0], img, pal[nm][1])
        if pal[nm][0] in DARK:
            c = img[..., :3].astype(float); z = (img[..., 3] > 0) & (L[..., 0] == 0) & (c[..., 0] > c[..., 2] + 12) & (c[..., 0] > c[..., 1])
            y = c @ (.299, .587, .114); z &= y < 105; at[py:py + h, px:px + w, :3][z] = np.clip(y[..., None] * (1.0, .74, .52), 0, 255).astype(np.uint8)[z]
        tab[nm][di * len(H.ANGLES) + ai][0 if part == "upper" else 1] = [px, py, w, h, round(P[0], 2), round(P[1], 2)]
    Image.fromarray(at).save(os.path.join(W98A, "heads.png"), optimize=True); Image.fromarray(lk).save(os.path.join(W98A, "heads_looks.png"), optimize=True)
    js["size"] = [W, Ht]; js["heads"] = dict(old, **tab); json.dump(js, open(os.path.join(W98A, "heads.json"), "w"), separators=(",", ":"))
    pj["looks27"] = {p: name(p) for p in todo}; json.dump(pj, open(os.path.join(W98A, "heads_players.json"), "w"), separators=(",", ":"), sort_keys=True)
    print("heads.png %dx%d, %d new heads, %d cells" % (W, Ht, len(todo), len(cells)))


if __name__ == "__main__":
    assert len(MEN) == 50 and not set(MEN) & set(HC.DISTINCT)
    cmd, who = sys.argv[1], sys.argv[2:]
    if cmd == "library": library()
    else:
        def go(a):
            p, _, s = a.partition(":")
            try: (draw(p, int(s or 1)) if cmd == "draw" else turn(p)); print("ok", a, flush=True)
            except Exception as e: print("FAILED", a, str(e)[:300], flush=True)
        with cf.ThreadPoolExecutor(8) as ex: list(ex.map(go, who or list(MEN)))
