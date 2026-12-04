"""The owner's approved animation takes (ArtWork/wc98/approved/france, from Tools/wc98/export.py) as two match atlases:

  python -I Tools/coupe/build_anims.py

  GameData/Sprites/W98A/player.{png,json}   every approved outfield take, 8 directions, France kit
  GameData/Sprites/W98A/keeper.{png,json}   every approved keeper take, drawn facing the viewer
  GameData/Sprites/W98A/kitmaps.json        France kit colour -> each nation's home / away / keeper colour

The game recolours the France atlas for each nation when a match loads it (PFSprites.cpp, the export's rule: nearest France
kit colour within 40 RGB, add its offset, never skin or hair), so one atlas serves 32 nations and edited kits.

- Scale 0.75: the man is 96 px tall, one texel per screen pixel at 2560x1440 (texels 1.5: the engine's 64-unit man).
- Each drawing is cropped to what it covers; a frame is its rectangle plus its offset from the feet (the facing's anchor), so
  facings line up on the shadow.
- The export's holds (how long each drawing stays) are sampled onto the take's own frame time, so the engine plays it at one
  speed per frame; the contact drawing keeps its place (the ball leaves on it).
- mirror_of facings and _flip takes are the same drawings shown flipped (no extra atlas space).
- Keeper dives: every take is turned so its base dives to screen-left (the engine mirrors it for the other side, so the left
  and right takes and their flips all serve both sides); where he lands is found from the drawings (the lowest, widest pose).
- Engine action names (PFMatch ClipAnim, PFPresent) take the categories below; several takes of one action vary by player."""
import os, sys, json, math
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "ArtWork", "wc98", "approved", "france")
OUT = os.path.join(ROOT, "GameData", "Sprites", "W98A")
SCALE = 0.75
ATLAS_W = 8192
DIRS8 = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]

# category -> engine action names (the first take of the first category listed becomes the plain name too)
ACTIONS = {
    "player": [("walk", ["walk_easy"]), ("jog", ["jog_easy", "jog"]), ("run", ["run_nat"]), ("sprint", ["sprint_nat"]), ("dribble", ["dribble_close"]),   # round 5 Bests (2026-12-04) replace the old ones
               ("idle", ["idle"]), ("jockey", ["stance"]), ("shot", ["shoot"]), ("shot_hard", ["shoot_hop"]),
               ("pass", ["short_pass", "pass"]), ("pass_short", ["short_pass"]), ("through_ball", ["pass"]), ("pass_long", ["long_pass"]),
               ("cross", ["cross"]), ("corner", ["cross"]), ("volley", ["volley"]), ("header", ["header"]), ("chest", ["chest"]),
               ("first_touch", ["first_touch"]), ("throwin", ["throw_in"]), ("celebrate", ["celebrate"]), ("slide", ["slide_tackle"]),
               ("tackle", ["stand_tackle"]), ("block", ["stand_tackle"])],
    "keeper": [("gk_set", ["gk_set"]), ("gk_ready", ["gk_set"]), ("gk_getup", ["gk_getup"]), ("gk_high", ["gk_high_catch"]), ("gk_punch", ["gk_punch"]),
               ("gk_tip", ["gk_tip_over", "gk_fly_over"]), ("gk_parry", ["gk_parry_left", "gk_parry_right"]),
               ("walk", ["gk_walk"]), ("run", ["gk_run"]),   # the owner's keeper walk and run (2026-12-03), in all 8 directions
               # the goal kick (round 5, 2026-12-04), 8 directions: north = the south-goal keeper kicking up the pitch, south = the north-goal keeper
               ("gk_walkback", ["gkick_walkback"]), ("gk_signal", ["gkick_idle"]), ("gk_runup", ["gkick_runup"]), ("gk_goalkick", ["gkick_kick"]),
               ("gk_dive_low", ["gk_short_left", "gk_short_right", "gk_low_left", "gk_low_right"]),
               ("gk_dive_high", ["gk_mid_left", "gk_mid_right", "gk_high_left", "gk_high_right", "gk_long_left", "gk_long_right", "gk_dramatic_left", "gk_dramatic_right"])],
}
DIVES = {"gk_dive_low", "gk_dive_high"}
GAITS = {"walk", "run", "gk_walkback", "gk_signal", "gk_runup", "gk_goalkick"}   # keeper actions drawn in all 8 directions (the rest are drawn facing the viewer)


