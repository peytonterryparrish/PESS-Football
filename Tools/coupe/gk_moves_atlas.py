"""v0.17 -pfgkmoves candidates: the keeper sets with the seven moves that had no drawing added (Tools/wc98/gk_moves.py draws
them: a low catch standing, beaten with the ball in the net, a ground ball gathered, the kick from the hands, the roll out,
the dive at a forward's feet, the throw).

  python -I Tools/coupe/gk_moves_atlas.py [role ...]     (default: keeper keeper_back and their -pfgkhold a / c sets)
  then: python -I Tools/coupe/kits2.py build <role>_moves2 ...   (its kit maps: _uv, _parts)

For each role (front sets get the drawings seen from the front, the *_back sets those from behind):
  GameData/Sprites/W98A/<role>_moves2.png     the role's atlas, every pixel where it was, the new drawings packed into rows
                                              below it (the atlas grows to the next 512 rows: the approved frames are untouched)
  GameData/Sprites/W98A/<role>_moves2.json    the role's frames and takes, plus, for each move and each candidate drawn
        gkm_<move>_NN   14 frames, 0.06 s, single facing (stored "south" in front sets, "north" in back sets, like every
                        approved keeper take): NN = 2 x candidate (a 00, b 02, c 04) as drawn, +1 its mirror image.
                        "ev": the frame the ball is caught / leaves him; "gkm": the candidate, its drop frame (the punt's hands
                        let go), whether the drawing's own travel was taken out (the dive at the feet: the game moves him)
  GameData/Sprites/W98A/<role>_moves2_hands.json   the ball's centre in each new frame (texels from the feet), with the
                                              role's own anchors: PFMatch HeldBall draws the game's ball there while he holds it
  GameData/Sprites/W98A/<role>_moves2_head.png     the head mask (the role's, plus the new drawings' heads: kit_parts.head_of)
Which candidate the game plays is a pick list (GameData/Sprites/W98A/picks.json "keeper_moves"), never this atlas.
Drawings are scaled and cropped as Tools/coupe/build_anims.py does (load_png) and placed from the feet the same way (the
anchor is the hips' middle over the lower foot of the first skeleton frame). Any drawn ball is cut out first: every
alpha island smaller than a sixth of the man (PixelLab drew a ball in a few frames despite the prompt; the game draws its own)."""
import os, sys, json, tempfile
import numpy as np
from PIL import Image
from scipy.ndimage import label
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import build_anims as ba, kit_parts as kp

W = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")   # PF_W98A: a working copy, while the game is being packaged
TAKES = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_moves")
MOVES = ["gk_catch", "gk_conceded", "gk_pickup", "gk_punt", "gk_roll", "gk_smother", "gk_throw"]
VARIANTS = "abc"
ROLES = ["keeper", "keeper_back", "keeper_gkhold_a", "keeper_gkhold_c", "keeper_back_gkhold_a", "keeper_back_gkhold_c"]
IN_PLACE_TRAVEL = {"gk_smother"}   # the drawing's own travel is taken out: the game carries him (MovePlayers' dive travel)
TMP = tempfile.mkdtemp(prefix="gkm_")


def clean(path):
    """the frame with every alpha island under a sixth of the biggest cut out (a drawn ball); a temp copy's path"""
    im = Image.open(path).convert("RGBA"); a = np.array(im)
    lab, n = label(a[..., 3] > 8, structure=np.ones((3, 3), bool))
    if n > 1:
        sizes = np.bincount(lab.ravel()); sizes[0] = 0
        keep = sizes >= sizes.max() / 6.0
        a[~keep[lab]] = 0
    out = os.path.join(TMP, "%08x.png" % (abs(hash(path)) & 0xffffffff))
    Image.fromarray(a, "RGBA").save(out)
    return out, int(n - 1 - (sizes >= sizes.max() / 6.0).sum() + 1) if n > 1 else 0


def kpd(frame):
    return {p["label"]: (p["x"] * 256, p["y"] * 256) for p in frame}


