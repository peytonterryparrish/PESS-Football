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
  GameData/Sprites/W98A/<role>_gkhold_<v>_hands.json  the ball's centre in every new frame (atlas texels from the feet):
                                                    PFMatch HeldBall draws the game's ball there (behind him facing away)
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
# drawings that broke (the arms dropped to his sides for a frame): shown as the drawing before them instead
FIX = {("a", "walk", "north"): {6: 5}}
# where the game's ball sits, from the target skeleton's wrists (canvas px): both hands -> between them, a little in front
# of the chest; "c" -> the right hand, pulled in to the hip


def ball_at(kps_frame, v, face):
    q = {p["label"]: (p["x"] * 256, p["y"] * 256) for p in kps_frame}
    l, r = q["LEFT ARM"], q["RIGHT ARM"]
    if v == "c":
        x, y = r
        hx = (q["LEFT HIP"][0] + q["RIGHT HIP"][0]) / 2
        x = x + (hx - x) * 0.15
        return x, y - 2
    x, y = (l[0] + r[0]) / 2, (l[1] + r[1]) / 2
    return x, y - 3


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
            idx = [FIX.get((v, kind, face), {}).get(k, k) for k in idx]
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
                bx, by = ball_at(j["kps"][i], v, src_face)
                hx, hy = (bx - ax) * S, (by - ay) * S
                hands[k] = [round(-hx if flip else hx, 2), round(hy, 2)]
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
            # v0.16's keeper_back_head.png (8192 x 512) does not match its atlas (8192 x 1024), so the game uses no head
            # mask for that set today; the candidate keeps it that way (kits2 makes the mask again)
            print(role, "head mask", head.shape, "!= atlas", atlas.shape[:2], ": copied as it is")
            Image.open(os.path.join(W, role + "_head.png")).save(os.path.join(W, out + "_head.png"), optimize=True)
            print(out, "drawings", len(items), "rows", top, "..", y + sh, "of", AH, "frames", len(frames), "anchors", len(hands))
            continue
        head[top:] |= nh[top:]
        Image.fromarray(np.where(head, 255, 0).astype(np.uint8), "L").save(os.path.join(W, out + "_head.png"), optimize=True)
        print(out, "drawings", len(items), "rows", top, "..", y + sh, "of", AH, "frames", len(frames), "anchors", len(hands), "new head px", int(nh.sum()))
    return True


if __name__ == "__main__":
    vs = [a for a in sys.argv[1:] if not a.startswith("-")] or sorted(d[8:] for d in os.listdir(TAKES) if d.startswith("gk_hold_") and len(d) == 9)
    for v in vs: build(v)
