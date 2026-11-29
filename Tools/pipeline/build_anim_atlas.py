"""v0.9.9: the owner's approved animations (ArtWork/raw_12/<body>/<dir>/<anim>/fNN.png, made by
Tools/pixellab/produce_approved.py) go into the body's atlas in 12 directions, next to the poses that have no approved
take yet. Run after build_base_atlas.py (it reads that atlas, drops the cycles the approved ones replace, appends).

  PF_RAW_BASE=raw_base_n python Tools/pipeline/build_base_atlas.py N01 NK1
  python Tools/pipeline/build_anim_atlas.py N01 NK1

Frames are named "<anim>_fNN" ("run_f03", "header_02_f05"); <id>.json gains "anims": {anim: {n, dt, loop, ev}} where
ev is the contact frame (ball struck / reached), which the game lines up with its own clip timing.
v0.10.1 (fable_sprite_diagnosis): "ev_dir" {direction: contact frame} (take.json "ev", else anim_ev.estimate), "dirs_ok"
(the directions a take may be drawn in, Tools/pipeline/anim_dirs_ok.json, mirrors added), each take's feet put on the
pivot row (one offset per take) and its shirt shading normalised; a gate fails the build on balls and loose blobs. Every frame is
cleaned like the base atlas (palette snap, kit keys, tidy) and placed in a 96 px cell with the ground line on the pivot
(y 88); takes drawn on a wider canvas (dives, falls, the goal kick) are centred on the body each frame, because the
game moves the player itself."""
import json, os, sys, glob
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path[:0] = [os.path.join(ROOT, "Tools", "pipeline"), os.path.join(ROOT, "Tools", "pixellab")]
import build_atlas as BA, build_club_atlas as BC, kit, build_base_atlas as BB
import plclient as pl
import anim_gate as AG, anim_ev as AE

RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); RAWN = os.path.join(ROOT, "ArtWork", "raw_base_n"); OUTD = os.path.join(ROOT, "GameData", "Sprites")
CELL, COLS = 96, 42
COLS_WIDE = 84   # v0.10.2: the round-3 picks need ~2000 more cells; 8064 px wide (the runtime texture is transient, 16384 max)
# old cycles the approved animations replace (their cells are dropped to keep the atlas under 4096 px)
DROPS = {"run": ("run_", "runa_", "runb_", "runr_"), "sprint": ("sprint_", "sprinta_", "sprintr_"), "dribble": ("dribble_", "dribblea_", "dribbler_"), "walk": ("walk_",)}
# contact frame as a fraction of the clip when it can't be measured (kicks use the frame where the body is widest)
EV = {"pass": None, "shot": None, "volley": None, "gk_goalkick": None, "gk_punt": None, "header": 0.5, "tackle": 0.45, "throwin": 0.55,
      "gk_throw": 0.55, "gk_dive_low": 0.35, "gk_dive_high": 0.35, "gk_catch": 0.4, "gk_high": 0.45, "gk_scoop": 0.4, "chest": 0.4,
      "fall": 0.3, "gk_punch": 0.45,
      # v0.10.2 round-3 picks: kicks at the widest frame; a block at its stretch
      "through": None, "cross": None, "corner": None, "gk_goalkick2": None, "gk_punt2": None, "block": 0.45,
      "slide": 0.42}   # v0.10.3: the owner's feet-first slide (slide5 take 21), side-on only

DIRS_OK = os.path.join(ROOT, "Tools", "pipeline", "anim_dirs_ok.json")
EV_TAB = os.path.join(ROOT, "Tools", "pipeline", "anim_ev.json")   # by-eye contact frames, valid while the take's seed matches
LOCO_KICK = ("walk", "run", "sprint", "dribble", "pass", "shot", "volley", "through", "cross", "corner")
PIVOT_ROW = 88

