"""v0.18 anim-new candidates (off until the owner picks; never on an existing atlas): the new drawings packed onto twins of
the sets the game loads, so every approved frame stays where it is and no existing file is rewritten.

  python -I Tools/coupe/anim18_atlas.py player                 W98A/player_drib18.*   (+ the -pfdribble2 candidates)
  python -I Tools/coupe/anim18_atlas.py keeper [role ...]      W98A/<role>_gk18.*     (+ the -pfgkthrow2 / -pfgkgetball candidates)
  python -I Tools/coupe/anim18_atlas.py maps <twin> ...        its kit and look maps (kits2.py / looks.py on the new drawings)
  then: python -I Tools/coupe/heads.py anchors <twin>; python -I Tools/coupe/heads.py all <twin>  (the head data, heads.py MOVES2)

Each twin is its role's atlas as it is (every pixel where it was) with the new drawings packed into rows below it (the atlas
grows to the next 512 rows), its JSON the role's frames and takes plus the new takes; kit maps (_uv, _parts), look map
(_looks) and head mask (_head) are the role's own where its drawings are and made for the new drawings by the same code
(Tools/coupe/kits2.py, looks.py, kit_parts.py), so the approved region of every map is byte for byte the role's.

player_drib18 (Tools/wc98/dribble2.py draws them): dribble2_<v>, v = a, b, c: 12 frames, 0.08 s, looped, all 8 facings
drawn (right-footed), anchored like every outfield take (build_anims.py / export.py: each facing from the point between
his feet in frame 0) so it plays where today's dribble does.

<role>_gk18 (Tools/wc98/gk_moves18.py draws them), drawn facing south-west (front sets, stored "south") or north-east (back
sets, stored "north") like every keeper take, each with its mirror image (the engine mirrors by side, as the dives):
  gkm_throw2_NN    NN = 2 x candidate (a 00, b 02, c 04) + 1 mirrored; 14 frames, 0.06 s; "ev" the frame he lets go.
                   The ball is in his right glove until then (_hands.json).
  gk_getball_NN    NN = 4 x candidate (a 00, b 04, c 08) + 2 x end (0 high: stretched on his side, 1 low: curled) + 1
                   mirrored; 14 frames, 0.07 s, from lying to standing with the ball held to his chest (_hands.json: the
                   ball between his gloves in every frame). Anchored on the feet of the last (standing) frame, so he
                   stands up where his feet point is; the game lines up the first (lying) frame with how his dive lies.
                   Named gk_getball (not gkm_) for the match-keepers hook (v018_match-keepers.md: the family
                   AnimTakes["gk_getball"], frames like gk_getup's, the game mirrors them by the dive's side).
Any drawn ball is cut out first (alpha islands under a sixth of the man, gk_moves_atlas.clean)."""
import os, sys, json, shutil
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import build_anims as ba, kit_parts as kp, gk_moves_atlas as gma

W = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")   # PF_W98A: a working copy, while the game is being packaged
TK = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france")
FACES = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
VARIANTS = "abc"
KEEPER_ROLES = ["keeper_gkhold_a_gkdive2_moves2", "keeper_gkhold_c_gkdive2_moves2", "keeper_back_gkhold_a_gkdive2_moves2",  # the ship state's sets
                "keeper_back_gkhold_c_gkdive2_moves2"]
ENDS = ["high", "low"]


def feet_anchor(kf):
    """export.py anchor(): the hips' middle across, the lower foot down (canvas px)"""
    f = {p["label"]: (p["x"] * 256, p["y"] * 256) for p in kf}
    return round((f["LEFT HIP"][0] + f["RIGHT HIP"][0]) / 2), round(max(f["LEFT LEG"][1], f["RIGHT LEG"][1]))


