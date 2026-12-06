"""v0.18 keeper candidates (off until the owner picks): a stronger overarm throw (-pfgkthrow2=a|b|c) and the keeper getting up
holding the ball after a diving save (-pfgkgetball=a|b|c).

  python -I Tools/wc98/gk_moves18.py dry [out_dir]                       stick figures (free)
  python -I Tools/wc98/gk_moves18.py draw [throw2|getball ...] [--view=front|back] [--only=a,b] [--seed=N]

Owner (2026-12-06): "The overhead throws of the goalkeepers can be more realistic and masculine looking", and a new move:
the keeper getting up holding the ball after a diving save.

Drawn exactly as the v0.17 keeper moves were (Tools/wc98/gk_moves.py, whose poses and helpers this reuses): the France keeper
base figure, one PixelLab animate-with-skeleton-v3 job per take and view (256 canvas, 128 px man, 15 skeleton frames
smoothed by Tools/wc98/generate.py, the 15th repeats and is dropped), front takes facing south-west (the far goal's keeper),
back takes facing north-east (the near goal's). The engine mirrors a take for the other side, as it does the dives. The
ball is never drawn: the game draws it at the glove anchors (Tools/coupe/gk_moves18_atlas.py).

The throw. v0.17's pick (gk_moves.py throw b) is a javelin arm with the shoulders turned the wrong way round (twist -30 at
the wind-up puts the right shoulder forward, poses.fk: rot_y), so the arm swings without the body behind it. A strong
overarm throw (a keeper's long throw, like a fast bowler): he takes the ball back behind his head in his right glove,
turns side-on (hips and shoulders: his left shoulder points at the target, the right one well back), his left arm points
at the target, a step onto his left foot, then hips, shoulders and arm whip through over the top and he lets go high in
front, the left arm pulled down to his hip, and follows through with the throwing arm down across his body and his right
leg coming through. The candidates:
  a  bowl: a straight arm swung back, up and over the top like a cricket bowler, one long stride
  b  javelin: elbow high, the ball cocked behind his head, the forearm whips through, one stride
  c  hop and bowl: a hop step onto the right foot, a long stride onto the left, a straight arm over the top, big follow-through

The get-up holding the ball. Drawn like the approved get-ups (moves.py gk_getup, c1_motion5.gk_getup): the move is posed
the other way round (standing with the ball held to his chest, lowering himself to the grass, never letting go) and the
drawings are reversed, so each take starts lying the way a dive ends and finishes standing with the ball at his chest.
Each candidate is drawn from the two ways the dives end: "high" (stretched out on his side, the high dives' end) and
"low" (curled on his side round the ball, the low dives' end); the game starts the one whose first frame lies the way his
dive ended.
  a  one knee: sits up on his hip, onto his right knee, rises off his left foot
  b  both knees: rolls forward onto his knees, kneels up tall with the ball, plants a foot, stands
  c  quick: sits up, tucks into a squat, springs up

Output: ArtWork/wc98/takes/france/gk_moves18/<move>_<v>[_<end>]/<front|back>/fNN.png, kps.json, meta.json. Finished takes
are kept, never paid for twice."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import generate as g, gk_moves as gm
import c1_motion3 as m3, c1_motion5 as m5

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_moves18")
seq, M, STAND, HOLD, HUG = m3.seq, gm.M, gm.STAND, gm.HOLD, gm.HUG


# ------------------------------------------------------------------ 1 gk_throw2: a strong overarm throw
# poses.fk: yaw / twist > 0 turn his right side back (side-on, left shoulder to the target); sh lifts an arm forward
# (180 = straight up), shabd lifts it out to his side (in the shoulders' plane: side-on, that plane is the target line)
def throw2(kind):
    # the throwing (right) arm: cocked, coming over, released, followed through
    if kind == "javelin":
        arm = [dict(r_sh=96, r_el=104, r_shabd=34),                  # ball up by his right ear
               dict(r_sh=150, r_el=118, r_shabd=42),                 # elbow high, the ball cocked behind his head
               dict(r_sh=146, r_el=126, r_shabd=46),                 # elbow leads, the forearm laid right back
               dict(r_sh=172, r_el=12, r_shabd=14),                  # whipped through, let go high in front
               dict(r_sh=70, r_el=18, r_shabd=-34),                  # down across his body
               dict(r_sh=28, r_el=28, r_shabd=-12)]
    else:   # the bowl: a straight arm back behind him, up over the top
        arm = [dict(r_sh=18, r_el=26, r_shabd=46),                   # the ball taken down and back from his chest
               dict(r_sh=-12, r_el=8, r_shabd=96),                   # straight arm stretched back away from the target
               dict(r_sh=10, r_el=8, r_shabd=158),                   # coming up high behind his head
               dict(r_sh=166, r_el=6, r_shabd=12),                   # over the top, let go high in front
               dict(r_sh=64, r_el=14, r_shabd=-30),                  # down across his body
               dict(r_sh=26, r_el=26, r_shabd=-10)]
    POINT = dict(l_sh=24, l_el=10, l_shabd=98)                       # the left arm pointing out at the target (side-on)
    PULL = dict(l_sh=-14, l_el=82, l_shabd=26)                       # pulled down hard to his left hip
    hop = kind == "hop"
    s = .5 if hop else .32                                           # the stride onto the left foot (m)
    p = [(0, dict(STAND, **HOLD))]
    if hop:   # a hop step: up off the left foot, onto the right, turning side-on
        p += [(2, dict(lean=4, yaw=20, twist=14, r_hip=24, r_knee=20, l_hip=-10, l_knee=34, fwd=.06, **arm[0], **dict(l_sh=44, l_el=70, l_shabd=10))),
              (2, dict(lean=-2, yaw=40, twist=26, air=.06, r_hip=10, r_knee=30, l_hip=26, l_knee=40, fwd=.2, **arm[0], **dict(l_sh=40, l_el=40, l_shabd=50)))]
    else:
        p += [(2, dict(lean=-2, yaw=24, twist=16, r_hip=4, r_knee=14, l_hip=6, l_knee=10, **arm[0], **dict(l_sh=50, l_el=60, l_shabd=20)))]
    f0 = .24 if hop else 0.
    p += [(2, dict(lean=-12, yaw=46, twist=36, r_hip=-6, r_knee=26, l_hip=34, l_knee=24, l_abd=10, fwd=f0 + s * .3, **arm[1], **POINT)),   # cocked, side-on, leaning back, left leg reaching
          (2, dict(lean=-6, yaw=36, twist=24, r_hip=-22, r_knee=30, l_hip=38, l_knee=16, l_abd=10, fwd=f0 + s * .8, **arm[2], **dict(POINT, l_sh=18, l_shabd=84))),   # left foot plants, hips start round
          (1, M(dict(lean=18, yaw=6, twist=-18, r_hip=-30, r_knee=36, l_hip=30, l_knee=18, fwd=f0 + s, **arm[3], **PULL), ev=1)),   # whip through: let go high in front
          (2, dict(lean=34, yaw=-6, twist=-36, head=-10, r_hip=-26, r_knee=78, l_hip=36, l_knee=26, fwd=f0 + s + .06, **arm[4], **dict(l_sh=-30, l_el=60, l_shabd=30))),   # bent over the front leg, back heel up
          (2, dict(lean=22, yaw=-4, twist=-20, r_hip=30, r_knee=34, l_hip=6, l_knee=20, fwd=f0 + s + .26, **arm[5], **dict(l_sh=0, l_el=40, l_shabd=20))),   # the right leg comes through
          (3, dict(STAND, fwd=f0 + s + .36))]
    return seq(p, 15)
def throw2_a(v): return throw2("bowl")
def throw2_b(v): return throw2("javelin")
def throw2_c(v): return throw2("hop")


# ------------------------------------------------------------------ 2 gk_getball: up off the grass holding the ball
CLUTCH = dict(r_sh=36, l_sh=36, r_el=118, l_el=118, r_shabd=-8, l_shabd=-8)      # the ball hugged to his chest, both forearms round it
LIE = {"high": dict(roll=90, side=.8, free=1, lean=4, r_hip=18, r_knee=26, l_hip=26, l_knee=38, head=-4, **CLUTCH),   # stretched out on his side
       "low": dict(roll=90, side=.8, free=1, lean=30, r_hip=60, r_knee=94, l_hip=56, l_knee=90, head=10, **CLUTCH)}    # curled on his side round it
UP = dict(STAND, **HUG)


def getball(kind, end):
    p = [(0, LIE[end])]
    if kind == "a":     # sits up on his hip, onto his right knee, rises off his left foot
        p += [(2, dict(roll=58, side=.75, free=1, lean=12, r_hip=56, r_knee=96, l_hip=50, l_knee=86, head=6, **CLUTCH)),
              (2, dict(roll=22, side=.66, free=1, lean=16, r_hip=4, r_knee=104, l_hip=74, l_knee=92, head=8, **CLUTCH)),
              (2, dict(roll=6, side=.6, free=1, lean=12, r_hip=-4, r_knee=98, l_hip=80, l_knee=88, head=6, **CLUTCH)),
              (2, dict(side=.55, lean=18, r_hip=34, r_knee=62, l_hip=44, l_knee=52, head=6, **CLUTCH)),
              (2, dict(UP, side=.5)), (2, dict(UP, side=.5))]
    elif kind == "b":   # rolls forward onto his knees, kneels up tall, plants his right foot, stands
        p += [(2, dict(roll=48, pitch=28, side=.75, free=1, lean=56, r_hip=88, r_knee=100, l_hip=84, l_knee=100, head=6, **CLUTCH)),
              (2, dict(roll=8, side=.66, free=1, lean=30, r_hip=60, r_knee=104, l_hip=60, l_knee=104, head=10, **CLUTCH)),
              (2, dict(side=.6, free=1, lean=4, r_hip=2, r_knee=96, l_hip=2, l_knee=96, head=4, **CLUTCH)),
              (2, dict(side=.56, free=1, lean=10, r_hip=78, r_knee=86, l_hip=-2, l_knee=98, head=4, **CLUTCH)),
              (2, dict(side=.52, lean=16, r_hip=40, r_knee=48, l_hip=30, l_knee=56, head=4, **CLUTCH)),
              (2, dict(UP, side=.5))]
    else:               # sits up, tucks into a squat, springs up
        p += [(2, dict(roll=56, side=.74, free=1, lean=16, r_hip=70, r_knee=104, l_hip=64, l_knee=100, head=8, **CLUTCH)),
              (2, dict(roll=14, side=.64, free=1, lean=36, r_hip=100, r_knee=124, l_hip=98, l_knee=122, head=6, **CLUTCH)),
              (1, dict(side=.58, free=1, lean=34, r_hip=96, r_knee=118, l_hip=96, l_knee=118, head=4, **CLUTCH)),
              (2, dict(side=.54, lean=12, air=.03, r_hip=28, r_knee=36, l_hip=28, l_knee=36, head=2, **CLUTCH)),
              (2, dict(UP, side=.5)), (1, dict(UP, side=.5))]
    return seq(p, 15)[::-1]        # posed standing -> lying for the drawing; the drawings are reversed back


W_CLUTCH = "both forearms wrapped round something round held tight against his chest the whole time, never letting go"
LIEW = {"high": "and ends lying stretched out on his side on the grass", "low": "and ends lying curled up on his side on the grass"}
MOVES = {
 "gk_throw2": {"a": (throw2_a, "right", "strong athletic man in gloves making a long powerful overarm throw like a fast bowler: holding something round in his right glove, he turns side-on with his left shoulder toward the target and his left arm pointing out ahead, his straight right arm swings back behind him and right up over the top of his head with his whole body driving through, one long stride onto his left foot, lets go high in front of him, then follows through hard with his right arm down across his body and his right leg coming through, powerful and athletic"),
               "b": (throw2_b, "right", "strong athletic man in gloves making a long powerful overarm throw: holding something round in his right glove, he turns side-on with his left shoulder toward the target and his left arm pointing out ahead, cocks the right arm with the elbow up high and the glove back behind his head, steps onto his left foot, then his hips, shoulders and arm whip through and he lets go high in front of him, follows through hard with his right arm down across his body, powerful and athletic"),
               "c": (throw2_c, "right", "strong athletic man in gloves making a long powerful overarm throw: holding something round in his right glove, a quick hop step to turn side-on, left arm pointing at the target, a long stride onto his left foot, his straight right arm swings back and right up over the top of his head with his whole body driving through, lets go high in front, then a big follow-through, right arm down across his body and his right leg swinging through, powerful and athletic")},
 "gk_getball": {"a": (getball, "both", "man in gloves lowering himself to the grass: from standing he sinks onto his right knee, sits down on his hip %s, " + W_CLUTCH),
                "b": (getball, "both", "man in gloves lowering himself to the grass: from standing he drops onto both knees, kneels up tall, then rolls forward and onto his side %s, " + W_CLUTCH),
                "c": (getball, "both", "man in gloves lowering himself to the grass: from standing he squats down low on his heels, sits back on the grass %s, " + W_CLUTCH)},
}
ENDS = {"gk_throw2": [None], "gk_getball": ["high", "low"]}
REVERSED = {"gk_getball"}


def build(move, v, end):
    fn, hand, words = MOVES[move][v]
    raw = fn(v, end) if move == "gk_getball" else fn({})
    fr, hold = g.smooth(raw, 14)
    fr, mk = gm.markers(fr)
    if end: words = words % LIEW[end]
    return fr + [dict(fr[-1])], hold, mk, hand, words


def tdir(move, v, end, view): return os.path.join(OUT, "%s_%s%s" % (move, v, "_" + end if end else ""), view)


def one(move, v, end, view, dry=False, reseed=0):
    import plclient as pl
    d = tdir(move, v, end, view)
    if os.path.exists(d + "/meta.json") and not dry: return move, v, end, view, "kept"
    frames, hold, mk, hand, words = build(move, v, end)
    face = gm.FACE[view]
    st, first, kps, off = g.place("france", "keeper", frames, face)
    words = (gm.FRONTW if view == "front" else gm.BACKW) + gm.REAL + words + ", alone on the grass"
    for x in gm.BAD: assert x not in " " + words.lower() + " ", (x, words)
    if dry:
        os.makedirs(os.path.join(OUT, "_dry"), exist_ok=True)
        g.stick([first] + kps, 96).save(os.path.join(OUT, "_dry", "%s_%s%s_%s.png" % (move, v, "_" + end if end else "", view)))
        return move, v, end, view, "dry", mk
    seed = 1998 + 181 + sum(map(ord, move)) * 3 + ord(v) * 7 + (0 if view == "front" else 500) + (0 if end != "low" else 250) + reseed * 977
    tag = "v018_gkmoves_%s_%s%s_%s%s" % (move, v, "_" + end if end else "", view, "_s%d" % reseed if reseed else "")
    for k in range(40):
        try:
            ims, _ = pl.pose_frames(st, first, kps, gm.DESC, words[:900], face, seed=seed, tag=tag)
            break
        except RuntimeError as e:
            if "429" not in str(e) or k == 39: raise
            import time; time.sleep(30)
    ims = [pl.lone(im, 25) for im in ims][:len(kps)]
    ims, kps = ims[:14], kps[:14]
    if move in REVERSED: ims, kps, hold = ims[::-1], kps[::-1], hold[:14][::-1]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    ev = mk.get("ev", -1)
    json.dump(dict(move=move, variant=v, end=end, view=view, facing=face, frames=len(ims), loop=False, dt=.06 if move == "gk_throw2" else .07, hold=hold,
                   ev=ev, drop=mk.get("drop", -1), hand=hand, words=words, offset=off, seed=seed, reseed=reseed, reversed=move in REVERSED),
              open(d + "/meta.json", "w"), indent=1)
    return move, v, end, view, len(ims)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]
    op = dict(a[2:].split("=", 1) if "=" in a else (a[2:], "1") for a in sys.argv[1:] if a.startswith("--"))
    cmd = av[0] if av else "dry"
    mvs = ["gk_" + a if not a.startswith("gk_") else a for a in av[1:]] or list(MOVES)
    views = [op["view"]] if "view" in op else ["front", "back"]
    vs = op["only"].split(",") if "only" in op else ["a", "b", "c"]
    ends = op["end"].split(",") if "end" in op else None
    jobs = [(m, v, e, w) for m in mvs for v in vs for e in ENDS[m] if ends is None or e in ends for w in views]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j, cmd == "dry", int(op.get("seed", 0))) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
