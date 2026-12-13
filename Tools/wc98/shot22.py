"""v0.21.3 (switches shot22, stopgo22): the shots drawn again in all eight facings, and the steps between standing and running.

  python Tools/wc98/shot22.py dry                          stick figures (free)
  python Tools/wc98/shot22.py draw [power place snap go stop] [--face=east,south] [--seed=N]

Owner (2026-12-12): "better shooting and running animations, more fluid changes between movements". The old "shot" take was drawn in five
facings only (a shot straight up or down the screen borrowed the next one) and held its backswing for two drawings. Here one strike is
one smooth movement, and it starts and ends in the new run (run22.py): drawing 0 is the run's own flight before the left foot lands (gait .45)
and drawing 12 the same point of the stride again, so the run goes into the shot and out of it without a jump.
  power  laces, full backswing, high follow-through, hops onto the kicking foot and runs on        drawing 5 = the strike
  place  side of the foot, hip open, short swing, passes it in                                      drawing 5
  snap   low and quick, short backlift, body over it (the first-time shot)                          drawing 5
  go     from standing into the run: leans, drives off, two short steps, ends at gait .95
  stop   from gait .95: digs his heels in, two short braking steps, ends standing
Output: ArtWork/wc98/takes/france/shot22/<take>/<facing>/fNN.png, kps.json, meta.json; finished facings are kept."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
from scipy.interpolate import PchipInterpolator
from poses import NEUTRAL
import moves as mv, generate as g

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "shot22"); N = 13
FACES = ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
K = lambda f, **k: (f, k)
IN = K(0, lean=10, twist=10, r_hip=-25, r_knee=48, l_hip=42, l_knee=24, r_sh=26, l_sh=-38, r_el=100, l_el=84, r_shabd=4, l_shabd=10, air=.04, head=-5)
OUT_ = [K(9.4, lean=13, roll=-2, twist=12, r_hip=26, r_knee=24, l_hip=-24, l_knee=62, r_sh=-18, l_sh=24, r_el=70, l_el=64, r_shabd=20, l_shabd=32, head=-2),
        K(10.6, lean=11, twist=2, r_hip=2, r_knee=34, l_hip=14, l_knee=98, r_sh=-12, l_sh=4, r_el=88, l_el=84, r_shabd=10, l_shabd=14, head=-5), IN and (12, dict(IN[1]))]
T = dict(
    power=dict(ev=5, keys=[IN, K(1, lean=5, roll=-7, twist=-16, l_hip=32, l_knee=16, r_hip=-38, r_knee=82, r_sh=-16, l_sh=16, l_shabd=66, r_shabd=26, l_el=30, r_el=50),
        K(2, lean=3, roll=-11, twist=-26, l_hip=20, l_knee=26, r_hip=-46, r_knee=114, r_sh=-28, l_sh=28, l_shabd=86, r_shabd=34, l_el=18, r_el=36), K(3, lean=7, roll=-13, twist=-16, l_hip=12, l_knee=31, r_hip=-22, r_knee=112, r_sh=-26, l_sh=30, l_shabd=86, r_shabd=36, l_el=16, r_el=34, head=6),
        K(4, lean=12, roll=-13, twist=0, l_hip=6, l_knee=28, r_hip=10, r_knee=74, r_sh=-20, l_sh=32, l_shabd=82, r_shabd=36, l_el=16, r_el=34, head=10), K(5, lean=12, roll=-12, twist=14, l_hip=2, l_knee=20, r_hip=34, r_knee=18, r_sh=-16, l_sh=34, l_shabd=78, r_shabd=36, l_el=18, r_el=34, head=10),
        K(6, lean=9, roll=-10, twist=25, l_hip=-3, l_knee=13, r_hip=66, r_knee=6, r_abd=-6, r_sh=-22, l_sh=36, l_shabd=70, r_shabd=38, l_el=20, r_el=34, air=.02, head=4), K(7, lean=5, roll=-8, twist=32, l_hip=-8, l_knee=15, r_hip=88, r_knee=14, r_abd=-12, r_sh=-30, l_sh=38, l_shabd=60, r_shabd=40, l_el=26, r_el=36, air=.07),
        K(8.2, lean=10, roll=-5, twist=24, l_hip=-15, l_knee=34, r_hip=56, r_knee=24, r_abd=-6, r_sh=-26, l_sh=34, l_shabd=46, r_shabd=30, l_el=44, r_el=50, air=.06)] + OUT_,
        words="running, plants his left foot and swings his right leg powerfully straight through, full backswing with the heel up behind him, left arm flung out for balance, high follow-through, hops onto his right foot and runs on"),
    place=dict(ev=5, keys=[IN, K(1, lean=7, roll=-5, twist=-12, l_hip=30, l_knee=18, r_hip=-24, r_knee=62, r_abd=8, r_sh=-10, l_sh=12, l_shabd=48, r_shabd=24, l_el=40, r_el=56),
        K(2, lean=6, roll=-8, twist=-20, l_hip=19, l_knee=28, r_hip=-30, r_knee=80, r_abd=16, r_sh=-20, l_sh=22, l_shabd=62, r_shabd=30, l_el=28, r_el=46), K(3, lean=8, roll=-9, twist=-12, l_hip=12, l_knee=30, r_hip=-8, r_knee=66, r_abd=22, r_sh=-20, l_sh=24, l_shabd=62, r_shabd=32, l_el=26, r_el=44, head=8),
        K(4, lean=10, roll=-9, twist=0, l_hip=7, l_knee=26, r_hip=14, r_knee=40, r_abd=24, r_sh=-16, l_sh=26, l_shabd=60, r_shabd=32, l_el=26, r_el=44, head=12), K(5, lean=9, roll=-8, twist=10, l_hip=3, l_knee=20, r_hip=30, r_knee=22, r_abd=18, r_sh=-14, l_sh=28, l_shabd=56, r_shabd=32, l_el=28, r_el=44, head=10),
        K(6, lean=7, roll=-6, twist=18, l_hip=-1, l_knee=15, r_hip=48, r_knee=16, r_abd=6, r_sh=-16, l_sh=28, l_shabd=50, r_shabd=32, l_el=32, r_el=44, head=4), K(7, lean=6, roll=-4, twist=24, l_hip=-5, l_knee=15, r_hip=58, r_knee=22, r_abd=-6, r_sh=-20, l_sh=28, l_shabd=44, r_shabd=30, l_el=38, r_el=48, air=.02),
        K(8.2, lean=9, roll=-3, twist=20, l_hip=-12, l_knee=32, r_hip=44, r_knee=26, r_abd=-4, r_sh=-20, l_sh=28, l_shabd=38, r_shabd=26, l_el=48, r_el=56, air=.03)] + OUT_,
        words="running, plants his left foot, turns his right foot and hip out and swings the inside of his right foot smoothly through at ground height, short controlled swing, arms out for balance, steps onto his right foot and runs on"),
    snap=dict(ev=5, keys=[IN, K(1, lean=10, roll=-5, twist=-10, l_hip=32, l_knee=20, r_hip=-26, r_knee=66, r_sh=-8, l_sh=8, l_shabd=44, r_shabd=24, l_el=44, r_el=60),
        K(2, lean=11, roll=-8, twist=-18, l_hip=21, l_knee=32, r_hip=-32, r_knee=98, r_sh=-18, l_sh=18, l_shabd=62, r_shabd=30, l_el=30, r_el=48), K(3, lean=14, roll=-9, twist=-10, l_hip=14, l_knee=36, r_hip=-10, r_knee=94, r_sh=-18, l_sh=22, l_shabd=64, r_shabd=32, l_el=28, r_el=46, head=8),
        K(4, lean=17, roll=-9, twist=2, l_hip=9, l_knee=33, r_hip=16, r_knee=60, r_sh=-16, l_sh=24, l_shabd=62, r_shabd=32, l_el=28, r_el=46, head=12), K(5, lean=17, roll=-8, twist=12, l_hip=4, l_knee=26, r_hip=33, r_knee=20, r_sh=-14, l_sh=26, l_shabd=58, r_shabd=32, l_el=30, r_el=46, head=10),
        K(6, lean=14, roll=-7, twist=20, l_hip=0, l_knee=18, r_hip=52, r_knee=10, r_abd=-6, r_sh=-18, l_sh=28, l_shabd=52, r_shabd=32, l_el=34, r_el=46, head=2), K(7, lean=12, roll=-5, twist=26, l_hip=-5, l_knee=18, r_hip=60, r_knee=18, r_abd=-12, r_sh=-22, l_sh=28, l_shabd=46, r_shabd=30, l_el=40, r_el=50, air=.03),
        K(8.2, lean=12, roll=-3, twist=20, l_hip=-13, l_knee=36, r_hip=44, r_knee=26, r_abd=-6, r_sh=-20, l_sh=28, l_shabd=38, r_shabd=26, l_el=50, r_el=58, air=.04)] + OUT_,
        words="running, body leaning well forward, plants his left foot and snaps his right leg through low and fast with a short backlift, arms out for balance, low punchy follow-through across his body, steps onto his right foot and runs on"),
    go=dict(ev=-1, keys=[K(0, lean=6, l_hip=12, l_knee=22, r_hip=4, r_knee=16, r_sh=6, l_sh=6, r_el=40, l_el=40, r_shabd=12, l_shabd=12), K(2, lean=17, twist=8, l_hip=40, l_knee=62, r_hip=0, r_knee=26, r_sh=22, l_sh=-24, r_el=76, l_el=66, r_shabd=8, l_shabd=14, head=-8),
        K(4, lean=23, twist=10, l_hip=56, l_knee=70, r_hip=-26, r_knee=14, r_sh=30, l_sh=-40, r_el=96, l_el=80, r_shabd=4, l_shabd=12, head=-13), K(5.4, lean=22, twist=9, l_hip=30, l_knee=32, r_hip=-28, r_knee=52, r_sh=24, l_sh=-34, r_el=98, l_el=82, r_shabd=4, l_shabd=12, head=-13),
        K(7, lean=20, twist=0, l_hip=8, l_knee=34, r_hip=14, r_knee=104, r_sh=-4, l_sh=-8, r_el=94, l_el=92, r_shabd=8, l_shabd=8, head=-12), K(9, lean=18, twist=-10, l_hip=-24, l_knee=12, r_hip=58, r_knee=78, r_sh=-38, l_sh=28, r_el=84, l_el=100, r_shabd=12, l_shabd=3, head=-11),
        K(10.6, lean=14, twist=-11, l_hip=-27, l_knee=34, r_hip=50, r_knee=36, r_sh=-42, l_sh=30, r_el=82, l_el=104, r_shabd=11, l_shabd=3, air=.05, head=-8), K(12, lean=10, twist=-12, l_hip=-18, l_knee=62, r_hip=40, r_knee=16, r_sh=-43, l_sh=30, r_el=82, l_el=106, r_shabd=11, l_shabd=3, air=.02, head=-5)],
        words="standing relaxed, then leans forward and pushes off hard into a run, the first steps short and powerful, arms driving, body low at first and rising as he gathers pace"),
    stop=dict(ev=-1, keys=[K(0, lean=9, twist=-12, l_hip=-20, l_knee=58, r_hip=44, r_knee=20, r_sh=-40, l_sh=28, r_el=82, l_el=104, r_shabd=12, l_shabd=6, air=.03, head=-5), K(2, lean=-5, twist=-8, l_hip=-14, l_knee=56, r_hip=40, r_knee=14, r_sh=-20, l_sh=22, r_el=56, l_el=66, r_shabd=34, l_shabd=34, head=4),
        K(4, lean=-4, twist=0, l_hip=12, l_knee=74, r_hip=32, r_knee=52, r_sh=-2, l_sh=8, r_el=44, l_el=46, r_shabd=42, l_shabd=42, head=4), K(6, lean=-5, twist=7, l_hip=40, l_knee=20, r_hip=10, r_knee=46, r_sh=14, l_sh=-8, r_el=44, l_el=40, r_shabd=40, l_shabd=40, head=4),
        K(8, lean=2, twist=4, l_hip=32, l_knee=50, r_hip=16, r_knee=64, r_sh=10, l_sh=0, r_el=44, l_el=42, r_shabd=32, l_shabd=32, head=0), K(10, lean=9, l_hip=22, l_knee=38, r_hip=18, r_knee=40, r_sh=8, l_sh=6, r_el=42, l_el=42, r_shabd=20, l_shabd=20), K(12, lean=6, l_hip=12, l_knee=22, r_hip=4, r_knee=16, r_sh=6, l_sh=6, r_el=40, l_el=40, r_shabd=12, l_shabd=12)],
        words="running, then brakes sharply: leans back, digs his heels into the grass one after the other with bent knees, arms out for balance, sinks and comes to a standstill in a relaxed stance"),
    # v0.21.4 (switch pass22): the passes, the volley and the first touch, the same way
    **{"pass": dict(ev=5, keys=[IN, K(1, lean=9, roll=-4, twist=-8, l_hip=30, l_knee=20, r_hip=-20, r_knee=50, r_abd=8, r_sh=-6, l_sh=8, l_shabd=34, r_shabd=20, l_el=50, r_el=62),
        K(2, lean=10, roll=-6, twist=-14, l_hip=20, l_knee=30, r_hip=-24, r_knee=64, r_abd=15, r_sh=-12, l_sh=14, l_shabd=44, r_shabd=24, l_el=40, r_el=54, head=10), K(3, lean=12, roll=-7, twist=-8, l_hip=14, l_knee=33, r_hip=-6, r_knee=52, r_abd=20, r_sh=-12, l_sh=16, l_shabd=46, r_shabd=26, l_el=38, r_el=52, head=14),
        K(4, lean=12, roll=-7, twist=0, l_hip=9, l_knee=30, r_hip=10, r_knee=34, r_abd=22, r_sh=-10, l_sh=18, l_shabd=44, r_shabd=26, l_el=38, r_el=52, head=14), K(5, lean=11, roll=-6, twist=8, l_hip=5, l_knee=24, r_hip=24, r_knee=20, r_abd=17, r_sh=-8, l_sh=18, l_shabd=42, r_shabd=26, l_el=40, r_el=52, head=10),
        K(6, lean=10, roll=-5, twist=14, l_hip=0, l_knee=20, r_hip=35, r_knee=16, r_abd=8, r_sh=-10, l_sh=20, l_shabd=38, r_shabd=26, l_el=44, r_el=54, head=4), K(7, lean=9, roll=-4, twist=18, l_hip=-6, l_knee=20, r_hip=40, r_knee=20, r_sh=-14, l_sh=22, l_shabd=34, r_shabd=24, l_el=48, r_el=56),
        K(8.2, lean=11, roll=-3, twist=17, l_hip=-14, l_knee=36, r_hip=36, r_knee=24, r_sh=-18, l_sh=24, l_shabd=32, r_shabd=22, l_el=54, r_el=60, air=.01)] + OUT_,
        words="running, plants his left foot, opens his right hip and pushes the inside of his right foot smoothly through low along the grass, short calm swing, eyes down, then steps onto his right foot and runs on"),
       "long": dict(ev=5, keys=[IN, K(1, lean=2, roll=-9, twist=-18, l_hip=34, l_knee=14, r_hip=-34, r_knee=74, r_abd=8, r_sh=-18, l_sh=18, l_shabd=72, r_shabd=30, l_el=26, r_el=44),
        K(2, lean=-2, roll=-14, twist=-28, l_hip=24, l_knee=22, r_hip=-44, r_knee=104, r_abd=12, r_sh=-30, l_sh=30, l_shabd=92, r_shabd=38, l_el=14, r_el=32), K(3, lean=0, roll=-17, twist=-18, l_hip=16, l_knee=27, r_hip=-22, r_knee=100, r_abd=16, r_sh=-28, l_sh=32, l_shabd=92, r_shabd=40, l_el=12, r_el=30, head=10),
        K(4, lean=-1, roll=-17, twist=-2, l_hip=9, l_knee=24, r_hip=10, r_knee=64, r_abd=16, r_sh=-22, l_sh=34, l_shabd=88, r_shabd=40, l_el=12, r_el=30, head=14), K(5, lean=-4, roll=-16, twist=14, l_hip=4, l_knee=16, r_hip=32, r_knee=14, r_abd=12, r_sh=-18, l_sh=36, l_shabd=84, r_shabd=40, l_el=14, r_el=30, head=14),
        K(6, lean=-7, roll=-13, twist=26, l_hip=0, l_knee=10, r_hip=68, r_knee=4, r_sh=-24, l_sh=38, l_shabd=76, r_shabd=42, l_el=18, r_el=32, air=.02, head=6), K(7, lean=-6, roll=-10, twist=34, l_hip=-5, l_knee=12, r_hip=92, r_knee=10, r_abd=-10, r_sh=-32, l_sh=40, l_shabd=66, r_shabd=42, l_el=24, r_el=34, air=.05),
        K(8.2, lean=4, roll=-6, twist=26, l_hip=-14, l_knee=32, r_hip=58, r_knee=22, r_abd=-6, r_sh=-26, l_sh=34, l_shabd=48, r_shabd=32, l_el=42, r_el=48, air=.05)] + OUT_,
        words="running, plants his left foot, leans back and to the left and sweeps his right leg through in a long powerful arc, left arm flung wide, high follow-through across his body, then runs on"),
       "volley": dict(ev=5, keys=[IN, K(1, lean=2, roll=-8, twist=-14, l_hip=24, l_knee=20, r_hip=-12, r_knee=82, r_abd=18, r_sh=-12, l_sh=14, l_shabd=66, r_shabd=40, l_el=30, r_el=44),
        K(2, lean=-4, roll=-18, twist=-26, l_hip=16, l_knee=24, r_hip=14, r_knee=104, r_abd=32, r_sh=-24, l_sh=22, l_shabd=86, r_shabd=54, l_el=18, r_el=32), K(3, lean=-7, roll=-23, twist=-16, l_hip=10, l_knee=24, r_hip=38, r_knee=98, r_abd=36, r_sh=-24, l_sh=26, l_shabd=90, r_shabd=58, l_el=14, r_el=28, head=8),
        K(4, lean=-9, roll=-24, twist=0, l_hip=6, l_knee=20, r_hip=60, r_knee=58, r_abd=32, r_sh=-20, l_sh=28, l_shabd=88, r_shabd=58, l_el=14, r_el=28, head=10), K(5, lean=-9, roll=-22, twist=16, l_hip=2, l_knee=14, r_hip=76, r_knee=14, r_abd=24, r_sh=-18, l_sh=30, l_shabd=82, r_shabd=56, l_el=16, r_el=30, head=10),
        K(6, lean=-6, roll=-18, twist=28, l_hip=-2, l_knee=12, r_hip=88, r_knee=8, r_abd=6, r_sh=-24, l_sh=32, l_shabd=74, r_shabd=50, l_el=22, r_el=34, air=.03, head=4), K(7, lean=0, roll=-11, twist=34, l_hip=-6, l_knee=18, r_hip=76, r_knee=24, r_abd=-10, r_sh=-28, l_sh=34, l_shabd=60, r_shabd=40, l_el=30, r_el=40, air=.05),
        K(8.2, lean=7, roll=-5, twist=24, l_hip=-14, l_knee=34, r_hip=50, r_knee=28, r_abd=-4, r_sh=-24, l_sh=32, l_shabd=46, r_shabd=32, l_el=44, r_el=50, air=.04)] + OUT_,
        words="plants his left foot, leans away to the left, lifts his right knee high and whips his right leg straight through at waist height, both arms spread wide, lands on his right foot and runs on"),
       "trap": dict(ev=3, keys=[IN, K(1, lean=4, roll=-4, l_hip=24, l_knee=24, r_hip=14, r_knee=44, r_abd=12, r_sh=-4, l_sh=6, l_shabd=40, r_shabd=34, l_el=40, r_el=44, head=6), K(2, lean=1, roll=-6, l_hip=14, l_knee=26, r_hip=38, r_knee=30, r_abd=20, r_sh=-4, l_sh=8, l_shabd=50, r_shabd=42, l_el=32, r_el=36, head=12),
        K(3, lean=2, roll=-7, twist=4, l_hip=9, l_knee=28, r_hip=42, r_knee=26, r_abd=22, r_sh=-4, l_sh=8, l_shabd=52, r_shabd=44, l_el=30, r_el=34, head=16), K(4, lean=7, roll=-6, l_hip=10, l_knee=34, r_hip=24, r_knee=42, r_abd=18, r_sh=-2, l_sh=6, l_shabd=46, r_shabd=40, l_el=36, r_el=40, head=16),
        K(5.4, lean=12, roll=-3, twist=-4, l_hip=12, l_knee=34, r_hip=4, r_knee=48, r_abd=8, l_sh=2, l_shabd=34, r_shabd=30, l_el=46, r_el=50, head=12), K(7, lean=14, twist=-8, l_hip=-4, l_knee=24, r_hip=32, r_knee=42, r_sh=-18, l_sh=14, l_shabd=22, r_shabd=20, l_el=62, r_el=64, head=4)] + OUT_,
        words="running, reaches his right foot out low in front of him, then draws that foot softly back under him, knees soft, arms out for balance, eyes down on the grass, then steps forward and runs on"),
       # v0.21.5 (switch head22): the header: up off his left foot, back arched, the forehead snapped through it, down and on
       "head": dict(ev=5, keys=[IN, K(1.2, lean=15, l_hip=52, l_knee=70, r_hip=6, r_knee=72, r_sh=-34, l_sh=-38, r_el=44, l_el=44, r_shabd=14, l_shabd=14, head=-10), K(2.3, lean=2, l_hip=4, l_knee=12, r_hip=62, r_knee=86, r_sh=52, l_sh=40, r_el=70, l_el=66, r_shabd=30, l_shabd=30, air=.08, head=-14),
        K(3.7, lean=-17, l_hip=-24, l_knee=58, r_hip=4, r_knee=72, r_sh=34, l_sh=34, r_el=50, l_el=50, r_shabd=62, l_shabd=62, air=.36, head=-20), K(5, lean=13, l_hip=16, l_knee=44, r_hip=26, r_knee=50, r_sh=-16, l_sh=-16, r_el=56, l_el=56, r_shabd=46, l_shabd=46, air=.44, head=8),
        K(6.2, lean=30, l_hip=34, l_knee=40, r_hip=40, r_knee=40, r_sh=-30, l_sh=-30, r_el=50, l_el=50, r_shabd=40, l_shabd=40, air=.3, head=20), K(7.8, lean=17, l_hip=40, l_knee=52, r_hip=8, r_knee=44, r_sh=-6, l_sh=-10, r_el=54, l_el=54, r_shabd=34, l_shabd=36, air=.02, head=4)] + OUT_,
        words="running, springs up off his left foot high into the air, arches his back in the air with his chest pushed out and both arms spread, then whips his whole upper body and forehead forward and down, lands on both feet with soft knees and runs on")})


def frames(t):
    ks = T[t]["keys"]; names = sorted({k for _, p in ks for k in p}); fs = [f for f, _ in ks]; o = []
    cur = {k: PchipInterpolator(fs, [p.get(k, NEUTRAL.get(k, 0)) for _, p in ks]) for k in names}
    return [{k: float(cur[k](i)) for k in names} for i in range(N)]


def words(t, face): return mv.clean_words(mv.face_words("shoot_hop" if T[t]["ev"] > 0 else "run_nat", face, T[t]["words"] + ", natural human movement like a real athlete, alone on the grass, empty hands"))


def one(t, face, seed=0):
    import plclient as pl, time
    d = os.path.join(OUT, t, face) + ("_s%d" % seed if seed else "")
    if os.path.exists(d + "/meta.json"): return t, face, "kept"
    fr = frames(t); w = words(t, face); st, first, kps, off = g.place("france", "player", fr, face); idx = [0, 1, 2, 3, 4, 4, 5, 6, 7, 8, 8, 9, 10, 11, 12]      # 4 and 9 come out grainy: drawn twice
    for k in range(40):
        try: ims, _ = pl.pose_frames(st, first, [kps[i] for i in idx], g.DESC["france"]["player"], w[:900], face, seed=4100 + sum(map(ord, t + face)) + seed * 977, tag="v021_shot22_%s_%s" % (t, face)); break
        except RuntimeError as e:
            if "429" not in str(e) or k == 39: raise
            time.sleep(30)
    ims = [pl.lone(im, 25) for im in ims]; got = [ims[j] for j in range(15) if j not in (4, 9)]
    os.makedirs(d, exist_ok=True); st.save(d + "/start.png")
    for k, im in enumerate(got): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(cat="shot22", role="player", take=t, frames=len(got), loop=False, ev=T[t]["ev"], facing=face, words=w, offset=off, seed=seed), open(d + "/meta.json", "w"), indent=1)
    return t, face, len(got)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a); cmd = av[0] if av else "dry"
    ts = av[1:] or list(T); fs = op.get("face", ",".join(FACES)).split(",")
    if cmd == "dry":
        from PIL import Image
        os.makedirs(OUT, exist_ok=True); rows = [g.stick(g.place("france", "player", frames(t), f)[2], 150) for t in ts for f in fs]; o = Image.new("RGB", (max(r.width for r in rows), 150 * len(rows)))
        for j, r in enumerate(rows): o.paste(r, (0, 150 * j))
        o.save(OUT + "/dry.png"); print(o.size); sys.exit()
    for t in ts:
        for f in fs: words(t, f)
    jobs = [(t, f, int(op.get("seed", 0))) for t in ts for f in fs]; print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:400], flush=True)