def load_png(rel):
    im = Image.open(os.path.join(SRC, rel)).convert("RGBA")
    a = np.asarray(im)
    ys, xs = np.nonzero(a[..., 3] > 8)
    if not len(xs): return None
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    # crop on the source grid, then scale (premultiplied, so the edges don't darken)
    c = a[y0:y1, x0:x1].astype(np.float32); al = c[..., 3:4] / 255.
    pm = np.concatenate([c[..., :3] * al, c[..., 3:4]], -1)
    sx0, sy0 = math.floor(x0 * SCALE), math.floor(y0 * SCALE); sx1, sy1 = math.ceil(x1 * SCALE), math.ceil(y1 * SCALE)
    w, h = max(1, sx1 - sx0), max(1, sy1 - sy0)
    big = np.zeros((a.shape[0], a.shape[1], 4), np.float32); big[y0:y1, x0:x1] = pm
    sm = np.asarray(Image.fromarray(big[..., 3].astype(np.uint8)).resize((round(a.shape[1] * SCALE), round(a.shape[0] * SCALE)), Image.LANCZOS), np.float32)
    rgb = [np.asarray(Image.fromarray(np.clip(big[..., k], 0, 255).astype(np.uint8)).resize((round(a.shape[1] * SCALE), round(a.shape[0] * SCALE)), Image.LANCZOS), np.float32) for k in range(3)]
    al2 = np.clip(sm, 0, 255)
    out = np.zeros((al2.shape[0], al2.shape[1], 4), np.uint8)
    for k in range(3): out[..., k] = np.clip(rgb[k] / np.maximum(al2, 1) * 255, 0, 255).astype(np.uint8)
    out[..., 3] = np.where(al2 > 6, al2, 0).astype(np.uint8)
    out[out[..., 3] == 0, :3] = 0
    crop = out[sy0:sy0 + h, sx0:sx0 + w]
    ys2, xs2 = np.nonzero(crop[..., 3] > 0)
    if not len(xs2): return None
    cx0, cx1, cy0, cy1 = xs2.min(), xs2.max() + 1, ys2.min(), ys2.max() + 1
    crop = crop[cy0:cy1, cx0:cx1]
    return dict(img=crop, sx0=sx0 + cx0, sy0=sy0 + cy0, w=crop.shape[1], h=crop.shape[0],
                cx=float((xs + .5).mean()), area=len(xs), bh=int(y1 - y0), bw=int(x1 - x0))


def sample(hold):
    """drawing index for each frame time of the take (holds summed onto whole frame times)"""
    n = max(1, int(round(sum(hold))))
    cum = np.cumsum(hold); tot = cum[-1]
    return [int(np.searchsorted(cum, (i + .5) * tot / n, side="right")) if (i + .5) * tot / n < tot else len(hold) - 1 for i in range(n)]