def anchor(kf):
    f = kpd(kf)
    return (f["LEFT HIP"][0] + f["RIGHT HIP"][0]) / 2, max(f["LEFT LEG"][1], f["RIGHT LEG"][1])


GATHER = {"gk_catch", "gk_pickup"}   # the ball waits where his hands meet it (frame ev) until they get there


def ball_at(kps, i, hand, drop, ev, move=""):
    """the ball's centre in frame i (canvas px), or None once it has left him. A catch or a gather: the game gives him the
    ball as it reaches him, so before the frame his gloves meet it (ev) it stays at that meeting point (on the grass for
    a gather, at his shins for a low catch) instead of jumping up into his still-empty hands"""
    q = kpd(kps[i])
    both = lambda f: ((f["LEFT ARM"][0] + f["RIGHT ARM"][0]) / 2, (f["LEFT ARM"][1] + f["RIGHT ARM"][1]) / 2 - 3)
    if hand is None: return None
    if hand == "both" and move in GATHER and 0 <= i < ev < len(kps): return both(kpd(kps[ev]))
    if hand == "both": return both(q)
    if hand == "right": return None if ev >= 0 and i > ev else (q["RIGHT ARM"][0], q["RIGHT ARM"][1] - 2)
    if hand == "punt":
        if ev >= 0 and i > ev: return None
        if drop < 0 or i <= drop: return both(q)
        d = both(kpd(kps[drop])); foot = kpd(kps[ev])["RIGHT LEG"]; t = (i - drop) / max(1, ev - drop)
        return d[0] + (foot[0] - d[0]) * t, d[1] + (foot[1] - 4 - d[1]) * t
    return both(q)


def load_take(move, v, view):
    d = os.path.join(TAKES, "%s_%s" % (move, v), view)
    if not os.path.exists(os.path.join(d, "meta.json")): return None
    meta = json.load(open(os.path.join(d, "meta.json"))); kps = json.load(open(os.path.join(d, "kps.json")))
    fr, cut = [], 0
    for k in range(meta["frames"]):
        p, c = clean(os.path.join(d, "f%02d.png" % k)); cut += c
        fr.append(ba.load_png(p))
    return dict(meta=meta, kps=kps, frames=fr, cut=cut, anchor=anchor(kps[0]))


