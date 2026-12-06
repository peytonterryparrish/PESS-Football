"""v0.17 candidate (owner: "When they hold the ball in their hands, we don't have an animation for them holding the soccer
ball as they walk, so we need that in the game"): the keeper walking with the ball in his hands, and standing with it.

  python -I Tools/wc98/gk_hold.py [variant ...] [--dry] [--only=walk|still] [--dirs=east,south]
  python -I Tools/wc98/gk_hold.py a --only=walk --dirs=north --reroll=1      (v0.17 heads_keepers: the same job again with
        another seed, into <facing>_reroll<N>/ beside the approved take; nothing approved is touched)
  python -I Tools/wc98/gk_hold.py a --only=walk --dirs=north --splice=1:6    (frame 6 of reroll 1 replaces the approved
        take's frame 6; the drawing it replaces is kept as f06_old.png and meta.json "patched" says where it came from)
  python -I Tools/wc98/gk_hold.py a --only=walk --dirs=north --mend=6:5:159   (frame 6 mended from the take's own drawings:
        rows above 159 from frame 5 (the arms as drawn there, lined up by the top of the head), the rest from frame 6 with
        only its body kept (inside frame 5's outline beside the hips, where the dropped arms hang); old kept as f06_old.png)

Drawn exactly the way the approved keeper walk (gk_walk take 01) was: the same France keeper base figure
(ArtWork/wc98/base/france/keeper, Tools/wc98/base.py), the same PixelLab skeleton job (animate-with-skeleton-v3, 256 canvas,
128 px man, Tools/wc98/generate.py place()), the same gait keys as take 01 (its meta opts) so the legs walk as approved, but
the arms are held in front of him (each variant below) and barely move. The ball is not drawn: the engine draws it in his
gloves (PFMatch HeldBall, at a hand anchor per frame, Tools/coupe/gk_hold_atlas.py), in front of him, or behind him when he
faces away.

Five facings are drawn (east, north-east, north, south, south-east); west, north-west and south-west are their mirror
images (a hold has no footedness). Output: ArtWork/wc98/takes/france/gk_hold_<v>/<walk|still>/<facing>/fNN.png + meta.json.
Finished facings are kept, never paid for twice."""
import os, sys, json, copy, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import moves as mv, generate as g
import plclient as pl, c1_motion3 as m3

TAKE = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france")
# the base figures are not in git: a worktree reads them from the main checkout
if not os.path.isdir(os.path.join(g.BASE, "france", "keeper")):
    g.BASE = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(ROOT))), "ArtWork", "wc98", "base") if ".claude" in ROOT else g.BASE
FACES = ["east", "north-east", "north", "south", "south-east"]
DESC = ("athletic man with brown curly mullet hair, yellow long-sleeved jersey with blue and black zigzag sides, black shorts, "
        "long yellow socks, black shoes, white goalkeeper gloves")
# arms (degrees, c1_motion conventions: sh = forward swing, el = elbow bend, shabd = out to the side), the words, which
# hand the engine's ball sits in (both = between the gloves), and how much of the walk's arm swing is left
VARIANTS = {
    "a": dict(name="ball at the chest", arms=dict(r_sh=28, l_sh=28, r_el=96, l_el=96, r_shabd=-4, l_shabd=-4), swing=0.0,
              words="both forearms raised in front of his chest, gloved hands pressed together at the middle of his chest, "
                    "elbows tucked in to his sides, holding something round against his chest"),
    "b": dict(name="ball at the belly, arms low", arms=dict(r_sh=16, l_sh=16, r_el=78, l_el=78, r_shabd=-8, l_shabd=-8), swing=0.0,
              words="both forearms held forward at waist height, gloved hands cupped together in front of his belly, "
                    "elbows bent and close to his sides, carrying something round in front of his stomach"),
    "c": dict(name="ball tucked under the right arm", arms=dict(r_sh=-6, r_el=62, r_shabd=10), swing=0.5,
              words="right arm bent and pressed against his right hip, right glove curled forward at the hip as if tucking "
                    "something round under the arm, left arm swinging gently"),
}
WALK_WORDS = "man in gloves walking calmly, smooth strides, upright posture, "
STILL_WORDS = "man in gloves standing still and relaxed, feet together, upright posture, "


def walk_frames(v):
    """take 01's gait keys (legs as approved), with this variant's arms"""
    meta = json.load(open(os.path.join(TAKE, "gk_walk", "01", "meta.json")))
    opts = dict(meta["opts"]); V = VARIANTS[v]
    opts["arm"] = opts["arm"] * V["swing"]; opts["twist"] = opts["twist"] * 0.4; opts["cross"] = 0
    fr = mv.CATS["gk_walk"][2](opts)
    out = []
    for f in fr:
        f = dict(f)
        for k, a in V["arms"].items():
            if k.endswith("_sh") and V["swing"] > 0: f[k] = a + f.get(k, 0) * 0.15
            else: f[k] = a
        out.append(f)
    return out


def still_frames(v):
    p = dict(r_abd=5, l_abd=5, r_knee=4, l_knee=4, r_shabd=14, l_shabd=14, r_el=22, l_el=22)
    p.update(VARIANTS[v]["arms"])
    if "l_sh" not in VARIANTS[v]["arms"]: p.update(l_shabd=12, l_el=24)
    return [dict(p) for _ in range(3)]


def face_words(face, words):
    if face == "north": return "seen from behind, his back and the number 1 toward the viewer the whole time, his face is never seen, " + words
    if face.startswith("north"): return "seen from behind at an angle, his back and the number 1 toward the viewer, " + words
    if face.startswith("south"): return "seen from the front, chest and face toward the viewer, " + words
    return words