def main():
    man = json.load(open(os.path.join(SRC, "approved.json"), encoding="utf8"))
    takes = man["takes"]
    byid = {t["id"]: t for t in takes}
    def src_of(t, v):
        """the folder whose drawings a facing shows (a flip take shows its source's, flipped)"""
        if t.get("flip"): return next(iter(byid[t["flip_of"]]["facings"].values()))["dir"]
        return v["dir"]
    by_cat = {}
    for t in takes: by_cat.setdefault(t["cat"], []).append(t)
    for v in by_cat.values(): v.sort(key=lambda t: (t.get("flip", False), t["id"]))
    os.makedirs(OUT, exist_ok=True)
    report = {}
    # v0.15 (owner: "all the animations we're using for the south goal are the north goal animations"): keeper takes drawn
    # from behind (categories "<cat>_back") make a third atlas, keeper_back, for the keeper of the goal at the bottom of the
    # screen (PFMatch::KeeperViews); an action with no approved back take keeps its front-on takes there
    ACTIONS["keeper_back"] = [(a, [c + "_back" for c in cats] if any(by_cat.get(c + "_back") for c in cats) else cats) for a, cats in ACTIONS["keeper"]]
    roles = ("player", "keeper") + (("keeper_back",) if any(c.endswith("_back") for c in by_cat) else ())
    for role in roles:
        # every drawing this role needs, loaded once (flip takes and mirrors reuse their source folder)
        need = set()
        for act, cats in ACTIONS[role]:
            for c in cats:
                for t in by_cat.get(c, []):
                    for f, v in t["facings"].items():
                        src = src_of(t, v)
                        if v.get("mirror_of"): src = t["facings"][v["mirror_of"]]["dir"]
                        for k in range(v["frames"]): need.add(f"{src}/f{k:02d}.png")
        need = sorted(need)
        with ThreadPoolExecutor(8) as ex: loaded = dict(zip(need, ex.map(load_png, need)))
        # pack (shelves, tallest first)
        keys = [k for k in need if loaded[k]]
        keys.sort(key=lambda k: (-loaded[k]["h"], -loaded[k]["w"]))
        x = y = sh = 0
        for k in keys:
            r = loaded[k]
            if x + r["w"] + 1 > ATLAS_W: x = 0; y += sh + 1; sh = 0
            r["ax"], r["ay"] = x, y; x += r["w"] + 1; sh = max(sh, r["h"])
        H = y + sh
        H2 = 1 << math.ceil(math.log2(max(H, 1)))
        atlas = np.zeros((H2, ATLAS_W, 4), np.uint8)
        for k in keys:
            r = loaded[k]; atlas[r["ay"]:r["ay"] + r["h"], r["ax"]:r["ax"] + r["w"]] = r["img"]
        frames, anims = {}, {}

        def emit(name, t, facing_out, v, src, mirror, ground_flip):
            """frames of one facing of one take under the action's name; returns the contact frame (or -1)"""
            ax, ay = v["anchor"]
            if v.get("mirror_of"):   # the source facing's anchor, the drawing shown flipped
                ax, ay = t["facings"][v["mirror_of"]]["anchor"]
            if t.get("flip") and not v.get("mirror_of"):
                ax = 256 - ax   # the flip take's anchor is given for the flipped image; the source's is mirrored
            seq = sample(v["hold"])
            flip = (mirror != ground_flip)
            for i, k in enumerate(seq):
                r = loaded.get(f"{src}/f{k:02d}.png")
                if not r: continue
                ox, oy = r["sx0"] - ax * SCALE, r["sy0"] - ay * SCALE
                if flip: ox = -(ox + r["w"])
                frames[f"{facing_out}/{name}_f{i:02d}"] = [r["ax"], r["ay"], 1 if flip else 0, r["w"], r["h"], round(ox, 2), round(oy, 2)]
            c = v.get("contact")
            if c is None: return -1, len(seq)
            return next((i for i, k in enumerate(seq) if k >= c), len(seq) - 1), len(seq)

        for act, cats in ACTIONS[role]:
            tk = [t for c in cats for t in by_cat.get(c, [])]
            names = [f"{act}_{i:02d}" for i in range(len(tk))]
            for name, t in zip(names + [act], tk + tk[:1]):
                A = {"n": 0, "dt": t["dt"], "loop": bool(t["loop"]), "ev": -1, "ev_dir": {}, "src": t["id"]}
                facings = list(t["facings"].items())
                # keeper takes are drawn facing the viewer: shown in the engine's front-on slot
                gflip = False
                if role.startswith("keeper") and act not in GAITS:
                    f, v = facings[0]
                    src = src_of(t, v)
                    if act in DIVES:
                        # which way he flies in the drawings as shown (a flip take shows its source flipped)
                        ls = [loaded.get(f"{src}/f{k:02d}.png") for k in range(v["frames"])]
                        ls = [l for l in ls if l]
                        dx = ls[-1]["cx"] - ls[0]["cx"]
                        if t.get("flip"): dx = -dx
                        gflip = dx > 0   # it goes screen-right as drawn: shown mirrored, so the base dives screen-left
                        # where he lands: the first drawing at least 85% as flat (height / width) as the flattest
                        flat = [l["bh"] / max(1, l["bw"]) for l in ls]
                        land_d = next((i for i, q in enumerate(flat) if q <= min(flat) * 1.18 and i >= 2), len(flat) - 1) if len(flat) > 3 else len(flat) - 1
                        if f == "north" and len(ls) > 3:
                            # round 7 (2026-12-04): drawn straight from behind he travels only sideways, so the ground line stays where his
                            # feet were in the first drawing: he lands on the first drawing after the highest one that is back within 10% of
                            # his height of it (a dive that flies level is flattest in mid-air, so the flatness rule lands it too early)
                            bot = [l["sy0"] + l["h"] for l in ls]; pk = int(np.argmin(bot))
                            land_d = next((i for i in range(max(pk, 2), len(ls)) if bot[i] >= bot[0] - .1 * ls[0]["h"]), len(ls) - 1)
                        seq = sample(v["hold"])
                        land = next((i for i, k in enumerate(seq) if k >= land_d), len(seq) - 1)
                        A["ground"] = [1 if land > 2 else 0, land, max(land + 1, len(seq) - 1)]
                    shown = "north" if t["cat"].endswith("_back") else "south"   # drawn from behind: he faces up the screen
                    ev, n = emit(name, t, shown, v, src, bool(t.get("flip")), gflip)
                    A["n"] = n; A["ev"] = ev
                    if ev >= 0: A["ev_dir"][shown] = ev
                else:
                    ns = []
                    for f, v in facings:
                        src = v["dir"]; mir = False
                        if v.get("mirror_of"): src = t["facings"][v["mirror_of"]]["dir"]; mir = True
                        ev, n = emit(name, t, f, v, src, mir, False)
                        ns.append(n)
                        if ev >= 0: A["ev_dir"][f] = ev
                    A["n"] = min(ns)
                    if A["ev_dir"]: A["ev"] = sorted(A["ev_dir"].values())[len(A["ev_dir"]) // 2]
                    A["dirs_ok"] = [f for f, _ in facings]
                anims[name] = A
        # a plain standing frame for the code that asks for "idle" by pose
        base = "idle" if role == "player" else "gk_set"
        for k, v in list(frames.items()):
            d, p = k.split("/", 1)
            if p == f"{base}_f00": frames[f"{d}/idle"] = v
        J = {"id": f"W98A/{role}", "kind": "outfield" if role == "player" else "keeper", "cell": 192, "kit_keyed": False, "texels": 96 / 64,
             "rects": True, "takes": True, "pivot": [0, 0], "size": [ATLAS_W, H2], "atlas": f"GameData/Sprites/W98A/{role}.png", "frames": frames, "anims": anims}
        Image.fromarray(atlas, "RGBA").save(os.path.join(OUT, f"{role}.png"), optimize=True)
        json.dump(J, open(os.path.join(OUT, f"{role}.json"), "w"), separators=(",", ":"))
        report[role] = dict(drawings=len(keys), atlas=[ATLAS_W, H2], used_h=H, frames=len(frames), anims=len(anims))
        print(role, report[role])
    # kit maps: France colour -> nation colour, for the home kit, the change kit and the keeper
    nat = json.load(open(os.path.join(ROOT, "GameData", "Nations", "nations.json"), encoding="utf8"))
    nat = {n["id"]: n for n in (next(iter(nat.values())) if isinstance(nat, dict) else nat)}
    km = {"france": {"player": {}, "away": {}, "keeper": {}}}
    def hx(h): return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float32)
    def hue(c):
        r, g, b = c; hi = max(c); d = max(hi - min(c), 1e-3)
        return 60 * (((g - b) / d) % 6 if hi == r else (b - r) / d + 2 if hi == g else (r - g) / d + 4)
    def like(px, c):
        mx, mn = max(px), min(px); sat = (mx - mn) / max(mx, 1)
        if max(c) - min(c) < 30: return sat < .2 and mx > 120
        return abs((hue(px) - hue(c) + 180) % 360 - 180) < 24 and sat > .34 and mx > 22
    L = lambda c: float(np.dot(c, [.299, .587, .114]))
    # every France kit colour any nation's map knows (a map leaves out the colours it keeps as they are)
    keys = sorted({k for m in man["kit_maps"].values() for k in m["player"]})
    fshirt = hx(nat["france"]["kits"]["home"]["shirt"][1:])
    fref = np.median([L(hx(k)) for k in keys if like(tuple(hx(k)), tuple(fshirt))] or [128.])
    for nid, n in nat.items():
        maps = man["kit_maps"].get(nid) or {"player": {}, "keeper": {}}
        home = {k: maps["player"].get(k, k) for k in keys}
        shirt = hx(n["kits"]["home"]["shirt"][1:]); away = hx(n["kits"]["away"]["shirt"][1:])
        # the change kit: the shirt's pixels are found by their France colour (France's blue shirt in any light), so striped
        # and checked shirts change too; the rest keep the home kit's colour, and a home colour like the change shirt is inked
        aw = {}
        for k in keys:
            f = hx(k); c = hx(home[k])
            if like(tuple(f), tuple(fshirt)):
                kk = np.clip(L(f) / max(fref, 1), .25, 1.35)
                s_ = np.clip(.45 + .55 * kk, .55, 1.04) if L(away) > 150 else np.clip(kk, .4, 1.3)
                c = np.clip(away * s_, 0, 255)
            elif like(tuple(c), tuple(away)):
                c = np.clip((shirt if abs(L(shirt) - L(away)) > 60 else np.array([24, 24, 28], np.float32)) * .95, 0, 255)
            aw[k] = "%02x%02x%02x" % tuple(int(x) for x in c)
        km[nid] = {"player": {k: v for k, v in home.items() if k != v}, "away": aw, "keeper": maps["keeper"]}
    json.dump(km, open(os.path.join(OUT, "kitmaps.json"), "w"), indent=0)
    json.dump(report, open(os.path.join(OUT, "report.json"), "w"), indent=1)
    # v0.15: the kit part map the engine recolours by (hair and skin never; see kit_parts.py)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import kit_parts; kit_parts.main()


if __name__ == "__main__":
    main()
