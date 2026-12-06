"""v0.17 -pfgkhold candidates: the keeper sets with the walk-with-the-ball and the hold added (Tools/wc98/gk_hold.py draws them).

  python -I Tools/coupe/gk_hold_atlas.py [variant ...]      (default: every variant drawn)

For each variant v and each keeper set (keeper = drawn from the front, keeper_back = from behind; both use the same 8-facing
gait drawings, like the approved walk):
  GameData/Sprites/W98A/<role>_gkhold_<v>.png       the approved atlas, every pixel where it was, the new drawings packed into
                                                    its free rows below (same size, so the approved frames are untouched)
  GameData/Sprites/W98A/<role>_gkhold_<v>.json      the approved frames and takes, plus
        gk_hold_walk   12 frames, 0.1 s, looped, 8 facings (east, north-east, north, south, south-east drawn; west,
                       north-west, south-west their mirror images): PresentPose's "carry" plays it by gait
        gk_hold_ball   the still, 8 facings (a pose: PresentPose's "carry" still once he has held it 0.6 s)
        gk_catch       1 frame, the same still: the first 0.6 s after a catch, the rest after a held dive, and the catch
                       clip itself (PoseFor's ClipAnim) drew the idle frame before
  GameData/Sprites/W98A/<role>_gkhold_<v>_head.png  the head mask (PFSprites RecolourTakes keeps the head as drawn): the
                                                    approved mask, plus the new drawings' heads (kit_parts.head_of)
  GameData/Sprites/W98A/<role>_gkhold_<v>_hands.json  the ball's centre in every new frame (atlas texels from the feet),
                                                    [x, y, behind]: PFMatch HeldBall draws the game's ball there, before
                                                    the body when behind is 1 (v0.17 heads_keepers: per frame, not only
                                                    facing away; "c" always, so his forearm and hip cover it)
Drawings are scaled and cropped exactly as Tools/coupe/build_anims.py does it (load_png), placed from the feet the same way
(the anchor is the hips' middle over the lower foot of the first target skeleton, Tools/wc98/export.py anchor)."""
import os, sys, json
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import build_anims as ba, kit_parts as kp

W = os.path.join(ROOT, "GameData", "Sprites", "W98A")
TAKES = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france")
DRAWN = ["east", "north-east", "north", "south", "south-east"]
MIRROR = {"west": "east", "north-west": "north-east", "south-west": "south-east"}
ALL8 = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
STILL_FRAME = 2      # the still job draws 3 frames of the same pose; the last has settled
# drawings that broke (the arms dropped to his sides for a frame): shown as the drawing before them instead. v0.17
# heads_keepers: a north f06 was re-rolled and spliced in (Tools/wc98/gk_hold.py --reroll / --splice, meta "patched"), so
# the stand-in is only used while a take has no patched frame
FIX = {("a", "walk", "north"): {6: 5}}
AWAY = {"north-east", "north", "north-west"}
BALL_R = 6.0   # texels: the held ball is 16 x BallDrawK - 1 sprite pixels across = 12 atlas texels (PFMatch DrawBallAt)


def gloves(img, q, S, r):
    """the drawn gloves (rect px): the glove colour (grey-olive, R ~ G > B) in 8-connected pieces of 4+ texels whose middle is
    within 10 texels of a wrist of the target skeleton; None when the drawing shows none"""
    from scipy import ndimage
    c = img[..., :3].astype(int); R, G, B = c[..., 0], c[..., 1], c[..., 2]
    m = (img[..., 3] > 0) & (abs(R - G) <= 14) & (R >= 90) & (R - B >= 16) & (R - B <= 90)
    lab, n = ndimage.label(m, np.ones((3, 3)))
    wr = [(q[k][0] * S - r["sx0"], q[k][1] * S - r["sy0"]) for k in ("LEFT ARM", "RIGHT ARM")]
    keep = np.zeros_like(m)
    for i in range(1, n + 1):
        ys, xs = np.nonzero(lab == i)
        if len(xs) < 4: continue
        if min(np.hypot(xs.mean() - wx, ys.mean() - wy) for wx, wy in wr) <= 10: keep |= lab == i
    if keep.sum() < 6: return None
    ys, xs = np.nonzero(keep)
    return float(xs.mean()), float(ys.mean())


def seen(img, cx, cy):
    """how much of a ball centred at (cx, cy) (rect px) shows past the drawing when it is drawn behind it"""
    H, W = img.shape[:2]; tot = vis = 0
    for yy in range(int(cy - BALL_R), int(cy + BALL_R) + 1):
        for xx in range(int(cx - BALL_R), int(cx + BALL_R) + 1):
            if (xx + .5 - cx) ** 2 + (yy + .5 - cy) ** 2 > BALL_R ** 2: continue
            tot += 1
            if not (0 <= yy < H and 0 <= xx < W and img[yy, xx, 3] > 0): vis += 1
    return vis / max(1, tot)