def one(v, kind, face, dry=False, reseed=0, side=False):
    d = os.path.join(TAKE, "gk_hold_" + v, kind, face + ("_reroll%d" % reseed if side else ""))
    if os.path.exists(d + "/meta.json"): return v, kind, face, "kept"
    frames = walk_frames(v) if kind == "walk" else still_frames(v)
    st, first, kps, off = g.place("france", "keeper", frames, face)
    words = face_words(face, (WALK_WORDS if kind == "walk" else STILL_WORDS) + VARIANTS[v]["words"] + ", alone on the grass")
    if dry:
        os.makedirs(os.path.join(TAKE, "gk_hold_dry"), exist_ok=True)
        g.stick([first] + kps, 96).save(os.path.join(TAKE, "gk_hold_dry", "%s_%s_%s.png" % (v, kind, face)))
        return v, kind, face, "dry"
    seed = 1998 + 31 + (0 if kind == "walk" else 500) + ord(v) * 7 + reseed * 977   # --seed=N: a re-roll of a broken facing
    ims, _ = pl.pose_frames(st, first, kps, DESC, words[:900], face, seed=seed, tag="v017_gkhold_%s_%s_%s" % (v, kind, face))
    ims = [pl.lone(im, 25) for im in ims][:len(kps)]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(variant=v, name=VARIANTS[v]["name"], kind=kind, facing=face, frames=len(ims), loop=kind == "walk", dt=0.1 if kind == "walk" else 0.12,
                   words=words, offset=off, seed=seed, reseed=reseed, src="gk_walk/01 gait keys" if kind == "walk" else "stand"), open(d + "/meta.json", "w"), indent=1)
    return v, kind, face, len(ims)


def mend(v, kind, face, k, upper, cut):
    """frame k = frame `upper` above row `cut` (lined up by the top of the figure) + frame k's body below it"""
    import shutil
    import numpy as np
    from PIL import Image
    from scipy import ndimage
    d = os.path.join(TAKE, "gk_hold_" + v, kind, face)
    src = d + "/f%02d_old.png" % k if os.path.exists(d + "/f%02d_old.png" % k) else d + "/f%02d.png" % k
    lo = np.array(Image.open(src).convert("RGBA")); up = np.array(Image.open(d + "/f%02d.png" % upper).convert("RGBA"))
    top = lambda a: int(np.nonzero((a[..., 3] > 128).any(1))[0][0])
    dy = top(lo) - top(up)
    up = np.roll(up, dy, 0)
    out = np.zeros_like(lo); out[:cut] = up[:cut]
    m = lo[..., 3] > 0; m[:cut] = False
    # beside the hips only what lies inside frame `upper`'s outline on the same row (the dropped arms hang outside it)
    um = up[..., 3] > 0
    for y in range(cut, min(cut + 32, m.shape[0])):
        xs = np.nonzero(um[y])[0]
        if len(xs): m[y, :xs.min()] = False; m[y, xs.max() + 1:] = False
    lab, n = ndimage.label(m)
    if n:
        big = 1 + int(np.argmax(ndimage.sum(m, lab, range(1, n + 1))))
        keep = lab == big; out[keep] = lo[keep]
    if not os.path.exists(d + "/f%02d_old.png" % k): shutil.copy(d + "/f%02d.png" % k, d + "/f%02d_old.png" % k)
    Image.fromarray(out, "RGBA").save(d + "/f%02d.png" % k)
    meta = json.load(open(d + "/meta.json")); meta.setdefault("patched", {})[str(k)] = "mended: rows < %d from f%02d (moved %+d), body of f%02d_old below" % (cut, upper, dy, k)
    json.dump(meta, open(d + "/meta.json", "w"), indent=1)
    return v, kind, face, "mended", k


def splice(v, kind, face, reseed, frames):
    """frames of a side re-roll replace the approved take's broken ones (the old drawing kept as fNN_old.png)"""
    import shutil
    d = os.path.join(TAKE, "gk_hold_" + v, kind, face); s = d + "_reroll%d" % reseed
    meta = json.load(open(d + "/meta.json")); pt = meta.setdefault("patched", {})
    for k in frames:
        if not os.path.exists(d + "/f%02d_old.png" % k): shutil.copy(d + "/f%02d.png" % k, d + "/f%02d_old.png" % k)
        shutil.copy(s + "/f%02d.png" % k, d + "/f%02d.png" % k)
        pt[str(k)] = "%s_reroll%d/f%02d.png (seed %d)" % (face, reseed, k, json.load(open(s + "/meta.json"))["seed"])
    json.dump(meta, open(d + "/meta.json", "w"), indent=1)
    return v, kind, face, "spliced", frames


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")] or list(VARIANTS)
    op = dict(a[2:].split("=", 1) if "=" in a else (a[2:], "1") for a in sys.argv[1:] if a.startswith("--"))
    kinds = [op["only"]] if "only" in op else ["walk", "still"]
    faces = op["dirs"].split(",") if "dirs" in op else FACES
    jobs = [(v, k, f) for v in av for k in kinds for f in faces]
    if "mend" in op:
        k, up, cut = (int(x) for x in op["mend"].split(":"))
        for j in jobs: print(*mend(*j, k, up, cut))
        sys.exit(0)
    if "splice" in op:
        rs, fr = op["splice"].split(":")
        for j in jobs: print(*splice(*j, int(rs), [int(x) for x in fr.split(",")]))
        sys.exit(0)
    print(len(jobs), "jobs", flush=True)
    side = "reroll" in op
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "15"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j, "dry" in op, int(op.get("reroll", op.get("seed", 0))), side) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
