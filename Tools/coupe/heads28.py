"""v0.28 looks28: another fifty men with a head of their own (owner, 22 Dec 2026: "find another 50 players in the game with unique hairstyles or
looks and create characters for them as well"). The work is heads27's; here are the men, their words and the library step.

  python Tools/coupe/heads28.py draw|turn [player[:seed] ...]      python Tools/coupe/heads28.py library
Token: env PIXELLAB_API_TOKEN (never printed or stored)."""
import os, sys, json, math, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
import heads_catalogue as HC, heads_draw as HD, heads27 as B
L = B.L; OLD = set(B.MEN)
MEN = {
    "argentina_4": (L, "", "long straight jet black hair falling over the shoulders, swept back from the forehead"),
    "argentina_7": ((1, 1, 1, 1), "b", "completely shaved bald head, short black goatee and moustache circling the mouth"),
    "austria_7": ((8, 7, 8, 5), "", "big loose dark brown curls, thick round curly hair covering the ears"),
    "austria_10": ((6, 5, 6, 10), "", "curly black mullet: short curls on top, long wet curls hanging down over the neck and shoulders"),
    "belgium_21": ((8, 6, 8, 7), "", "thick wavy chestnut brown hair to the neck, parted in the middle, flicked out at the ends"),
    "bulgaria_6": ((6, 3, 6, 3), "", "balding: bare forehead and thin on top, with fuzzy light brown curls puffing out at both sides over the ears"),
    "bulgaria_14": ((1, 1, 1, 1), "b", "very short dark cropped receding hair and a big full thick dark brown beard and moustache"),
    "bulgaria_17": ((5, 5, 5, 10), "", "brown mullet: short on top and at the sides, long straight brown hair hanging at the back over the neck and shoulders"),
    "bulgaria_18": ((7, 6, 7, 5), "b", "shaggy wavy brown hair over the ears and a full thick brown beard and moustache"),
    "cameroon_10": ((5, 5, 5, 8), "b", "short thin black dreadlocks hanging to the neck, black goatee"),
    "cameroon_13": ((7, 7, 7, 3), "", "big round soft black afro, a wide even ball of tight curls"),
    "cameroon_15": ((4, 5, 4, 1), "m", "short curly black hair and a thick wide black moustache"),
    "colombia_2": (L, "", "very long straight brown hair hanging far down over the shoulders, parted in the middle"),
    "colombia_3": ((3, 4, 3, 1), "b", "slicked neat black hair, thick black moustache joined to a black goatee"),
    "colombia_11": ((10, 7, 10, 11), "", "huge wide mass of long tight black ringlet curls over the shoulders, curly fringe over the forehead"),
    "colombia_19": ((8, 5, 8, 13), "", "long wavy black hair with loose curls falling well past the shoulders, off the forehead"),
    "croatia_19": ((6, 6, 6, 9), "", "brown mullet with a spiky short fringe, long hair curling out at the neck on both sides"),
    "denmark_10": ((6, 7, 6, 2), "", "light brown hair combed over from one side in a big swept wave across the forehead, short sides"),
    "england_5": ((5, 5, 5, 3), "m", "brown hair parted in the middle in two short curtains, and a brown moustache"),
    "england_6": ((5, 5, 5, 9), "", "thin dark brown dreadlocks tied back from the forehead, ends hanging beside the neck"),
    "france_6": ((2, 2, 2, 1), "", "balding: bare on top with one small thin tuft of dark hair at the front, short dark hair at the sides"),
    "germany_5": ((2, 2, 2, 1), "b", "short receding black hair with a deep widow's peak and a full short black and grey beard"),
    "germany_6": ((6, 8, 6, 1), "", "messy bleached yellow blond hair in many short spikes with darker roots, short sides"),
    "germany_10": ((7, 6, 7, 8), "", "straight sandy blond hair, fringe parted in the middle, longer layers over the ears down to the neck"),
    "iran_2": ((3, 3, 3, 1), "m", "short receding black hair and a very big thick bushy black moustache"),
    "iran_11": ((7, 7, 7, 3), "b", "messy uneven dark brown curls sticking out all around, dark stubble beard"),
    "italy_11": ((8, 6, 8, 7), "", "long wavy light golden brown hair to the neck, brushed back from the forehead"),
    "jamaica_11": ((6, 4, 6, 12), "", "long thick black dreadlocks hanging over the shoulders on both sides"),
    "japan_17": ((4, 5, 4, 1), "b", "short dark red dyed hair and a small dark red chin beard"),
    "mexico_13": ((9, 5, 9, 13), "", "long thick wavy jet black hair spreading over both shoulders"),
    "morocco_8": ((1, 1, 1, 1), "b", "very short cropped black hair with a sharp line, thin black beard along the jaw joined to a goatee and moustache"),
    "morocco_12": ((9, 7, 9, 5), "", "big wide bushy dark brown curls, a round wild curly head of hair covering the ears"),
    "netherlands_4": ((1, 1, 1, 1), "", "completely bald shiny head, no hair at all, thin brown eyebrows"),
    "netherlands_7": ((7, 6, 7, 8), "", "short black twisted dreadlocks falling to the sides and down to the neck, some over the forehead"),
    "nigeria_3": ((6, 5, 6, 9), "", "thin dark brown dreadlocks hanging around the face down to the neck"),
    "norway_1": ((6, 5, 6, 5), "", "pale yellow blond hair parted in the middle in two long curtains down to the cheeks"),
    "norway_9": ((7, 5, 7, 11), "", "long light brown hair with blond streaks, parted in the middle, straight down to the shoulders"),
    "paraguay_10": ((9, 7, 9, 5), "", "very big round dark brown curly afro, a wide ball of loose curls covering the ears"),
    "romania_4": ((5, 6, 5, 1), "b", "short bleached pale blond spiky curls and a reddish brown goatee and moustache"),
    "romania_11": ((7, 6, 7, 5), "", "bleached yellow blond hair with a dark parting in the middle, two long curtains over the ears"),
    "saudi-arabia_2": ((2, 3, 2, 1), "m", "short receding black hair and a very thick wide black moustache"),
    "scotland_12": ((4, 5, 4, 2), "m", "neat thick black hair combed to one side and a wide thick black moustache"),
    "south-africa_20": ((5, 5, 5, 8), "", "dark brown cornrow braids tight to the head, braid ends hanging behind the ears to the neck"),
    "south-korea_21": ((5, 8, 5, 1), "", "jet black hair gelled into many sharp short spikes in all directions, short sides"),
    "spain_7": ((6, 5, 6, 3), "", "golden blond hair with dark roots parted in the middle in two short curtains over the forehead"),
    "spain_22": ((5, 8, 5, 1), "", "light brown hair with blond tips brushed up into messy short spikes"),
    "tunisia_8": ((1, 1, 1, 1), "m", "completely shaved bald head and a thick black moustache"),
    "usa_4": ((11, 8, 11, 9), "", "enormous wide dark brown curly hair, a huge round cloud of loose curls down to the shoulders"),
    "usa_9": ((7, 6, 7, 10), "m", "long straight brown mullet with a feathered fringe, hair down over the neck and shoulders, and a brown moustache"),
    "yugoslavia_19": ((8, 6, 8, 9), "", "long black curly hair, wet ringlets down to the shoulders"),
}
LIGHT = "belgium_21 bulgaria_6 bulgaria_17 bulgaria_18 denmark_10 england_5 germany_6 germany_10 italy_11 japan_17 norway_1 norway_9 romania_4 romania_11 spain_7 spain_22 usa_9 croatia_19".split()
BARE = ("argentina_7", "netherlands_4", "tunisia_8")
DARK = (); RED = ("japan_17",); TURN = {}; PICK = {}
P28 = os.path.join(HERE, "heads28_picks.json")
if os.path.exists(P28):
    q = json.load(open(P28)); PICK = q.get("pick", {}); TURN = q.get("turn", {}); DARK = tuple(q.get("dark", [])); LIGHT = [p for p in LIGHT if p not in q.get("notlight", [])] + q.get("light", []); RED = RED + DARK
