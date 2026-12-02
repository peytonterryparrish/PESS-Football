"""v0.11.1 preview build (owner: "add all of the new sprites that we are now working on in the game, and remove all the old
sprites ... use what we've got so far"): character 1 of the NOV 28 pack (P01) and his keeper (PK1) as the game's only bodies.

Sources, all scaled from the 100 px drawn body to the game's 64 px one (premultiplied box filter, hard alpha):
  - idle: the pack's own 8-direction stances (outfield) / the keeper's ready pose
  - every Best the owner marked in the casting galleries (ArtWork/c1_picks/round1.json, round2.json), as approved takes
  - round 3 Bests (ArtWork/c1_picks/round3.json) bring the first picked run, sprint and dribble; round 2 take 00 stands in only for an action still without a Best
Every take is drawn in one direction only, so its frames are registered under all 12 directions (mirrored for the ones
facing the other way): a man running at the camera is drawn side-on. Kit pixels are keyed (shirt / trim / shorts /
socks) so every club's kit recolours them, as the old bodies did.
  python Tools/pipeline/build_c1_atlas.py
Output: GameData/Sprites/P01.{png,json}, PK1.{png,json}"""
import json, os, sys, glob, colorsys
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pixellab"))
from loose_ball import strip as strip_ball

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUTD = os.path.join(ROOT, "GameData", "Sprites")
PACK = os.path.join(ROOT, "ArtSource", "Packs", "NOV28", "NEW ART ASSESTS NOV 28")
ST = os.path.join(PACK, "superstar96_player_sprites_transparent_pngs_v3", "01_8_Directions_Tight")
R1 = os.path.join(ROOT, "ArtWork", "c1_candidates"); R2 = os.path.join(ROOT, "ArtWork", "c1_round2"); R3 = os.path.join(ROOT, "ArtWork", "c1_round3")
R4 = os.path.join(ROOT, "ArtWork", "c1_round4"); R5 = os.path.join(ROOT, "ArtWork", "c1_round5")
PICKS = os.path.join(ROOT, "ArtWork", "c1_picks")
CELL, PIVOT_Y, COLS = 96, 88, 64
K = 0.64                      # 100 px drawn body -> 64 px game body
STANCE_K = 100 / 346.0 * K    # the pack's stances are 346 px tall
DIRS = ["south", "a030", "a060", "east", "a120", "a150", "north", "a210", "a240", "west", "a300", "a330"]
RIGHT = {"a030", "a060", "east", "a120", "a150"}; LEFT = {"a330", "a300", "west", "a240", "a210"}
REGION_CODE = {"shirt": 40, "shorts": 80, "socks": 120, "trim": 160}; SHADES = [64, 128, 192, 255]

# c1 action -> (game animation base name, direction the take faces in its frames)
# outfield takes drawn from the pack's key poses face as their pose does; round 2 takes are all side-on (east)
P_MAP = {"bicycle": ("bicycle", "east"), "celebrate": ("celebrate", "a030"), "chest": ("chest", "south"),
         "dive_header": ("header_dive", "east"), "fall": ("fall", "east"), "finesse": ("shot", "a060"), "header": ("header", "south"),
         "idle": ("idle_anim", "south"), "jockey": ("jockey", "south"), "shield": ("shield", "a060"), "shot": ("shot", "a030"),
         "slide": ("slide", "east"), "stop": ("stop", "a030"), "tackle": ("tackle", "a060"), "throwin": ("throwin", "south"),
         "tired": ("tired", "a030"), "toe_poke": ("tackle", "east"), "turn": ("turn", "east"), "volley": ("volley", "east"),
         "walk": ("walk", "a030"),
         # round 2 (side-on)
         "cross": ("cross", "east"), "long_pass": ("pass_long", "east"), "pass": ("pass", "east"), "pass_standing": ("pass", "east"),
         "skill_cut": ("skill_cut", "east"), "skill_dragback": ("skill_dragback", "east"), "skill_stepover": ("skill_stepover", "east"),
         "skill_feint": ("skill_feint", "east"), "skill_flipflap": ("skill_flipflap", "east"),
         "run": ("run", "east"), "sprint": ("sprint", "east"), "jog": ("jog", "east"), "dribble": ("dribble", "east"),
         "dribble_speed": ("dribble", "east"), "burst": ("burst", "east"), "backpedal": ("backpedal", "east")}
