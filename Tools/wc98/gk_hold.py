"""v0.17 candidate (owner: "When they hold the ball in their hands, we don't have an animation for them holding the soccer
ball as they walk, so we need that in the game"): the keeper walking with the ball in his hands, and standing with it.

  python -I Tools/wc98/gk_hold.py [variant ...] [--dry] [--only=walk|still] [--dirs=east,south]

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


def one(v, kind, face, dry=False, reseed=0):
    d = os.path.join(TAKE, "gk_hold_" + v, kind, face)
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


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")] or list(VARIANTS)
    op = dict(a[2:].split("=", 1) if "=" in a else (a[2:], "1") for a in sys.argv[1:] if a.startswith("--"))
    kinds = [op["only"]] if "only" in op else ["walk", "still"]
    faces = op["dirs"].split(",") if "dirs" in op else FACES
    jobs = [(v, k, f) for v in av for k in kinds for f in faces]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "15"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j, "dry" in op, int(op.get("seed", 0))) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