def build(role, takes):
    view = "back" if "back" in role else "front"
    face = "north" if view == "back" else "south"
    js = json.load(open(os.path.join(W, role + ".json")))
    base = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA"))
    AW = base.shape[1]
    top = max(f[1] + f[4] for f in js["frames"].values()) + 1
    items = [(key, i, r) for key, t in takes.items() if key[2] == view for i, r in enumerate(t["frames"]) if r]
    items.sort(key=lambda t: (-t[2]["h"], -t[2]["w"]))
    x, y, sh = 0, top, 0
    for key, i, r in items:
        if x + r["w"] + 1 > AW: x = 0; y += sh + 1; sh = 0
        r.setdefault("pos", {})[role] = (x, y); x += r["w"] + 1; sh = max(sh, r["h"])
    AH = max(base.shape[0], -(-(y + sh) // 512) * 512)
    atlas = np.zeros((AH, AW, 4), np.uint8); atlas[:base.shape[0]] = base
    new = np.zeros_like(atlas)
    for key, i, r in items:
        ax, ay = r["pos"][role]
        atlas[ay:ay + r["h"], ax:ax + r["w"]] = r["img"]; new[ay:ay + r["h"], ax:ax + r["w"]] = r["img"]
    frames, anims = dict(js["frames"]), dict(js["anims"])
    hp = os.path.join(W, role + "_hands.json")
    hands = json.load(open(hp)) if os.path.exists(hp) else {}
    S = ba.SCALE
    for (move, v, vw), t in sorted(takes.items()):
        if vw != view: continue
        m = t["meta"]; ax0, ay0 = t["anchor"]; short = move[3:]
        for flip in (0, 1):
            name = "gkm_%s_%02d" % (short, 2 * VARIANTS.index(v) + flip)
            for i, r in enumerate(t["frames"]):
                ax = anchor(t["kps"][i])[0] if move in IN_PLACE_TRAVEL else ax0
                ox, oy = r["sx0"] - ax * S, r["sy0"] - ay0 * S
                if flip: ox = -(ox + r["w"])
                k = "%s/%s_f%02d" % (face, name, i)
                px, py = r["pos"][role]
                frames[k] = [px, py, flip, r["w"], r["h"], round(ox, 2), round(oy, 2)]
                b = ball_at(t["kps"], i, m.get("hand"), m.get("drop", -1), m.get("ev", -1), move)
                if b:
                    hx, hy = (b[0] - ax) * S, (b[1] - ay0) * S
                    if move == "gk_pickup" and 0 <= i < m.get("ev", -1): hy = -10.0   # on the grass (its centre a ball's radius up) until he scoops it
                    hands[k] = [round(-hx if flip else hx, 2), round(hy, 2)]
            anims[name] = {"n": len(t["frames"]), "dt": m.get("dt", 0.06), "loop": False, "ev": m.get("ev", -1), "ev_dir": {},
                           "src": "gk_moves_%s_%s%s%s" % (short, v, "_back" if view == "back" else "", "_flip" if flip else ""),
                           "gkm": {"move": move, "variant": v, "drop": m.get("drop", -1), "travel_out": move in IN_PLACE_TRAVEL}}
    out = role + "_moves2"
    J = dict(js, id="W98A/" + out, atlas="GameData/Sprites/W98A/%s.png" % out, size=[AW, AH], frames=frames, anims=anims,
             moves2=dict(view=view, new_rows=[top, y + sh], source="Tools/wc98/gk_moves.py, Tools/coupe/gk_moves_atlas.py"))
    Image.fromarray(atlas, "RGBA").save(os.path.join(W, out + ".png"), optimize=True)
    json.dump(J, open(os.path.join(W, out + ".json"), "w"), separators=(",", ":"))
    json.dump(hands, open(os.path.join(W, out + "_hands.json"), "w"), separators=(",", ":"))
    head = np.zeros(atlas.shape[:2], bool)
    hpth = os.path.join(W, role + "_head.png")
    if os.path.exists(hpth):
        h0 = np.array(Image.open(hpth).convert("L")) > 127
        if h0.shape[1] == AW and h0.shape[0] <= AH: head[:h0.shape[0]] = h0
        else: head[:base.shape[0]] = kp.head_of(base, sorted({(f[0], f[1], f[3], f[4]) for f in js["frames"].values()})) & (base[..., 3] > 0)
    rects = sorted({(r["pos"][role][0], r["pos"][role][1], r["w"], r["h"]) for _, _, r in items})
    nh = kp.head_of(new, rects) & (new[..., 3] > 0)
    head[top:] |= nh[top:]
    Image.fromarray(np.where(head, 255, 0).astype(np.uint8), "L").save(os.path.join(W, out + "_head.png"), optimize=True)
    print(out, "drawings", len(items), "rows", top, "..", y + sh, "atlas", AW, "x", AH, "frames", len(frames), "anchors", len(hands), "new head px", int(nh.sum()), flush=True)


if __name__ == "__main__":
    roles = [a for a in sys.argv[1:] if not a.startswith("-")] or [r for r in ROLES if os.path.exists(os.path.join(W, r + ".json"))]
    views = {"back" if "back" in r else "front" for r in roles}
    takes, cut = {}, 0
    for move in MOVES:
        for v in VARIANTS:
            for view in sorted(views):
                t = load_take(move, v, view)
                if t: takes[move, v, view] = t; cut += t["cut"]
                else: print("missing", move, v, view)
    print(len(takes), "takes loaded;", cut, "small islands (drawn balls) cut out", flush=True)
    for r in roles: build(r, takes)