K_MAP = {"gk_backpedal": ("gk_backpedal", "a030"), "gk_catch": ("gk_catch", "south"), "gk_celebrate": ("celebrate", "south"),
         "gk_conceded": ("gk_conceded", "south"), "gk_cradle": ("gk_cradle", "south"), "gk_dive_low": ("gk_getup", "east"),
         "gk_goalkick": ("gk_goalkick", "a060"), "gk_parry": ("gk_parry", "south"), "gk_punch1": ("gk_punch", "a060"),
         "gk_punch": ("gk_punch", "a030"), "gk_punt": ("gk_punt", "a060"), "gk_ready": ("gk_ready", "south"),
         "gk_roll": ("gk_roll", "a060"), "gk_scoop": ("gk_scoop", "a030"), "gk_shout": ("gk_shout", "south"),
         "gk_shuffle": ("walk", "south"), "gk_spread": ("gk_smother", "south"), "gk_throw": ("gk_throw", "a060"),
         "gk_tip": ("gk_dive_high", "east"),
         # round 2: drawn from the keeper's front-left ready pose, mirrored here to face front-right
         "gk_high": ("gk_high", "a030"), "gk_set": ("gk_set", "a030"), "gk_dive_catch": ("gk_dive_low", "a030"),
         "gk_tip_over": ("gk_tip", "a030")}   # v0.11.4: its own action (it was mixed in with the high catches)
# v0.11.3 keeper saves: the round 1 "parry" takes are a standing parry (not a dive), and the round 1 "low dive" takes start
# lying down and get up, so they are the get-up; low dives use the tip dives until round 4 brings real low dives.
# The game draws every dive front-on as if it goes to screen-left (his right) and mirrors it for the other side, so a
# take drawn diving to screen-right is flagged flipped on its front-on (south) frames.
DIVE_BASES = {"gk_dive_high", "gk_dive_low", "gk_getup"}
SKIP = {"round1 gk_dive_low_10",      # lies on a painted strip of grass
        "round1 gk_backpedal_38"}     # a ball is painted against his head (owner: no takes with balls)
# round 4 (front-on keeper takes that dive to screen-left, his right, after a big step off the right foot; take ids are
# "NN_sK"): the picks file maps an action to its Best takes
R4_MAP = {"gk_high_dive": ("gk_dive_high", "south"), "gk_parry": ("gk_dive_high", "south"),   # a diving two-hand parry
          "gk_low_dive": ("gk_dive_low", "south"), "gk_dive_catch": ("gk_dive_low", "south"), "gk_collapse": ("gk_dive_low", "south"),
          "gk_smother": ("gk_smother", "south"), "gk_tip_over": ("gk_tip", "south"), "skill_dragback": ("skill_dragback", "east")}
R4_REPLACES = {"gk_dive_high", "gk_dive_low"}   # dives with the step replace the older dives that start in the air
# round 5 (v0.11.4): the punch, the one-hand dives (high) and the one-hand reflex stop (low), and the get-ups
R5_MAP = {"gk_punch": ("gk_punch", "a330"), "gk_one_hand_dive": ("gk_dive_one_high", "south"),
          "gk_one_hand_save": ("gk_dive_one_low", "south"), "gk_getup": ("gk_getup", "south")}
R5_REPLACES = {"gk_punch", "gk_getup"}
R5_KEEP = {("gk_getup", "01_s0"): 12, ("gk_getup", "04_s0"): 13}   # the last frames are the same set stance
# the flat get-up's first frames were drawn lower than his standing feet (source px to raise them by)
R5_RAISE = {("gk_getup", "01_s0"): [18, 8, 6, 2]}
R2_MIRROR = {"gk_high", "gk_set", "gk_dive_catch", "gk_tip_over"}
# stand-ins until the owner picks a Best (round 2 take 00)
STAND_IN = {"P": ["run", "sprint", "dribble"], "K": []}
LOOPS = {"run", "sprint", "jog", "dribble", "walk", "jockey", "shield", "tired", "idle_anim", "gk_ready", "backpedal", "gk_backpedal"}
EXACT = ("idle", "shot", "throwin", "pass", "gk_ready", "gk_catch", "walk", "run", "sprint", "dribble")   # names the game looks up as they are
# contact frame as a fraction of the take (None = the widest frame after the first quarter: a kick at full stretch)
EV = {"shot": None, "pass": None, "pass_long": None, "cross": None, "volley": None, "gk_goalkick": None, "gk_punt": None,
      "header": 0.5, "tackle": 0.45, "throwin": 0.55, "gk_throw": 0.55, "gk_dive_low": 0.35, "gk_dive_high": 0.35, "gk_catch": 0.4,
      "gk_high": 0.45, "gk_tip": 0.5, "bicycle": 0.15, "gk_scoop": 0.4, "chest": 0.4, "fall": 0.3, "gk_punch": 0.45, "slide": 0.42, "header_dive": 0.12, "gk_roll": 0.1}