def ball_at(kps_frame, v, face, r, S):
    """where the game's ball sits (canvas px of the 256 drawing) and whether it is drawn behind him. v0.17 heads_keepers (Fable
    audit, walk with the ball): from the drawn pixels, not only the target skeleton's wrists:
      a  between the drawn gloves (the skeleton's wrists stray from the drawing: facing south-east the far glove was ahead of
         the ball); facing east 3.5 texels back toward the chest (it sat beyond the gloves, held by the fingertips); facing
         north-east / north-west (behind him) at the gloves, slid along until a third of it shows past his side and gloves,
         so the gloves that stick out hold something
      c  behind him in every facing, at the carrying forearm, pushed out from the hip until about 40% shows: his forearm and
         hip cover the rest, so it reads as tucked under the arm (it was drawn on his belly in front of the arm)"""
    q = {p["label"]: (p["x"] * 256, p["y"] * 256) for p in kps_frame}
    img = r["img"]
    def to_px(x, y): return x * S - r["sx0"], y * S - r["sy0"]
    def to_canvas(px, py): return (px + r["sx0"]) / S, (py + r["sy0"]) / S
    if v == "c":
        wx, wy = to_px(*q["RIGHT ARM"]); ex, ey = to_px(*q["RIGHT ELBOW"])
        hx = to_px((q["LEFT HIP"][0] + q["RIGHT HIP"][0]) / 2, 0)[0]
        out = 1.0 if wx >= hx else -1.0
        cy = wy * 0.7 + ey * 0.3 - 1
        best = None
        for d in np.arange(-4, 12.01, 0.5):
            cx = wx + out * d; f = seen(img, cx, cy)
            if best is None or abs(f - 0.4) < abs(best[1] - 0.4) - 1e-6: best = (cx, f)
        return to_canvas(best[0], cy) + (1,)
    l, rr = q["LEFT ARM"], q["RIGHT ARM"]
    g = gloves(img, q, S, r)
    if g is None or face == "south":   # facing the camera the skeleton's middle sits on the pressed gloves already
        cx, cy = to_px((l[0] + rr[0]) / 2, (l[1] + rr[1]) / 2 - 3)
    else:
        cx, cy = g
    if face == "east": cx -= 3.5
    if face in AWAY:
        if face == "north-east" and g is not None:
            body = to_px((q["LEFT HIP"][0] + q["RIGHT HIP"][0]) / 2, 0)[0]
            out = 1.0 if cx > body else -1.0
            cx = min((cx + out * d for d in np.arange(-6, 8.01, 0.5)), key=lambda x: abs(seen(img, x, cy) - 0.33))
        return to_canvas(cx, cy) + (1,)
    return to_canvas(cx, cy) + (0,)


def anchor(kps):
    f = {p["label"]: (p["x"] * 256, p["y"] * 256) for p in kps[0]}
    return (f["LEFT HIP"][0] + f["RIGHT HIP"][0]) / 2, max(f["LEFT LEG"][1], f["RIGHT LEG"][1])


