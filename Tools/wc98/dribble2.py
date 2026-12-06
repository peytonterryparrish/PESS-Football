"""v0.18 candidates (behind -pfdribble2=a|b|c, off until the owner picks one): the close-control dribble with the arms coming
across the chest. Owner (2026-12-06): "When we're dribbling north, I don't like how the arms go out like that. We need the
arms going across the chest, not flailing to the left and to the right. Show me more dribbling animations where, north and
south, the hands are coming across".

  python -I Tools/wc98/dribble2.py dry [out_dir]          stick figures of every candidate in every facing (free)
  python -I Tools/wc98/dribble2.py draw [a b c] [--face=north,south] [--seed=N]   PixelLab, one job per candidate and facing

Today's dribble is dribble_close take 07 (approved_france.json). Its legs are kept exactly (the same gait options and the
same right-foot touch, "laces", so its 12 frames land and touch on the same frames and the ball stays in step); only the
arms change. Its arms were drawn "elbows a little out from his sides" (sb 22, cross -6: both upper arms held 20-28 degrees
out from the body all the way round the cycle, the back arm nearly straight, open 15). Each candidate holds the upper arms
in (sb below 0), bends the elbows (open 0-4, so the back arm does not straighten out) and swings each hand forward and in
across the front of the chest (cross 14-26: the arm coming forward is pulled in past the midline), like the round 6
"arms across the chest" runs (moves.py run_nat2):
  a  across the chest, relaxed     arm 34, el 95,  sb -4, cross 18, twist 10
  b  across the chest, stronger    arm 34, el 92,  sb -8, cross 24, twist 16 (the shoulders turn with the arms)
  c  compact, low across the belly arm 26, el 86,  sb -2, cross 14, twist 8
Drawn like every outfield take (Tools/wc98/generate.py: the France player base figure, 256 canvas, 128 px man, one
animate-with-skeleton-v3 job per facing, 12 looping frames), in all 8 facings (right-footed, so no facing is a mirror).
Output: ArtWork/wc98/takes/france/dribble2/<v>/<facing>/fNN.png, kps.json, meta.json. Finished facings are kept, never paid
for twice."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import moves as mv, generate as g

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "dribble2")
SRC = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "dribble_close", "07")
FACES = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
LEGS = ("stride", "lean", "knee", "heel", "air", "bob", "head", "hb", "roll", "_hi", "touch")
ARMS = {"a": dict(arm=34, el=95, open=2, sb=-4, cross=18, twist=10),
        "b": dict(arm=34, el=92, open=0, sb=-8, cross=24, twist=16),      # v1 (arm 42, el 102, sb -6): the forward hand rose to his face and
                                                                          # was drawn raised out to the side (south); kept in _rejects/b_v1
        "c": dict(arm=26, el=86, open=4, sb=-2, cross=14, twist=8)}
ARMW = {"a": "elbows bent and tucked in close to his sides, each hand swinging forward and across the front of his chest, a relaxed easy arm swing",
        "b": "elbows bent and tucked in close to his sides, each hand driving forward and across the front of his chest toward the middle at chest height, shoulders turning with every stride",
        "c": "compact arms, elbows bent and close to his body, hands carried low and swinging in across the front of his stomach"}
KIND = "running relaxed and upright with close control, small soft touches of the right foot, smooth natural strides, leaning slightly into each step"
TAIL = "his arms never swing out to the sides, natural human running form like a real athlete, relaxed shoulders, loose open hands, eyes down on his feet"


def opts(v):
    o0 = json.load(open(os.path.join(SRC, "meta.json")))["opts"]
    o = {k: o0[k] for k in LEGS if k in o0}
    o.update(ARMS[v]); return o


def frames(v): return mv.gaiter(12)(dict(opts(v)))


def words(v, face):
    w = "%s, %s, %s" % (KIND, ARMW[v], TAIL)
    return mv.clean_words(mv.face_words("dribble_close", face, w))


def dry(out):
    from PIL import Image
    os.makedirs(out, exist_ok=True)
    rows, lab = [], []
    old = json.load(open(os.path.join(SRC, "meta.json")))["opts"]
    for v in ["07"] + list(ARMS):
        fr = mv.gaiter(12)(dict(old)) if v == "07" else frames(v)
        for f in FACES:
            rows.append(g.stick(g.place("france", "player", fr, f)[2], 72)); lab.append("%s %s" % (v, f))
    o = Image.new("RGB", (max(r.width for r in rows), 72 * len(rows)))
    for j, r in enumerate(rows): o.paste(r, (0, 72 * j))
    o.save(os.path.join(out, "dribble2_dry.png")); json.dump(lab, open(os.path.join(out, "dribble2_dry.json"), "w"))
    print("dry", len(rows), "rows ->", out)


def one(v, face, seed=0):
    import plclient as pl
    d = os.path.join(OUT, v, face)
    if os.path.exists(d + "/meta.json"): return v, face, "kept"
    fr = frames(v); w = words(v, face)
    st, first, kps, off = g.place("france", "player", fr, face)
    sd = 1998 + 7 * 31 + 4400 + "abc".index(v) * 53 + FACES.index(face) * 7 + seed * 977
    for k in range(40):
        try:
            ims, _ = pl.pose_frames(st, first, kps, g.DESC["france"]["player"], w[:900], face, seed=sd, tag="v018_dribble2_%s_%s%s" % (v, face, "_s%d" % seed if seed else ""))
            break
        except RuntimeError as e:
            if "429" not in str(e) or k == 39: raise
            import time; time.sleep(30)
    ims = [pl.lone(im, 25) for im in ims][:len(kps)]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(cat="dribble2", role="player", label="Dribble, arms across the chest (%s)" % v, variant=v, frames=len(ims), loop=True, dt=.08, hold=None,
                   facing=face, words=w, opts=opts(v), offset=off, seed=seed, src="dribble_close/07 legs"), open(d + "/meta.json", "w"), indent=1)
    return v, face, len(ims)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]
    op = dict(a[2:].split("=", 1) if "=" in a else (a[2:], "1") for a in sys.argv[1:] if a.startswith("--"))
    if av and av[0] == "dry": dry(av[1] if len(av) > 1 else os.path.join(ROOT, "Saved", "dribble2")); sys.exit()
    vs = [a for a in av[1:] if a in ARMS] or list(ARMS)
    faces = op["face"].split(",") if "face" in op else FACES
    for v in vs:
        for f in faces: words(v, f)                         # every prompt checked before anything is paid for
    jobs = [(v, f, int(op.get("seed", 0))) for v in vs for f in faces]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