def hsv(c): h, s, v = colorsys.rgb_to_hsv(c[0] / 255, c[1] / 255, c[2] / 255); return h * 360, s, v

def shrink(im, k):
    im = im.convert("RGBA"); W, H = im.size
    sm = im.convert("RGBa").resize((max(1, round(W * k)), max(1, round(H * k))), Image.BOX).convert("RGBA")
    px = sm.load()
    for y in range(sm.height):
        for x in range(sm.width):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255) if a >= 128 else (0, 0, 0, 0)
    return sm

def degrass(im):
    """grass PixelLab painted under a slide or a fall (green; the outfield kit has none)"""
    im = im.copy(); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if a and g > r + 18 and g > b + 10: px[x, y] = (0, 0, 0, 0)
    return im

def shade(v, cuts): return sum(v >= c for c in cuts)

def key_kit(im, keeper):
    """kit pixels -> the sprite material's key colours (R region code, G shade, B 1); everything else keeps its colour with
    B never 1. Upright frames settle white shorts vs white socks (and the keeper's green shirt vs socks) by height."""
    im = im.copy(); px = im.load(); bb = im.getbbox()
    if not bb: return im
    l, top, r, bot = bb; upright = (bot - top) > 1.15 * (r - l)
    for y in range(im.height):
        for x in range(im.width):
            c = px[x, y]
            if c[3] == 0: continue
            h, s, v = hsv(c); f = (y - top) / max(1, bot - top) if upright else 0.3
            reg = None; i = 0
            if not keeper:
                if (h >= 328 or h <= 6) and s > 0.33 and v < 0.66 and f < 0.93:
                    reg = "shirt" if f < 0.72 else "socks"; i = shade(v, (0.33, 0.41, 0.47))
                elif 192 <= h <= 232 and s > 0.12 and v > 0.45 and f < 0.62:
                    reg = "trim"; i = shade(v, (0.56, 0.66, 0.76))
                elif s < 0.16 and v > 0.44 and 0.17 < f < 0.93:
                    reg = "socks" if f >= 0.72 else "shorts"; i = shade(v, (0.6, 0.72, 0.85))
            else:
                if 95 <= h <= 175 and s > 0.25 and v > 0.18 and f < 0.95:
                    reg = "socks" if f >= 0.72 else "shirt"; i = shade(v, (0.32, 0.45, 0.58))
                elif upright and 0.47 <= f < 0.72 and v < 0.3 and s < 0.3:
                    reg = "shorts"; i = shade(v, (0.08, 0.15, 0.22))
            if reg: px[x, y] = (REGION_CODE[reg], SHADES[i], 1, 255)
            elif c[2] == 1: px[x, y] = (c[0], c[1], 2, 255)
    return im