B.MEN, B.LIGHT, B.DARK, B.RED, B.TURN, B.PICK = MEN, LIGHT, DARK, RED, TURN, PICK
name = B.name
for p, (g, f, w) in MEN.items(): HC.HEADS[name(p)] = dict(words=w, grow=g, basic=False, own=True, **({"skin_th": 28} if p in LIGHT else {"skin_th": 85} if p in BARE else {}))


def cells_of(p): return B.cells_of(p)   # (in this module, so a worker process has these men)


def library():
    """the new heads under those of v0.27, which stay where they are"""
    import heads as H
    W98A = H.W98A; js = json.load(open(os.path.join(W98A, "heads.json"))); pj = json.load(open(os.path.join(W98A, "heads_players.json"))); mine = {name(p) for p in MEN}
    old = {k: v for k, v in js["heads"].items() if k not in mine}
    A, K = [np.asarray(Image.open(os.path.join(W98A, n)).convert("RGBA")) for n in ("heads.png", "heads_looks.png")]
    y0 = max(c[1] + c[3] for t in old.values() for s in t for c in s if c) + 2
    todo = [p for p in MEN if os.path.exists(os.path.join(HD.OUT, name(p), "rot_s%d_east.png" % PICK.get(p, 1)))]; cells = []
    with cf.ProcessPoolExecutor(8) as ex:
        for p, r in ex.map(cells_of, todo): cells += r; print("head", p, flush=True)
    W = 4096; x, y, sh, pos = 0, y0, 0, {}
    for i in sorted(range(len(cells)), key=lambda i: -cells[i][4].shape[0]):
        h, w = cells[i][4].shape[:2]
        if x + w + 2 > W: x = 0; y += sh + 2; sh = 0
        pos[i] = (x + 1, y + 1); x += w + 2; sh = max(sh, h)
    Ht = int(math.ceil((y + sh + 2) / 256.)) * 256; at, lk = np.zeros((Ht, W, 4), np.uint8), np.zeros((Ht, W, 4), np.uint8)
    at[:y0 - 1] = A[:y0 - 1]; lk[:y0 - 1] = K[:y0 - 1]; pal = {name(p): (p, B.palettes(p)) for p in todo}
    tab = {name(p): [[None, None] for _ in range(len(H.DIRS8) * len(H.ANGLES))] for p in todo}
    for i, (nm, di, ai, part, img, P) in enumerate(cells):
        px, py = pos[i]; h, w = img.shape[:2]; at[py:py + h, px:px + w] = img; pl = pal[nm][0]; lk[py:py + h, px:px + w] = Lk = B.look_of(pl, img, pal[nm][1])
        if pl in DARK:
            c = img[..., :3].astype(float); z = (img[..., 3] > 0) & (Lk[..., 0] == 0) & (c[..., 0] > c[..., 2] + 12) & (c[..., 0] > c[..., 1]); yy = c @ (.299, .587, .114); z &= yy < 105
            at[py:py + h, px:px + w, :3][z] = np.clip(yy[..., None] * (1.0, .74, .52), 0, 255).astype(np.uint8)[z]
        tab[nm][di * len(H.ANGLES) + ai][0 if part == "upper" else 1] = [px, py, w, h, round(P[0], 2), round(P[1], 2)]
    Image.fromarray(at).save(os.path.join(W98A, "heads.png"), optimize=True); Image.fromarray(lk).save(os.path.join(W98A, "heads_looks.png"), optimize=True)
    js["size"] = [W, Ht]; js["heads"] = dict(old, **tab); json.dump(js, open(os.path.join(W98A, "heads.json"), "w"), separators=(",", ":"))
    pj["looks28"] = {p: name(p) for p in todo}; json.dump(pj, open(os.path.join(W98A, "heads_players.json"), "w"), separators=(",", ":"), sort_keys=True)
    print("heads.png %dx%d, %d new heads, %d cells, %d heads in all" % (W, Ht, len(todo), len(cells), len(js["heads"])))


if __name__ == "__main__":
    assert len(MEN) == 50 and not set(MEN) & (set(HC.DISTINCT) | OLD), len(MEN)
    cmd, who = sys.argv[1], sys.argv[2:]
    if cmd == "library": library()
    else:
        def go(a):
            p, _, s = a.partition(":")
            try: (B.draw(p, int(s or 1)) if cmd == "draw" else B.turn(p)); print("ok", a, flush=True)
            except Exception as e: print("FAILED", a, str(e)[:300], flush=True)
        with cf.ThreadPoolExecutor(8) as ex: list(ex.map(go, who or list(MEN)))