def shirt_shift(frames, dark=0.42):
    """brightness to add to the take's shirt pixels so its median lands on the middle shade (kit.SHADES[2] = 192) with the
    same share of the take in the two dark shades in every direction: the take's 42nd percentile goes on the boundary
    between shades 128 and 192 (a plain median shift left a120 at 2-8% dark against 30-48% elsewhere)"""
    vs = []
    for im in frames:
        for c in im.get_flattened_data():
            if c[3] >= 128 and kit.kit_region(c[:3]) == "shirt": vs.append(kit.hsv(c[:3])[2])
    if len(vs) < 20: return 0.0
    vs.sort(); ramp = [kit.hsv(kit.hx(x))[2] for x in kit.TEMPLATE["shirt"]]
    # PixelLab's shirts use a handful of brightness levels, so the share can only move a level at a time: try putting each
    # level just above the boundary, keep the median on shade 192, take the share nearest the target
    b12, b23 = (ramp[1] + ramp[2]) / 2, (ramp[2] + ramp[3]) / 2
    import bisect
    med = vs[len(vs) // 2]; best = (9.0, 0.0)
    for v in sorted(set(vs)):
        sh = b12 - v + 0.002
        if abs(sh) > 0.25: continue
        share = bisect.bisect_left(vs, v) / len(vs)
        # the median on shade 192 where the levels allow it; when one level holds over half the shirt (a120's flat shading)
        # an even share across directions matters more (a take 2% dark beside ones 40% dark reads as a different shirt)
        best = min(best, (abs(share - dark) + (0.0 if b12 <= med + sh < b23 else 0.1), sh))
    return best[1] if best[0] < 9.0 else max(-0.25, min(0.25, ramp[2] - med))

def foot_row(im):
    a, op, key, light, skin = AG.masks(im)
    return AG.ground_row(op, light)

def foot_ball_cut(im):
    """v0.10.1 (P1): a round light blob at the feet the build gate would call a ball goes, with the dark panels in it"""
    import numpy as np
    from scipy import ndimage as ND
    a, op, key, light, skin = AG.masks(im)
    blobs = AG.light_blobs(light, op, min_px=5, grey=AG.grey_of(im))
    if not blobs: return im
    im = im.copy(); px = im.load()
    lab, n = ND.label(light, AG.E8)
    for bx, by, k in blobs:
        ids = {int(lab[y, x]) for y in range(max(0, by - 3), min(96, by + 4)) for x in range(max(0, bx - 3), min(96, bx + 4)) if lab[y, x]}
        for i in ids:
            yy, xx = np.nonzero(lab == i)
            if len(yy) < 5: continue
            cx, cy = xx.mean(), (yy.min() + yy.max()) / 2; r = max(xx.max() - xx.min(), yy.max() - yy.min()) / 2 + 0.6
            for y in range(int(cy - r - 1), int(cy + r + 2)):
                for x in range(int(cx - r - 1), int(cx + r + 2)):
                    if 0 <= x < 96 and 0 <= y < 96 and (x - cx) ** 2 + (y - cy) ** 2 <= r * r and px[x, y][3] and not key[y, x]:
                        px[x, y] = (0, 0, 0, 0)
    return im

def shift_y(im, dy):
    out = Image.new("RGBA", im.size, (0, 0, 0, 0)); out.paste(im, (0, dy)); return out

def to_cell(im, canvas_h, recentre):
    """the frame in a 96 px cell: ground line (canvas_h - 10, or 88 on 96 px canvases) on y 88; wide-canvas takes
    centred on the body's opaque centroid"""
    W, H = im.size
    ground = 88 if H == 96 else H - 10
    if recentre:
        px = im.load(); xs = [x for y in range(H) for x in range(W) if px[x, y][3] >= 128]
        cx = int(round(sum(xs) / len(xs))) if xs else W // 2
    else: cx = W // 2
    out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    out.paste(im.crop((cx - 48, ground - 88, cx + 48, ground + 8)), (0, 0))
    return out

def contact(frames, anim):
    base = anim.split("_")[0] if not anim.startswith("gk_") else "_".join(anim.split("_")[:2]) if not anim.startswith("gk_dive") else "_".join(anim.split("_")[:3])
    for k in (anim, base, "_".join(anim.split("_")[:-1])):
        if k in EV and EV[k] is not None: return int(round(EV[k] * (len(frames) - 1)))
        if k in EV:   # widest frame in the second half-ish: the kicking leg at full extension
            lo = len(frames) // 4 if k not in ("gk_goalkick", "gk_goalkick2", "corner") else len(frames) // 2
            ws = [(im.getbbox()[2] - im.getbbox()[0]) if im.getbbox() else 0 for im in frames]
            return max(range(lo, len(frames)), key=lambda i: ws[i])
    return -1

def build(bid):
    kit.WIDE = bid in kit.WIDE_BODIES
    meta = json.load(open(os.path.join(OUTD, bid + ".json"))); old = Image.open(os.path.join(OUTD, bid + ".png")).convert("RGBA")
    rots = {x: Image.open(os.path.join(RAWN, bid, f"rot_{x}.png")).convert("RGBA") for x in BB.DIRS8}
    pal = BA.palette_for(rots.values(), True)
    have = {os.path.basename(a) for a in glob.glob(os.path.join(RAW12, bid, "*", "*"))}
    DROP = tuple(p for a, ps in DROPS.items() if a in have for p in ps) or ("@none@",)
    cells = []
    for key, (c, r, fl) in meta["frames"].items():
        if fl: continue
        if key.split("/")[1].startswith(DROP): continue
        cells.append((key, old.crop((c * CELL, r * CELL, c * CELL + CELL, r * CELL + CELL))))
    mirrors_old = {k: v for k, v in meta["frames"].items() if v[2] and not k.split("/")[1].startswith(DROP)}
    anims = {}
    keeper = meta.get("kind") == "keeper"
    def clean(im, vshift=None):
        if not keeper: im, _ = BB.strip_ball(im)   # a ball PixelLab drew at his feet (dribble) or by his head
        im, _ = kit.snap_frame(im, pal, vshift=vshift); im, _ = BB.kit_fill(im); im, _ = BC.tidy(im, fill=True)
        if kit.WIDE: im, _ = BB.audit_clean(im, keeper)      # v0.10 audit: loose debris and hair-lines sticking up
        return im
    def add(key, im): cells.append((key, clean(im)))
    # the 12-direction turns replace the 8-direction idle stills where a 12-direction idle exists
    for x in pl.DRAWN12:
        f = os.path.join(RAWN, bid, f"rot12_{x}.png")
        if os.path.exists(f) and x not in ("south", "east", "north"):
            add(f"{x}/idle", Image.open(f).convert("RGBA"))
    root = os.path.join(RAW12, bid)
    ok_tab = json.load(open(DIRS_OK)) if os.path.exists(DIRS_OK) else {}
    ok_tab = {k: v for k, v in ok_tab.items() if not k.startswith("_")}
    takes = {}
    ev_tab = json.load(open(EV_TAB)) if os.path.exists(EV_TAB) else {}
    for x in pl.DRAWN12:
        for ad in sorted(glob.glob(os.path.join(root, x, "*"))):
            if not os.path.exists(os.path.join(ad, "take.json")): continue
            anim = os.path.basename(ad); t = json.load(open(os.path.join(ad, "take.json")))
            fr = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(ad, "f*.png")))]
            if t["loop"] and len(fr) > 2: fr = fr[:-1]
            H = fr[0].size[1]; rec = fr[0].size[0] > 96
            fr = [to_cell(im, H, rec) for im in fr]
            # P7: the take's shirt brightness normalised (its median shirt pixel on the middle shade), so a white or
            # yellow kit is not drawn grey in the directions PixelLab shaded darker
            vs = shirt_shift(fr if keeper else [BB.strip_ball(im.copy())[0] for im in fr])
            fr = [clean(im, {"shirt": vs}) for im in fr]
            # P1: what the ball remover can still miss at the feet (pale balls the snap turned skin-pink)
            if not keeper and anim.split("_")[0] in LOCO_KICK: fr = [foot_ball_cut(im) for im in fr]
            # P6: one offset per take so its lowest foot row lands on the pivot (the bounce inside the cycle is kept)
            dy = 0
            if not rec:
                g = max(foot_row(im) for im in fr)
                if g > 0: dy = max(-10, min(10, PIVOT_ROW - g))
                if dy: fr = [shift_y(im, dy) for im in fr]
            takes[(x, anim)] = (fr, t, vs, dy)
            for i, im in enumerate(fr): cells.append((f"{x}/{anim}_f{i:02d}", im))
            a = anims.setdefault(anim, {"n": len(fr), "dt": t["dt"], "loop": bool(t["loop"]), "ev": contact(fr, anim)})
            a["n"] = min(a["n"], len(fr))
    # P3: the contact frame per drawn direction (take.json "ev" first, else measured), mirrored directions included
    for (x, anim), (fr, t, vs, dy) in takes.items():
        a = anims[anim]; base = anim.split("_")[0]
        ov = ev_tab.get(f"{bid}/{x}/{anim}")
        if "ev" in t: ev = int(t["ev"])
        elif ov and ov.get("seed") == t.get("seed"): ev = int(ov["ev"])
        elif base in AE.KICK_ANIMS:
            nb = {"south": "a030", "north": "a150"}.get(x)
            ev = AE.estimate(fr, x, base, takes[(nb, anim)][0] if (nb, anim) in takes else None)
        else: ev = a["ev"]
        ev = max(-1, min(a["n"] - 1, ev))
        a.setdefault("ev_dir", {})[x] = ev
        for m, src in pl.MIRROR12.items():
            if src == x: a["ev_dir"][m] = ev
        a.setdefault("ground_dy", {})[x] = dy; a.setdefault("shirt_vshift", {})[x] = round(vs, 3)
    for anim, a in anims.items():
        if a.get("ev_dir", {}).get("east", -1) >= 0 and a["ev"] >= 0: a["ev"] = a["ev_dir"]["east"]   # the approved direction's, for code with no direction
        b = anim.rsplit("_", 1)
        ok = ok_tab.get(anim) or (ok_tab.get(b[0]) if len(b) == 2 and b[1].isdigit() else None)
        if ok: a["dirs_ok"] = sorted(set(ok) | {m for m, src in pl.MIRROR12.items() if src in ok})
    COLS = globals()["COLS"] if (len(cells) + 41) // 42 * CELL <= 4096 else COLS_WIDE
    rows = (len(cells) + COLS - 1) // COLS
    atlas = Image.new("RGBA", (COLS * CELL, rows * CELL), (0, 0, 0, 0)); frames = {}
    for i, (key, im) in enumerate(cells):
        c, r = i % COLS, i // COLS; atlas.paste(im, (c * CELL, r * CELL)); frames[key] = [c, r, 0]
    # mirrors: the old 8-direction ones (side-swapped names, as before), then the 12-direction ones
    for key in mirrors_old:
        sx, n = key.split("/"); src = BB.MIRROR.get(sx)
        sk = f"{src}/{BB.side_swap(n)}"
        if sk in frames: frames[key] = frames[sk][:2] + [1]
    for dst, src in pl.MIRROR12.items():
        for key in list(frames):
            sx, n = key.split("/")
            if sx == src and (n == "idle" or "_f" in n) and frames[key][2] == 0 and f"{dst}/{n}" not in frames:
                frames[f"{dst}/{n}"] = frames[key][:2] + [1]
    atlas.save(os.path.join(OUTD, f"{bid}.png"))
    meta.update({"size": list(atlas.size), "frames": frames, "anims": anims, "dirs": 12})
    json.dump(meta, open(os.path.join(OUTD, f"{bid}.json"), "w"))
    print(bid, "cells", len(cells), "atlas", atlas.size, "anims", {k: (v["n"], v["ev"]) for k, v in anims.items()})
    for k, v in anims.items():
        if "ev_dir" in v and k.split("_")[0] in AE.KICK_ANIMS + ("header",): print("  ev", k, {d: v["ev_dir"][d] for d in pl.DRAWN12 if d in v["ev_dir"]}, "dirs_ok", v.get("dirs_ok", "all"))
    if keeper: return []
    # the build gate (P1): balls and loose blobs in any locomotion or kick frame that can be drawn
    bad = AG.gate_cells(dict(cells), anims)
    for b in bad: print(f"  GATE {bid} {b[0]}: {b[1]} blob of {b[4]} px at ({b[2]}, {b[3]})")
    return bad

if __name__ == "__main__":
    bad = []
    for b in sys.argv[1:]: bad += build(b) or []
    if bad:
        print(f"BUILD GATE FAILED: {len(bad)} blob(s) in locomotion/kick frames (listed above). The atlas was written; fix the raw "
              "take, regenerate it, or take that direction out in Tools/pipeline/anim_dirs_ok.json.")
        sys.exit(1)