def to_cells(frames, xfrac, recentre):
    """frames (already shrunk) -> 96 px cells: the take's lowest foot row on the pivot row, the canvas's start x (or the
    body's centroid for wide lying-down takes) on the cell's centre"""
    ground = max((im.getbbox() or (0, 0, 0, 0))[3] for im in frames) - 1
    out = []
    for im in frames:
        W, H = im.size
        if recentre:
            bb = im.getbbox(); cx = (bb[0] + bb[2]) // 2 if bb else W // 2
        else: cx = int(round(W * xfrac))
        c = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
        top = (im.getbbox() or (0, 0, 0, 0))[1]
        c.paste(im, (CELL // 2 - cx, max(PIVOT_Y - ground, 1 - top)))   # v0.11.4: a leap's raised hand stays inside the cell
        out.append(c)
    return out

def getup_cells(frames):
    """a get-up: the standing feet (last frame) on the pivot row; the lying body's centre slides to the standing one's over
    the first six frames, so it starts where the dive's centred lying frames end"""
    bbs = [im.getbbox() for im in frames]
    mid = lambda b: (b[0] + b[2]) / 2
    ground = bbs[-1][3] - 1; a, b = mid(bbs[0]), mid(bbs[-1]); out = []
    for i, im in enumerate(frames):
        c = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
        c.paste(im, (int(round(CELL / 2 - (a + (b - a) * min(1, i / 6)))), PIVOT_Y - ground)); out.append(c)
    return out

def contact(base, frames):
    n = len(frames)
    if base in EV and EV[base] is not None: return int(round(EV[base] * (n - 1)))
    if base in EV:
        ws = [(im.getbbox()[2] - im.getbbox()[0]) if im.getbbox() else 0 for im in frames]
        return max(range(n // 4, n), key=lambda i: ws[i])
    return -1

def take_frames(src, action, n):
    d = os.path.join(src, action, n)
    fs = sorted(glob.glob(os.path.join(d, "f*.png")))
    meta = json.load(open(os.path.join(d, "meta.json")))
    return [Image.open(f).convert("RGBA") for f in fs], meta

def write_hands(bid, atlas, frames):
    """v0.11.3: <bid>_hands.json, where a held ball sits in a dive, smother or get-up frame (cell pixels, the cell as stored; the
    game mirrors it with the frame). The dives are stored diving to the left, so the gloves are the left end of the
    silhouette: the ball's centre half a ball in from it, at the height of the leading columns. Without these the game
    draws a held ball at standing chest height, a metre above a keeper lying on the grass."""
    hands, seen = {}, {}
    for key, (cx, cy, fl) in frames.items():
        pose = key.split("/")[1]
        if not pose.startswith(("gk_dive_", "gk_smother_", "gk_getup_", "gk_catch", "gk_cradle", "gk_hold_ball", "gk_roll_")): continue
        if (cx, cy, fl) not in seen:
            a = atlas.crop((cx * CELL, cy * CELL, cx * CELL + CELL, cy * CELL + CELL)).split()[3].load()
            rows = [y for y in range(CELL) if any(a[x, y] > 0 for x in range(CELL))]
            if not rows: continue
            top = range(rows[0], rows[0] + max(4, int((rows[-1] - rows[0]) * 0.65)) + 1)   # the upper body (not the stepping foot)
            cols = [x for x in range(CELL) if any(a[x, y] > 0 for y in top)]
            if pose.startswith(("gk_getup_", "gk_roll_")):   # v0.11.4: between the two gloves (light grey), else the old rule below
                cell = atlas.crop((cx * CELL, cy * CELL, cx * CELL + CELL, cy * CELL + CELL)); q = cell.load(); g = []
                for y in range(CELL):
                    for x in range(CELL):
                        if q[x, y][3] and q[x, y][2] != 1:
                            _, gs, gv = hsv(q[x, y])
                            if gs < 0.14 and gv > 0.5: g.append((x, y))
                if len(g) >= 6:
                    gx = sum(v[0] for v in g) / len(g)
                    seen[(cx, cy, fl)] = [round(CELL - gx if fl else gx, 1), round(sum(v[1] for v in g) / len(g), 1)]
                    hands[key] = seen[(cx, cy, fl)]; continue
            if pose.startswith(("gk_catch", "gk_cradle", "gk_hold_ball")):   # hugged at the chest (the crouched gather too): centre of the body, a third down
                xs = [x for x in range(CELL) for y in top if a[x, y] > 0]
                seen[(cx, cy, fl)] = [round(sum(xs) / len(xs), 1), round(rows[0] + 0.36 * (rows[-1] - rows[0]), 1)]
                hands[key] = seen[(cx, cy, fl)]; continue
            if fl:   # stored facing the other way: the gloves are the right end of the stored cell. The game mirrors a dive's
                # anchor by the dive's side, not by the frame's flip (PFMatch.cpp HeldBall), so it is stored mirrored here
                x0 = cols[-1]; ys = [y for x in range(max(0, x0 - 5), x0 + 1) for y in top if a[x, y] > 0]; ax = CELL - (x0 - 5.0)
            else:
                x0 = cols[0]; ys = [y for x in range(x0, min(x0 + 6, CELL)) for y in top if a[x, y] > 0]; ax = x0 + 5.0
            seen[(cx, cy, fl)] = [round(ax, 1), round(sum(ys) / len(ys), 1)]
        hands[key] = seen[(cx, cy, fl)]
    json.dump(hands, open(os.path.join(OUTD, bid + "_hands.json"), "w"))
    print(bid, "hand anchors", len(hands))

def build(who):
    keeper = who == "K"; bid = "PK1" if keeper else "P01"
    MAP = K_MAP if keeper else P_MAP
    picks = []
    for rnd, src in (("round1", R1), ("round2", R2), ("round3", R3)):
        f = os.path.join(PICKS, rnd + ".json")
        if not os.path.exists(f): continue
        for k, v in json.load(open(f)).items():
            if v != "best": continue
            a, n = k.rsplit("_", 1)
            if a in MAP and (a.startswith("gk_") == keeper or (keeper and a in ("gk_celebrate",))): picks.append((src, a, n, rnd))
    f4 = os.path.join(PICKS, "round4.json")
    if os.path.exists(f4):
        p4 = [(R4, a, n, "round4") for a, ns in json.load(open(f4)).items() if a in R4_MAP and a.startswith("gk_") == keeper for n in ns]
        drop = {R4_MAP[a][0] for _, a, _, _ in p4} & R4_REPLACES
        picks = [p for p in picks if MAP[p[1]][0] not in drop] + p4
    f5 = os.path.join(PICKS, "round5.json")
    if os.path.exists(f5):
        p5 = [(R5, a, n, "round5") for a, ns in json.load(open(f5)).items() if a in R5_MAP and a.startswith("gk_") == keeper for n in ns]
        drop = {R5_MAP[a][0] for _, a, _, _ in p5} & R5_REPLACES
        picks = [p for p in picks if (R4_MAP if p[0] == R4 else MAP)[p[1]][0] not in drop] + p5
    for a in STAND_IN[who]:
        if not any(p[1] == a for p in picks): picks.append((R2, a, "00", "stand-in"))
    cells, frames, anims, used = [], {}, {}, {}
    def put(im): cells.append(im); return len(cells) - 1
    def register(name, idxs, facing):
        """frames name_fNN under all 12 directions (mirrored on the other side from where the take faces)"""
        for d in DIRS:
            flip = (facing in RIGHT and d in LEFT) or (facing in LEFT and d in RIGHT)
            if name.rsplit("_", 1)[0] in DIVE_BASES and d == "south": flip = facing in RIGHT
            for i, ci in enumerate(idxs): frames[f"{d}/{name}_f{i:02d}"] = [ci % COLS, ci // COLS, 1 if flip else 0]
    # idle: one still per direction
    if not keeper:
        st = {"south": "01_front", "a030": "02_front_right", "a060": "02_front_right", "east": "03_right", "a120": "04_back_right",
              "a150": "04_back_right", "north": "05_back", "a210": "06_back_left", "a240": "06_back_left", "west": "07_left",
              "a300": "08_front_left", "a330": "08_front_left"}
        done = {}
        for d, nm in st.items():
            if nm not in done:
                im = shrink(Image.open(os.path.join(ST, f"stance_{nm}.png")), STANCE_K)
                done[nm] = put(key_kit(to_cells([im], 0.5, False)[0], False))
            frames[f"{d}/idle"] = [done[nm] % COLS, done[nm] // COLS, 0]; frames[f"{d}/idle_f00"] = frames[f"{d}/idle"]
        anims["idle"] = {"n": 1, "dt": 0.5, "loop": True, "ev": -1}
    counters = {}
    for src, a, n, rnd in sorted(picks):
        base, facing = R4_MAP[a] if src == R4 else R5_MAP[a] if src == R5 else MAP[a]
        if f"{rnd} {a}_{n}" in SKIP: continue
        fr, meta = take_frames(src, a, n)
        fr = fr[:R5_KEEP.get((a, n), len(fr))] if src == R5 else fr
        for i, up in enumerate(R5_RAISE.get((a, n), []) if src == R5 else []):
            c = Image.new("RGBA", fr[i].size, (0, 0, 0, 0)); c.paste(fr[i], (0, -up)); fr[i] = c
        for im in fr: strip_ball(im)   # no painted balls in the game (the game draws its own)
        if a in R2_MIRROR and src not in (R4, R5): fr = [im.transpose(Image.FLIP_LEFT_RIGHT) for im in fr]
        loop = bool(meta.get("loop")) or base in LOOPS
        if loop and len(fr) > 2 and src == R1: fr = fr[:-1]
        if not keeper: fr = [degrass(im) for im in fr]
        sm = [shrink(im, K) for im in fr]
        wide = any((im.getbbox() or (0, 0, 1, 1))[2] - (im.getbbox() or (0, 0, 1, 1))[0] > (im.getbbox() or (0, 0, 1, 1))[3] - (im.getbbox() or (0, 0, 1, 1))[1] for im in sm)
        xf = 0.5 if src in (R2, R3, R4, R5) else {"slide": .4, "fall": .4, "cross": .45, "shot": .45, "finesse": .45, "volley": .5}.get(a, .5)
        cl = [key_kit(im, keeper) for im in (getup_cells(sm) if base == "gk_getup" else
              to_cells(sm, xf, wide and base in ("fall", "slide", "header_dive", "bicycle", "gk_dive_low", "gk_dive_high", "gk_dive_one_high", "gk_dive_one_low")))]
        idxs = [put(im) for im in cl]
        k = counters.get(base, 0); counters[base] = k + 1
        name = f"{base}_{k:02d}"
        ev = contact(base, cl)
        register(name, idxs, facing)
        anims[name] = {"n": len(idxs), "dt": float(meta.get("dt", 0.08)), "loop": loop, "ev": ev, "ev_dir": {d: ev for d in DIRS}}
        used[name] = f"{rnd} {a}_{n}"
    def alias(dst, src):
        anims[dst] = dict(anims[src])
        for key in [k for k in frames if k.split("/")[1].startswith(src + "_f")]:
            d, nm = key.split("/"); frames[f"{d}/{dst}_f{nm[len(src) + 2:]}"] = frames[key]
    # the names the game looks up exactly: the first take of the action stands as it
    for base in EXACT:
        if base in anims: continue
        first = sorted(k for k in anims if k.rsplit("_", 1)[0] == base)
        if first: alias(base, first[0])
    if keeper and not any(k.startswith("gk_dive_low_") for k in anims):   # low dives: the full-length tip dives for now
        for k in sorted(k for k in list(anims) if k.startswith("gk_dive_high_") and anims[k]["n"] >= 12):
            alias("gk_dive_low_" + k.rsplit("_", 1)[1], k); used["gk_dive_low_" + k.rsplit("_", 1)[1]] = used[k] + " (alias)"
    if keeper and "walk" in anims:   # the keeper's shuffle is all his footwork for now
        for nm in ("run", "sprint", "dribble"):
            if nm not in anims: alias(nm, "walk")
    if keeper and "idle" not in anims and "gk_ready" in anims:
        for d in DIRS: frames[f"{d}/idle"] = frames[f"{d}/gk_ready_f00"]
        # v0.11.4: holding the ball he stands hugging it (the catch's last frame). It was the cradle take's first frame, a
        # crouched gather: a keeper who had got up with the ball was drawn back down on the grass until he threw it
        last = f"gk_catch_00_f{anims['gk_catch_00']['n'] - 1:02d}"
        frames.update({f"{d}/gk_hold_ball": frames[f"{d}/{last}"] for d in DIRS})
    rows = (len(cells) + COLS - 1) // COLS
    atlas = Image.new("RGBA", (COLS * CELL, rows * CELL), (0, 0, 0, 0))
    for i, im in enumerate(cells): atlas.paste(im, ((i % COLS) * CELL, (i // COLS) * CELL))
    atlas.save(os.path.join(OUTD, bid + ".png"), optimize=True)
    meta = {"id": bid, "kind": "keeper" if keeper else "outfield", "cell": CELL, "pivot": [48, PIVOT_Y], "size": list(atlas.size),
            "kit_keyed": True, "atlas": f"GameData/Sprites/{bid}.png", "base_body": True, "frames": frames, "anims": anims, "dirs": 12,
            "sources": used}
    json.dump(meta, open(os.path.join(OUTD, bid + ".json"), "w"))
    if keeper: write_hands(bid, atlas, frames)
    print(bid, "cells", len(cells), "atlas", atlas.size, "anims", len(anims))
    for k in sorted(used): print("  ", k, "<-", used[k])
    return atlas

if __name__ == "__main__":
    for w in ("P", "K"): build(w)