def build(v):
    jobs = {}   # (kind, face) -> dict(frames=[loaded], kps, anchor)
    for kind in ("walk", "still"):
        for face in DRAWN:
            d = os.path.join(TAKES, "gk_hold_" + v, kind, face)
            if not os.path.exists(os.path.join(d, "meta.json")):
                print("missing", d); return None
            kps = json.load(open(os.path.join(d, "kps.json")))
            meta = json.load(open(os.path.join(d, "meta.json")))
            idx = list(range(12)) if kind == "walk" else [STILL_FRAME]
            if not meta.get("patched"): idx = [FIX.get((v, kind, face), {}).get(k, k) for k in idx]
            fr = [ba.load_png(os.path.join(d, "f%02d.png" % k)) for k in idx]
            jobs[kind, face] = dict(frames=fr, kps=[kps[k] for k in idx], anchor=anchor(kps), meta=meta)
    for role in ("keeper", "keeper_back"):
        js = json.load(open(os.path.join(W, role + ".json")))
        atlas = np.array(Image.open(os.path.join(W, role + ".png")).convert("RGBA"))
        AW, AH = atlas.shape[1], atlas.shape[0]
        top = max(f[1] + f[4] for f in js["frames"].values()) + 1
        # pack the new drawings into the free rows (shelves, tallest first)
        items = [(key, i, r) for key, j in jobs.items() for i, r in enumerate(j["frames"]) if r]
        items.sort(key=lambda t: (-t[2]["h"], -t[2]["w"]))
        x, y, sh = 0, top, 0
        for key, i, r in items:
            if x + r["w"] + 1 > AW: x = 0; y += sh + 1; sh = 0
            r["ax"], r["ay"] = x, y; x += r["w"] + 1; sh = max(sh, r["h"])
        if y + sh > AH: raise SystemExit("%s: no room (%d > %d)" % (role, y + sh, AH))
        new = np.zeros_like(atlas)
        for key, i, r in items:
            atlas[r["ay"]:r["ay"] + r["h"], r["ax"]:r["ax"] + r["w"]] = r["img"]
            new[r["ay"]:r["ay"] + r["h"], r["ax"]:r["ax"] + r["w"]] = r["img"]
        frames, hands = dict(js["frames"]), {}
        S = ba.SCALE

        def emit(name, kind, face_out, src_face, flip):
            j = jobs[kind, src_face]; ax, ay = j["anchor"]
            for i, r in enumerate(j["frames"]):
                ox, oy = r["sx0"] - ax * S, r["sy0"] - ay * S
                if flip: ox = -(ox + r["w"])
                k = "%s/%s" % (face_out, name if kind == "still" else "%s_f%02d" % (name, i))
                frames[k] = [r["ax"], r["ay"], 1 if flip else 0, r["w"], r["h"], round(ox, 2), round(oy, 2)]
                bx, by, behind = ball_at(j["kps"][i], v, src_face, r, S)
                hx, hy = (bx - ax) * S, (by - ay) * S
                hands[k] = [round(-hx if flip else hx, 2), round(hy, 2), behind]
                if kind == "still":   # the catch's last frame is the same drawing
                    frames["%s/gk_catch_f00" % face_out] = frames[k]; hands["%s/gk_catch_f00" % face_out] = hands[k]

        for face in ALL8:
            src = MIRROR.get(face, face)
            emit("gk_hold_walk", "walk", face, src, face in MIRROR)
            emit("gk_hold_ball", "still", face, src, face in MIRROR)
        anims = dict(js["anims"])
        anims["gk_hold_walk"] = {"n": 12, "dt": 0.1, "loop": True, "ev": -1, "ev_dir": {}, "src": "gk_hold_%s_walk" % v, "dirs_ok": ALL8}
        anims["gk_catch"] = {"n": 1, "dt": 0.12, "loop": False, "ev": -1, "ev_dir": {}, "src": "gk_hold_%s_still" % v, "dirs_ok": ALL8}
        out = "%s_gkhold_%s" % (role, v)
        J = dict(js, id="W98A/" + out, atlas="GameData/Sprites/W98A/%s.png" % out, frames=frames, anims=anims,
                 gkhold=dict(variant=v, name=jobs["walk", "east"]["meta"]["name"], new_rows=[top, y + sh], source="Tools/wc98/gk_hold.py, Tools/coupe/gk_hold_atlas.py"))
        Image.fromarray(atlas, "RGBA").save(os.path.join(W, out + ".png"), optimize=True)
        json.dump(J, open(os.path.join(W, out + ".json"), "w"), separators=(",", ":"))
        json.dump(hands, open(os.path.join(W, out + "_hands.json"), "w"), separators=(",", ":"))
        # the head mask: the approved one, plus the new drawings' heads
        head = np.array(Image.open(os.path.join(W, role + "_head.png")).convert("L")) > 127
        rects = sorted({(r["ax"], r["ay"], r["w"], r["h"]) for _, _, r in items})
        nh = kp.head_of(new, rects) & (new[..., 3] > 0)
        if head.shape != atlas.shape[:2]:
            # v0.16's keeper_back_head.png (8192 x 512) does not match its atlas (8192 x 1024), so the game had no head mask
            # for that set. v0.17 heads_keepers: the whole mask made again for the candidate, as kits2.head_mask does in
            # memory (the approved keeper_back_head.png is left as it is)
            print(role, "head mask", head.shape, "!= atlas", atlas.shape[:2], ": made again for every drawing")
            allr = sorted({(f[0], f[1], f[3], f[4]) for f in frames.values()})
            head = kp.head_of(atlas, allr) & (atlas[..., 3] > 0)
        head[top:] |= nh[top:]
        Image.fromarray(np.where(head, 255, 0).astype(np.uint8), "L").save(os.path.join(W, out + "_head.png"), optimize=True)
        print(out, "drawings", len(items), "rows", top, "..", y + sh, "of", AH, "frames", len(frames), "anchors", len(hands), "new head px", int(nh.sum()))
    return True


if __name__ == "__main__":
    vs = [a for a in sys.argv[1:] if not a.startswith("-")] or sorted(d[8:] for d in os.listdir(TAKES) if d.startswith("gk_hold_") and len(d) == 9)
    for v in vs: build(v)