def pack(base_js, base, items):
    """shelf-pack items [(key, img dict)] below the role's drawings; the grown atlas and the new pixels alone"""
    AW = base.shape[1]
    top = max(f[1] + f[4] for f in base_js["frames"].values()) + 1
    items.sort(key=lambda t: (-t[1]["h"], -t[1]["w"]))
    x, y, sh = 0, top, 0
    for key, r in items:
        if x + r["w"] + 1 > AW: x = 0; y += sh + 1; sh = 0
        r["pos"] = (x, y); x += r["w"] + 1; sh = max(sh, r["h"])
    AH = max(base.shape[0], -(-(y + sh) // 512) * 512)
    atlas = np.zeros((AH, AW, 4), np.uint8); atlas[:base.shape[0]] = base
    new = np.zeros_like(atlas)
    for key, r in items:
        ax, ay = r["pos"]; atlas[ay:ay + r["h"], ax:ax + r["w"]] = r["img"]; new[ay:ay + r["h"], ax:ax + r["w"]] = r["img"]
    return atlas, new, top, y + sh


def write_twin(role, out, js, atlas, new, items, frames, anims, extra, hands=None):
    J = dict(js, id="W98A/" + out, atlas="GameData/Sprites/W98A/%s.png" % out, size=[atlas.shape[1], atlas.shape[0]], frames=frames, anims=anims, anim18=extra)
    Image.fromarray(atlas, "RGBA").save(os.path.join(W, out + ".png"), optimize=True)
    json.dump(J, open(os.path.join(W, out + ".json"), "w"), separators=(",", ":"))
    if hands is not None: json.dump(hands, open(os.path.join(W, out + "_hands.json"), "w"), separators=(",", ":"))
    # head mask: the role's, plus the new drawings' heads (kit_parts.head_of, as build_anims / gk_moves_atlas)
    head = np.zeros(atlas.shape[:2], bool)
    hp = os.path.join(W, role + "_head.png")
    base_h = int(extra["new_rows"][0])
    if os.path.exists(hp):
        h0 = np.array(Image.open(hp).convert("L")) > 127
        if h0.shape[1] == atlas.shape[1] and h0.shape[0] <= atlas.shape[0]: head[:h0.shape[0]] = h0
    rects = sorted({(r["pos"][0], r["pos"][1], r["w"], r["h"]) for _, r in items})
    nh = kp.head_of(new, rects) & (new[..., 3] > 0)
    head[base_h:] |= nh[base_h:]
    Image.fromarray(np.where(head, 255, 0).astype(np.uint8), "L").save(os.path.join(W, out + "_head.png"), optimize=True)
    print(out, "drawings", len(items), "rows", extra["new_rows"], "atlas", atlas.shape[1], "x", atlas.shape[0], "frames", len(frames),
          "anims", len(anims), "new head px", int(nh.sum()), flush=True)


# ------------------------------------------------------------------------------------------------ the dribble
def player():
    role, out = "player", "player_drib18"
    js = json.load(open(os.path.join(W, role + ".json")))
    base = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA"))
    takes, items = {}, []
    for v in VARIANTS:
        for f in FACES:
            d = os.path.join(TK, "dribble2", v, f)
            if not os.path.exists(os.path.join(d, "meta.json")): print("missing", v, f); continue
            kps = json.load(open(os.path.join(d, "kps.json"))); m = json.load(open(os.path.join(d, "meta.json")))
            fr = [ba.load_png(os.path.join(d, "f%02d.png" % k)) for k in range(m["frames"])]
            takes[v, f] = dict(meta=m, kps=kps, frames=fr, anchor=feet_anchor(kps[0]))
            items += [((v, f, i), r) for i, r in enumerate(fr) if r]
    atlas, new, top, bot = pack(js, base, items)
    frames, anims = dict(js["frames"]), dict(js["anims"])
    S = ba.SCALE
    for v in VARIANTS:
        fs = [f for f in FACES if (v, f) in takes]
        if not fs: continue
        name = "dribble2_" + v; n = []
        for f in fs:
            t = takes[v, f]; ax, ay = t["anchor"]
            for i, r in enumerate(t["frames"]):
                if not r: continue
                frames["%s/%s_f%02d" % (f, name, i)] = [r["pos"][0], r["pos"][1], 0, r["w"], r["h"], round(r["sx0"] - ax * S, 2), round(r["sy0"] - ay * S, 2)]
            n.append(len(t["frames"]))
        anims[name] = {"n": min(n), "dt": 0.08, "loop": True, "ev": -1, "ev_dir": {}, "src": "dribble2_" + v, "dirs_ok": fs}
    write_twin(role, out, js, atlas, new, items, frames, anims, dict(new_rows=[top, bot], source="Tools/wc98/dribble2.py, Tools/coupe/anim18_atlas.py"))


# ------------------------------------------------------------------------------------------------ the keeper
def load_keeper_take(move, v, end, view):
    d = os.path.join(TK, "gk_moves18", "%s_%s%s" % (move, v, "_" + end if end else ""), view)
    if not os.path.exists(os.path.join(d, "meta.json")): return None
    meta = json.load(open(os.path.join(d, "meta.json"))); kps = json.load(open(os.path.join(d, "kps.json")))
    fr, cut = [], 0
    for k in range(meta["frames"]):
        p, c = gma.clean(os.path.join(d, "f%02d.png" % k)); cut += c; fr.append(ba.load_png(p))
    an = gma.anchor(kps[-1] if move == "gk_getball" else kps[0])
    return dict(meta=meta, kps=kps, frames=fr, cut=cut, anchor=an)


def keeper(roles):
    views = {"back" if "back" in r else "front" for r in roles}
    takes = {}
    for view in views:
        for v in VARIANTS:
            for move, ends in (("gk_throw2", [None]), ("gk_getball", ENDS)):
                for e in ends:
                    t = load_keeper_take(move, v, e, view)
                    if t: takes[move, v, e, view] = t
                    else: print("missing", move, v, e, view)
    print(len(takes), "takes;", sum(t["cut"] for t in takes.values()), "drawn-ball islands cut", flush=True)
    for role in roles:
        if not os.path.exists(os.path.join(W, role + ".json")): print("no", role); continue
        view = "back" if "back" in role else "front"; face = "north" if view == "back" else "south"
        js = json.load(open(os.path.join(W, role + ".json")))
        base = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA"))
        items = []
        for key, t in takes.items():
            if key[3] != view: continue
            items += [((key, i), dict(r)) for i, r in enumerate(t["frames"]) if r]
        atlas, new, top, bot = pack(js, base, items)
        pos = {k: r["pos"] for k, r in items}
        frames, anims = dict(js["frames"]), dict(js["anims"])
        hp = os.path.join(W, role + "_hands.json")
        hands = json.load(open(hp)) if os.path.exists(hp) else {}
        S = ba.SCALE
        for key, t in sorted(takes.items(), key=lambda kv: str(kv[0])):
            move, v, e, vw = key
            if vw != view: continue
            m = t["meta"]; ax, ay = t["anchor"]; short = move[3:]; ci = VARIANTS.index(v)
            for flip in (0, 1):
                nn = 2 * ci + flip if move == "gk_throw2" else 4 * ci + 2 * ENDS.index(e) + flip
                name = ("gkm_%s_%02d" if move == "gk_throw2" else "gk_%s_%02d") % (short, nn)
                for i, r in enumerate(t["frames"]):
                    if not r: continue
                    ox, oy = r["sx0"] - ax * S, r["sy0"] - ay * S
                    if flip: ox = -(ox + r["w"])
                    k = "%s/%s_f%02d" % (face, name, i)
                    px, py = pos[(key, i)]
                    frames[k] = [px, py, flip, r["w"], r["h"], round(ox, 2), round(oy, 2)]
                    b = gma.ball_at(t["kps"], i, m.get("hand"), m.get("drop", -1), m.get("ev", -1), move)
                    if b:
                        hx, hy = (b[0] - ax) * S, (b[1] - ay) * S
                        hands[k] = [round(-hx if flip else hx, 2), round(hy, 2)]
                anims[name] = {"n": len(t["frames"]), "dt": m.get("dt", 0.06), "loop": False, "ev": m.get("ev", -1), "ev_dir": {},
                               "src": "gk_moves18_%s_%s%s%s%s" % (short, v, "_" + e if e else "", "_back" if view == "back" else "", "_flip" if flip else ""),
                               "gkm": {"move": move, "variant": v, "end": e, "drop": m.get("drop", -1), "travel_out": False}}
        write_twin(role, role + "_gk18", js, atlas, new, items, frames, anims,
                   dict(view=view, new_rows=[top, bot], source="Tools/wc98/gk_moves18.py, Tools/coupe/anim18_atlas.py"), hands)


# ------------------------------------------------------------------------------------------------ kit and look maps
def maps(twins):
    """the twin's _uv / _parts / _looks: rows above its new drawings are its role's maps as they are; the new rows are made
    by kits2.py build_uv and looks.py build_roles run on a cut of the twin (its new rows alone, as a set of its own named
    <twin>_cut, removed after), so the machine never holds the whole atlas's classes for them"""
    import kits2 as K2, looks as LK
    for twin in twins:
        js = json.load(open(os.path.join(W, twin + ".json")))
        role = twin.rsplit("_", 1)[0]
        top = int(js["anim18"]["new_rows"][0])
        old = set(json.load(open(os.path.join(W, role + ".json")))["frames"])
        a = np.array(Image.open(os.path.join(W, twin + ".png")).convert("RGBA")); H, AW = a.shape[:2]
        cut = twin + "_cut"; c = a[top:]
        fr = {k: [v[0], v[1] - top] + list(v[2:]) for k, v in js["frames"].items() if k not in old}
        made = [cut + ".png", cut + ".json", cut + "_head.png", cut + "_uv.png", cut + "_parts.png", cut + "_looks.png"]
        try:
            Image.fromarray(c, "RGBA").save(os.path.join(W, cut + ".png"))
            json.dump(dict(js, frames=fr, size=[AW, H - top]), open(os.path.join(W, cut + ".json"), "w"), separators=(",", ":"))
            hd = np.array(Image.open(os.path.join(W, twin + "_head.png")))
            Image.fromarray(hd[top:], "L").save(os.path.join(W, cut + "_head.png"))
            if K2.is_player(twin):
                # the outfield part map (kit_parts.py) the UV pass reads, for the new drawings
                nr = sorted({(v[0], v[1], v[3], v[4]) for v in fr.values()})
                pm = kp.parts(c, hair=kp.hair_of(c, nr))
                Image.fromarray(pm, "L").save(os.path.join(W, cut + "_parts.png"))
                print(twin, "new parts kit px", int((pm > 0).sum()), flush=True)
            K2.build_uv(cut)
            LK.build_roles([cut])
            for suf in ("_uv", "_parts", "_looks"):
                cp, b = os.path.join(W, cut + suf + ".png"), os.path.join(W, role + suf + ".png")
                if not os.path.exists(cp): continue
                n = np.array(Image.open(cp))
                full = np.zeros((H,) + n.shape[1:], n.dtype); full[top:] = n
                if os.path.exists(b):
                    o = np.array(Image.open(b))
                    if o.ndim != n.ndim or o.shape[1] != AW: print(twin, suf, "role map shape", o.shape, "!=", n.shape)
                    else:
                        k = min(top, o.shape[0]); full[:k] = o[:k]
                else: print(twin, suf, "its role has none: new rows only")
                Image.fromarray(full).save(os.path.join(W, twin + suf + ".png"), optimize=True)
                print(twin + suf + ".png", full.shape, "role's above row", top, "new px", int((n.reshape(n.shape[0], n.shape[1], -1).max(-1) > 0).sum()), flush=True)
        finally:
            for f in made:
                if os.path.exists(os.path.join(W, f)): os.remove(os.path.join(W, f))


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "player": player()
    elif cmd == "keeper": keeper(sys.argv[2:] or KEEPER_ROLES)
    elif cmd == "maps": maps(sys.argv[2:])
    else: print(__doc__)
