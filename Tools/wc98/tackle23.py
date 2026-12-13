"""v0.23 (switch tackle23): the tackling moves drawn again in all eight facings, the same way as the runs and the shots (run22.py, shot22.py).

  python Tools/wc98/tackle23.py dry  [take ...] [--foot=R,L]                          stick figures (free), takes/france/tackle23/_dry
  python Tools/wc98/tackle23.py draw [take ...] [--foot=R,L] [--face=east,south] [--seed=N]

Until now the two tackles were older takes of another style (drawn in five facings, the slide always shown side-on whichever way he went),
a man brought down had no drawing at all (he stood there), and a man hopping a slider's leg was one frozen drawing of the old run.
  poke    a lunge and a toe poke at full reach                             drawing 4 = the contact
  block   low and strong, the side of the foot through it                  drawing 4
  slide   from the run down on his hip, lead leg out, and along the grass  drawing 3 = flat, the leg at full reach; 11 = he sits, slowing down
  slideup from there over one knee into the push-off (go22, drawing 2)
  fall    his leg is taken: pitches forward, hands out, lands and rolls    drawing 4 = he lands; 11 = he lies on his side
  fallup  from there over hands and one knee into the push-off
  hop     hops over a leg in his stride, lands stumbling, runs on
  jolt    the ball is taken off his foot: knocked out of his stride, two short steps, runs on
Every take is posed once in metres for the right foot; the left foot is the same pose mirrored in 3D (not the drawing mirrored: the number on
his back and the light stay right), but for the get-ups, which both end in the one push-off the game has.

The camera. run22/shot22 look at him from 16 degrees, which is how the standing figure was drawn; a man flat on the grass seen that way is a
stump when he faces up or down the screen. The match camera looks far steeper at the ground. So the view tips from the figure's own
(a man on his feet: the same points as run22, nothing jumps) to the steeper one as his hips go down.
Base figure and settings as every outfield take (generate.py). Output: ArtWork/wc98/takes/france/tackle23/<take>_<foot>/<facing>/fNN.png, kps.json,
meta.json (ground = the grass under his hips); finished facings are kept, never paid for twice."""
import os, sys, json, math, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import numpy as np
from scipy.interpolate import PchipInterpolator
from poses import fk, NEUTRAL, DIR_ANGLE
import moves as mv, generate as g, shot22 as S22

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "tackle23"); N = 13; C = 256
FACES = S22.FACES; IN = S22.IN[1]; OUT_ = S22.OUT_[:2] + [(12, dict(IN))]
K = lambda f, **k: (f, k)
GO = dict(S22.T["go"]["keys"][1][1])              # the push-off's drawing 2: every get-up ends here
PARAM = sorted(set(NEUTRAL) | {"pitch", "roll", "spin", "yaw", "fwd", "air"})
RAD = {"HIP": .105, "SHOULDER": .10, "NECK": .09, "KNEE": .055, "ELBOW": .045, "ARM": .04, "LEG": .05}   # how far a joint keeps off the grass

SLIDE_END = dict(lean=-20, roll=-20, r_hip=84, r_knee=28, l_hip=102, l_knee=138, l_abd=-74, l_sh=-36, l_el=8, l_shabd=26, r_sh=14, r_el=42, r_shabd=40, head=14)
LIE = dict(pitch=86, spin=-66, lean=12, r_hip=36, r_knee=58, l_hip=58, l_knee=86, r_sh=96, r_el=66, r_shabd=4, l_sh=64, l_el=70, l_shabd=6, head=2)
T = dict(
    poke=dict(ev=4, keys=[K(0, **IN), K(1, lean=12, roll=-3, twist=-4, l_hip=34, l_knee=40, r_hip=8, r_knee=62, r_sh=-6, l_sh=-4, r_el=70, l_el=62, r_shabd=24, l_shabd=26, head=4),
        K(2, lean=12, roll=-5, twist=4, l_hip=26, l_knee=62, r_hip=44, r_knee=56, r_sh=-20, l_sh=14, r_el=44, l_el=40, r_shabd=42, l_shabd=46, head=8),
        K(3, lean=8, roll=-6, twist=12, l_hip=8, l_knee=72, r_hip=64, r_knee=24, r_sh=-30, l_sh=26, r_el=28, l_el=28, r_shabd=52, l_shabd=56, head=12),
        K(4, lean=5, roll=-6, twist=18, l_hip=-6, l_knee=70, r_hip=68, r_knee=5, r_sh=-36, l_sh=30, r_el=22, l_el=24, r_shabd=56, l_shabd=60, head=14),
        K(5, lean=9, roll=-6, twist=16, l_hip=-10, l_knee=72, r_hip=64, r_knee=10, r_sh=-32, l_sh=28, r_el=26, l_el=28, r_shabd=52, l_shabd=54, head=14),
        K(6.2, lean=16, roll=-4, twist=12, l_hip=-16, l_knee=70, r_hip=56, r_knee=36, r_sh=-26, l_sh=24, r_el=38, l_el=38, r_shabd=40, l_shabd=42, head=8),
        K(7.8, lean=17, roll=-2, twist=12, l_hip=-24, l_knee=62, r_hip=42, r_knee=44, r_sh=-22, l_sh=24, r_el=54, l_el=52, r_shabd=28, l_shabd=34, head=0)] + OUT_,
        words="running, bends low and lunges forward with a long stretched step, right leg reaching out straight in front just above the grass, toe poking forward, left knee bent deep, arms spread for balance, then steps onto his right foot and runs on"),
    block=dict(ev=4, keys=[K(0, **IN), K(1, lean=14, roll=-5, twist=-10, l_hip=32, l_knee=44, r_hip=-12, r_knee=58, r_abd=10, r_sh=-8, l_sh=6, r_el=58, l_el=52, r_shabd=30, l_shabd=36, head=6),
        K(2, lean=18, roll=-8, twist=-8, l_hip=30, l_knee=58, r_hip=-2, r_knee=62, r_abd=20, r_sh=-14, l_sh=14, r_el=46, l_el=42, r_shabd=38, l_shabd=48, head=8),
        K(3, lean=21, roll=-9, twist=0, l_hip=26, l_knee=62, r_hip=22, r_knee=46, r_abd=26, r_sh=-16, l_sh=18, r_el=42, l_el=38, r_shabd=42, l_shabd=52, head=10),
        K(4, lean=23, roll=-9, twist=6, l_hip=18, l_knee=58, r_hip=38, r_knee=28, r_abd=24, r_sh=-18, l_sh=20, r_el=42, l_el=36, r_shabd=44, l_shabd=54, head=10),
        K(5, lean=25, roll=-8, twist=10, l_hip=10, l_knee=54, r_hip=44, r_knee=24, r_abd=20, r_sh=-20, l_sh=22, r_el=42, l_el=38, r_shabd=42, l_shabd=50, head=8),
        K(6.2, lean=23, roll=-6, twist=12, l_hip=-4, l_knee=52, r_hip=46, r_knee=32, r_abd=10, r_sh=-22, l_sh=24, r_el=48, l_el=44, r_shabd=34, l_shabd=44, head=4),
        K(7.8, lean=18, roll=-3, twist=13, l_hip=-18, l_knee=56, r_hip=38, r_knee=34, r_sh=-20, l_sh=24, r_el=58, l_el=54, r_shabd=26, l_shabd=36, head=0)] + OUT_,
        words="running, crouches low with both knees bent, plants his left foot and drives the inside of his right foot firmly forward just above the grass, body leaning strongly forward, shoulders square, arms out, then steps onto his right foot and runs on"),
    slide=dict(ev=4, keys=[K(0, **IN), K(1, lean=-4, roll=-6, l_hip=46, l_knee=84, r_hip=32, r_knee=44, r_sh=4, l_sh=-12, r_el=40, l_el=40, r_shabd=38, l_shabd=30, head=8),
        K(2, lean=-16, roll=-14, l_hip=78, l_knee=124, l_abd=-26, r_hip=62, r_knee=26, r_sh=14, l_sh=-30, r_el=26, l_el=24, r_shabd=54, l_shabd=34, head=14),
        K(3, lean=-30, roll=-22, l_hip=98, l_knee=136, l_abd=-64, r_hip=80, r_knee=8, r_sh=22, l_sh=-50, r_el=18, l_el=12, r_shabd=66, l_shabd=32, head=22),
        K(4, lean=-40, roll=-26, l_hip=103, l_knee=139, l_abd=-78, r_hip=86, r_knee=2, r_sh=28, l_sh=-60, r_el=14, l_el=8, r_shabd=74, l_shabd=30, head=28),
        K(6, lean=-42, roll=-28, l_hip=103, l_knee=139, l_abd=-80, r_hip=88, r_knee=3, r_sh=34, l_sh=-62, r_el=16, l_el=8, r_shabd=78, l_shabd=30, head=30),
        K(8, lean=-35, roll=-26, l_hip=103, l_knee=139, l_abd=-78, r_hip=87, r_knee=9, r_sh=28, l_sh=-54, r_el=22, l_el=8, r_shabd=66, l_shabd=28, head=26),
        K(10, lean=-27, roll=-23, l_hip=102, l_knee=138, l_abd=-76, r_hip=85, r_knee=18, r_sh=20, l_sh=-45, r_el=32, l_el=8, r_shabd=52, l_shabd=27, head=20), (12, dict(SLIDE_END))],
        words="running, drops down onto his left hip and slides along the grass feet first: right leg stretched out long and straight in front of him with the sole forward, left leg folded under him, upper body leaning back, left hand trailing on the grass behind him, right arm up for balance, then slows down sitting on the grass"),
    slideup=dict(ev=-1, rev=1, keys=[(0, dict(SLIDE_END)), K(2.2, lean=4, roll=-14, l_hip=92, l_knee=136, l_abd=-50, r_hip=92, r_knee=72, l_sh=-12, l_el=8, l_shabd=28, r_sh=28, r_el=40, r_shabd=28, head=2),
        K(4.4, lean=34, roll=-6, l_hip=30, l_knee=116, l_abd=10, r_hip=98, r_knee=104, l_sh=26, l_el=10, l_shabd=22, r_sh=34, r_el=50, r_shabd=18, head=-12),
        K(6.6, lean=38, roll=-2, l_hip=2, l_knee=92, l_abd=4, r_hip=88, r_knee=98, l_sh=32, l_el=24, l_shabd=18, r_sh=10, r_el=62, r_shabd=14, head=-16),
        K(8.8, lean=32, l_hip=-2, l_knee=64, r_hip=58, r_knee=78, l_sh=26, l_el=52, l_shabd=14, r_sh=-12, r_el=72, r_shabd=14, head=-14),
        K(10.6, lean=23, twist=3, l_hip=26, l_knee=74, r_hip=22, r_knee=46, l_sh=0, l_el=62, l_shabd=14, r_sh=8, r_el=74, r_shabd=10, head=-10), (12, dict(GO))],
        words="lowers himself to the grass: from a low running start he steps back, goes down onto his left knee, puts his left hand on the ground, sits down on his left hip and ends sitting on the grass leaning back on his left hand, right leg stretched out in front of him, left leg folded under him"),
    fall=dict(ev=5, keys=[K(0, **IN), K(1, lean=18, pitch=4, roll=3, l_hip=30, l_knee=40, r_hip=-40, r_knee=56, r_sh=30, l_sh=24, r_el=50, l_el=50, r_shabd=34, l_shabd=34, head=-6),
        K(2, lean=22, pitch=20, roll=6, l_hip=10, l_knee=36, r_hip=-42, r_knee=40, r_sh=66, l_sh=62, r_el=34, l_el=36, r_shabd=38, l_shabd=38, air=.02, head=-14),
        K(3, lean=14, pitch=46, roll=10, l_hip=2, l_knee=30, r_hip=-30, r_knee=30, r_sh=96, l_sh=92, r_el=24, l_el=26, r_shabd=34, l_shabd=34, air=.12, head=-22),
        K(4, lean=6, pitch=68, roll=16, l_hip=8, l_knee=34, r_hip=-14, r_knee=30, r_sh=112, l_sh=104, r_el=30, l_el=34, r_shabd=30, l_shabd=32, air=.05, head=-26),
        K(5, lean=2, pitch=82, roll=8, l_hip=10, l_knee=36, r_hip=-6, r_knee=28, r_sh=126, l_sh=110, r_el=46, l_el=54, r_shabd=30, l_shabd=30, head=-24),
        K(7, lean=4, pitch=86, spin=-22, l_hip=26, l_knee=52, r_hip=4, r_knee=34, r_sh=124, l_sh=88, r_el=44, l_el=66, r_shabd=18, l_shabd=18, head=-12),
        K(9.5, lean=10, pitch=86, spin=-52, l_hip=48, l_knee=76, r_hip=24, r_knee=48, r_sh=108, l_sh=70, r_el=54, l_el=70, r_shabd=8, l_shabd=10, head=-2), (12, dict(LIE))],
        words="running, his right foot is caught behind him and he is tripped: he pitches forward off his feet with both arms stretched out in front, lands on his hands and chest, rolls over onto his right side and ends lying on his side on the grass with his knees drawn up"),
    fallup=dict(ev=-1, rev=1, keys=[(0, dict(LIE)), K(2.2, pitch=82, spin=-30, lean=8, r_hip=52, r_knee=84, l_hip=70, l_knee=98, r_sh=78, r_el=56, r_shabd=14, l_sh=86, l_el=24, l_shabd=10, head=-12),
        K(4.4, pitch=72, r_hip=70, r_knee=94, l_hip=78, l_knee=96, r_sh=84, r_el=6, r_shabd=10, l_sh=84, l_el=6, l_shabd=10, head=-30),
        K(6.6, pitch=36, lean=18, r_hip=38, r_knee=98, l_hip=106, l_knee=102, r_sh=60, r_el=10, r_shabd=12, l_sh=46, l_el=34, l_shabd=14, head=-30),
        K(8.8, pitch=8, lean=28, r_hip=8, r_knee=66, l_hip=74, l_knee=84, r_sh=28, r_el=54, r_shabd=12, l_sh=-6, l_el=64, l_shabd=14, head=-18),
        K(10.6, lean=23, twist=6, r_hip=-4, r_knee=38, l_hip=50, l_knee=70, r_sh=24, r_el=72, r_shabd=9, l_sh=-20, l_el=68, l_shabd=14, head=-11), (12, dict(GO))],
        words="lowers himself to the grass: from a low running start he goes down onto his right knee, puts both hands on the ground in front of him, kneels on all fours, rolls over and ends lying on his right side on the grass with his knees drawn up"),
    hop=dict(ev=4, keys=[K(0, **IN), K(1, lean=10, l_hip=26, l_knee=44, r_hip=22, r_knee=78, r_sh=-20, l_sh=14, r_el=66, l_el=66, r_shabd=22, l_shabd=26, head=4),
        K(2, lean=8, l_hip=-6, l_knee=14, r_hip=74, r_knee=92, r_sh=-34, l_sh=48, r_el=48, l_el=52, r_shabd=36, l_shabd=40, air=.1, head=6),
        K(3.2, lean=12, roll=-3, l_hip=6, l_knee=76, r_hip=90, r_knee=88, r_sh=-30, l_sh=56, r_el=34, l_el=34, r_shabd=58, l_shabd=62, air=.34, head=10),
        K(4.6, lean=16, roll=-4, l_hip=52, l_knee=112, r_hip=76, r_knee=56, r_sh=-12, l_sh=40, r_el=28, l_el=28, r_shabd=72, l_shabd=74, air=.36, head=10),
        K(6, lean=20, roll=-3, l_hip=56, l_knee=100, r_hip=44, r_knee=26, r_sh=6, l_sh=16, r_el=30, l_el=30, r_shabd=70, l_shabd=70, air=.1, head=6),
        K(7.2, lean=27, roll=3, l_hip=40, l_knee=76, r_hip=44, r_knee=56, r_sh=14, l_sh=-6, r_el=34, l_el=36, r_shabd=58, l_shabd=58, head=0),
        K(8.4, lean=22, roll=3, l_hip=6, l_knee=76, r_hip=28, r_knee=40, r_sh=0, l_sh=10, r_el=48, l_el=48, r_shabd=40, l_shabd=44, head=-2)] + OUT_,
        words="running, hurdles up over something low in his path: springs off his left foot, both knees tucked up high, arms thrown out wide for balance, lands heavily on his right foot with a bent knee, stumbles a step and runs on"),
    jolt=dict(ev=2, keys=[K(0, **IN), K(1, lean=16, roll=4, twist=8, l_hip=30, l_knee=34, r_hip=14, r_knee=34, r_sh=16, l_sh=-10, r_el=60, l_el=56, r_shabd=30, l_shabd=34, head=4),
        K(2, lean=28, roll=9, twist=12, l_hip=24, l_knee=46, r_hip=-14, r_knee=34, r_sh=34, l_sh=-12, r_el=34, l_el=36, r_shabd=54, l_shabd=62, head=0),
        K(3.4, lean=35, roll=8, twist=2, l_hip=26, l_knee=62, r_hip=16, r_knee=78, r_sh=36, l_sh=20, r_el=24, l_el=26, r_shabd=66, l_shabd=72, head=-8),
        K(5, lean=33, roll=2, twist=-8, l_hip=-4, l_knee=50, r_hip=52, r_knee=54, r_sh=10, l_sh=34, r_el=32, l_el=30, r_shabd=58, l_shabd=62, head=-10),
        K(6.6, lean=26, roll=-3, twist=-4, l_hip=10, l_knee=92, r_hip=34, r_knee=50, r_sh=-8, l_sh=20, r_el=46, l_el=44, r_shabd=42, l_shabd=44, head=-8),
        K(8, lean=18, roll=-3, twist=8, l_hip=-6, l_knee=70, r_hip=34, r_knee=32, r_sh=-16, l_sh=20, r_el=58, l_el=56, r_shabd=28, l_shabd=34, head=-4)] + OUT_,
        words="running, his right foot is knocked from under him: he lurches forward off balance, body bent over, both arms flung out and swinging for balance, two short quick stumbling steps, then straightens up and runs on"))
ORDER = ["poke", "block", "slide", "slideup", "fall", "fallup", "hop", "jolt"]
LOW = ("slide", "slideup", "fall", "fallup")               # they begin or end on the grass: 12 drawings (no drawing 0; a get-up without its last)
FEET = {"hop": ["R"], "jolt": ["R"]}                       # (the two that need no second side)


def feet(t): return FEET.get(t, ["R", "L"])


def keys(t, foot):
    """the keys for one foot. Left: every pose mirrored, but a get-up ends in the one push-off (left leg in front)"""
    ks = [(f, dict(p)) for f, p in T[t]["keys"]]
    if foot == "R": return ks
    if t in ("slideup", "fallup"):
        ks = [(f, mir(p)) for f, p in ks[:-2]]
        # the slide's left side kneels on his right knee with the left foot planted: he is up in two drawings, already as the push-off wants him;
        # the fall's left side steps through
        a = dict(lean=23, twist=6, r_hip=-4, r_knee=38, l_hip=50, l_knee=70, r_sh=24, r_el=72, r_shabd=9, l_sh=-20, l_el=68, l_shabd=14, head=-11) if t == "slideup" else \
            dict(lean=23, twist=3, l_hip=26, l_knee=74, r_hip=22, r_knee=46, l_sh=0, l_el=62, l_shabd=14, r_sh=8, r_el=74, r_shabd=10, head=-10)
        return ks + [(10.6, a), (12, dict(GO))]
    return [(f, mir(p)) for f, p in ks]


def mir(p):
    o = {}
    for k, v in p.items():
        if k[:2] in ("r_", "l_"): o[("l_" if k[0] == "r" else "r_") + k[2:]] = v
        else: o[k] = -v if k in ("twist", "roll", "side", "yaw", "spin") else v
    return o


def rot(v, ax, deg):
    """x = his right, y = up, z = forward; + spin/yaw turns him to his left... (only signs that match c1_motion.world matter)"""
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg)); x, y, z = v
    if ax == "x": return np.array([x, y * c - z * s, y * s + z * c])        # pitch: + face down
    if ax == "z": return np.array([x * c + y * s, -x * s + y * c, z])       # roll: + over to his right
    return np.array([x * c + z * s, y, -x * s + z * c])                     # about the upright


def body(p):
    """joints in metres with his hips over the origin, standing, kneeling or lying on the grass (+ air)"""
    J = fk({k: v for k, v in p.items() if k in NEUTRAL}); hc = (np.array(J["LEFT HIP"]) + np.array(J["RIGHT HIP"])) / 2; o = {}
    for k, v in J.items():
        v = np.array(v) - hc
        for ax, q in (("y", "spin"), ("x", "pitch"), ("z", "roll"), ("y", "yaw")):
            if p.get(q): v = rot(v, ax, p[q])
        o[k] = v
    rad = lambda k: RAD.get(k.split()[-1], .10)
    flat = max(0., 1 - (max(v[1] for v in o.values()) - min(v[1] for v in o.values())) / 1.6)      # on his feet only the ankles count, as in world()
    lift = max((rad(k) * min(1., flat * 4) - v[1]) for k, v in o.items()) + p.get("air", 0)
    return {k: v + np.array([0, lift, p.get("fwd", 0)]) for k, v in o.items()}


def frames(t, foot):
    ks = keys(t, foot); fs = [f for f, _ in ks]; cur = {k: PchipInterpolator(fs, [p.get(k, NEUTRAL.get(k, 0)) for _, p in ks]) for k in PARAM}
    return [{k: float(cur[k](i)) for k in PARAM} for i in range(N)]


# ---- the view: (angle of his facing from the viewer, how tall a metre of grass is on the screen)
DIAG = 33.                                                  # a man lying along a diagonal lies at 45 degrees on the screen, as he slides
SKEW = {("fall", "north", "R"): -30., ("fallup", "north", "R"): -30., ("fall", "north", "L"): 30., ("fallup", "north", "L"): 30.}   # straight up the screen a man face down is a short upright one, and was drawn
def view(face, flat, skew=0.):                              # facing the viewer: he lies a little across the line instead, his back to us
    a = DIR_ANGLE[face] + skew * flat; d = DIR_ANGLE[face] % 90
    if d:
        near = a - 45 if a % 180 == 45 else a + 45          # the up-down axis next to it (0, 180, 360)
        a = near + (1 if a > near else -1) * (45 + (DIAG - 45) * flat)
    return math.radians(a), math.sin(math.radians(16)) * (1 - flat) + .55 * flat


def scr(v, vw):
    """joint -> metres on the screen (right, down) and how near the viewer it is"""
    a, s = vw; x, y, z = v; up = math.cos(math.radians(16)); wx = -math.cos(a) * x + math.sin(a) * z; wz = -math.sin(a) * x - math.cos(a) * z
    return np.array([wx, -y * up - wz * s]), -wz * math.sqrt(1 - s * s) + y * s


def flat_of(J):
    h = (J["LEFT HIP"][1] + J["RIGHT HIP"][1]) / 2; t = min(1., max(0., (.62 - h) / .34)); return t * t * (3 - 2 * t)


def build(t, foot, face):
    from PIL import Image
    fr = frames(t, foot)
    if T[t].get("rev"): fr = fr[::-1]
    im, rest = g.base("france", "player", face); R = {p["label"]: p for p in rest}; J0 = body(g.REST["player"]); v0 = view(face, 0.); P0 = {k: scr(v, v0) for k, v in J0.items()}
    mid = lambda D, a, i: (D["LEFT " + a][i] + D["RIGHT " + a][i]) / 2
    px = lambda k: np.array([R[k]["x"] * C, R[k]["y"] * C]); hip = (px("LEFT HIP") + px("RIGHT HIP")) / 2; leg = (px("LEFT LEG") + px("RIGHT LEG")) / 2
    q0 = {k: v[0] for k, v in P0.items()}; s = (leg[1] - hip[1]) / (mid(q0, "LEG", 1) - mid(q0, "HIP", 1)); G0 = hip - np.array([mid(q0, "HIP", 0), mid(q0, "HIP", 1)]) * s
    # the near leg is the one drawn lower; match it to the model's near leg (c1_motion3.to_kps)
    swap = face in ("east", "west") and (R["LEFT LEG"]["y"] - R["RIGHT LEG"]["y"]) * (P0["LEFT LEG"][1] - P0["RIGHT LEG"][1]) < 0
    lab = (lambda l: l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT")) if swap else (lambda l: l)
    err = {k: px(k) - G0 - q0[lab(k)] * s for k in R if lab(k) in q0}; first = [dict(p, z_index=int(round(P0[lab(p["label"])][1] * 20)) if lab(p["label"]) in P0 else 0) for p in rest]; pts = []
    for f in fr:
        J = body(f); fl = flat_of(J); vw = view(face, fl, SKEW.get((t, face, foot), 0.)); w = 1 - .8 * fl; pts.append([(p["label"], scr(J[lab(p["label"])], vw)) for p in rest]); pts[-1] = [(l, q[0] * s + err[l] * w, q[1]) for l, q in pts[-1]]
    xs = [x[1][0] for q in pts for x in q] + [px(k)[0] - G0[0] for k in R]; ys = [x[1][1] for q in pts for x in q] + [px(k)[1] - G0[1] for k in R]; lo, hi, top, bot = min(xs) - 13, max(xs) + 13, min(ys) - 18, max(ys) + 12
    assert hi - lo <= C and bot - top <= C, (t, foot, face, hi - lo, bot - top)
    ox = min(max((C - hi - lo) / 2, -lo), C - hi); oy = min(max(204., -top), C - bot); off = (int(round(ox - G0[0])), int(round(oy - G0[1]))); G1 = G0 + np.array(off)
    st = Image.new("RGBA", (C, C), (0, 0, 0, 0)); st.paste(im, off); first = [dict(p, x=p["x"] + off[0] / C, y=p["y"] + off[1] / C) for p in first]
    kps = [[dict(R[l], x=float((xy[0] + G1[0]) / C), y=float((xy[1] + G1[1]) / C), z_index=int(round(dz * 20))) for l, xy, dz in q] for q in pts]
    return st, first, kps, [float(x) for x in G1]


def words(t, foot, face):
    w = T[t]["words"]
    if foot == "L": w = w.replace("left", "#").replace("right", "left").replace("#", "right")
    if t in ("fall", "fallup") and face == "north": w += ", always seen from behind: the back of his head, the back of his shirt and the soles of his boots, lying flat on his stomach with his head away from the viewer"
    return mv.clean_words(mv.face_words("run_nat", face, w + ", natural human movement like a real athlete, alone on the grass, empty hands"))


def unball(a):
    """a ball drawn at his foot cut out (the game has its own): the light grey patches in the lower third of him, beside the boot"""
    from scipy.ndimage import label
    E = np.ones((3, 3), bool); p = a[..., :3].astype(int); op = a[..., 3] > 8; mx, mn = p.max(-1), p.min(-1); ys = np.nonzero(op.any(1))[0]; y0 = ys[0] + (ys[-1] - ys[0]) * .72
    g = op & (mx - mn < 46) & (mx > 84); g[:int(y0)] = False; L, n = label(g, E); cut = np.zeros(op.shape, bool)
    for i in range(1, n + 1):
        m = L == i
        if m.sum() >= 24: cut |= m
    if not cut.any(): return a, 0
    a = a.copy(); a[cut] = 0; L, n = label(a[..., 3] > 8, E)
    if n > 1: z = np.bincount(L.ravel()); z[0] = 0; a[(z < 40)[L] & (L > 0)] = 0
    return a, int(cut.sum())


def unshadow(a, purple=False):
    """a drawn shadow under him cut out (the game lays its own): a patch of one flat grey, or of purple, and the crumbs it leaves.
    Only for drawings named by hand (tackle23_pick.json, "shadow"): elsewhere the same colours are the hem of his shorts or a seam of his shirt"""
    from scipy.ndimage import label, binary_opening
    E = np.ones((3, 3), bool); p = a[..., :3].astype(int); op = a[..., 3] > 8; mx, mn = p.max(-1), p.min(-1); r, g, b = p[..., 0], p[..., 1], p[..., 2]; cut = np.zeros(op.shape, bool)
    pur = purple & op & (g == mn) & (r - g >= 16) & (b - g >= 16) & (abs(r - b) < 46) & (mx > 62) & (mx < 165); L, n = label(pur, E); core = binary_opening(pur, np.ones((2, 2), bool))
    for i in range(1, n + 1):
        m = L == i
        if m.sum() >= 10 and (m & core).any(): cut |= m
    gr = op & (mx - mn < 30) & (mx > 88) & (mx < 136)
    for _ in range(3):
        if not gr.any(): break
        k, c = np.unique(p[gr], axis=0, return_counts=True); m = gr & (abs(p - k[c.argmax()]).max(-1) <= 8); L, n = label(m, E); gr &= ~m
        for i in range(1, n + 1):
            q = L == i
            if q.sum() >= 40: cut |= q
    if not cut.any(): return a, 0
    a = a.copy(); a[cut] = 0; L, n = label(a[..., 3] > 8, E)
    if n > 1: z = np.bincount(L.ravel()); z[0] = 0; a[(z < 40)[L] & (L > 0)] = 0
    return a, int(cut.sum())


def tdir(t, foot, face, seed=0): return os.path.join(OUT, "%s_%s" % (t, foot), face) + ("_s%d" % seed if seed else "")


def one(t, foot, face, seed=0):
    import plclient as pl, time
    d = tdir(t, foot, face, seed)
    if os.path.exists(d + "/meta.json"): return t, foot, face, "kept"
    st, first, kps, gp = build(t, foot, face); w = words(t, foot, face); low = t in LOW
    # 4 and 9 of a job come out grainy: drawn twice, the first left out. A job that ends on the grass breaks up in its last drawing: that one is a
    # copy that is thrown away, and its first (the stride, or the push-off the game has already) is not drawn
    idx = [1, 2, 3, 4, 5, 5, 6, 7, 8, 9, 9, 10, 11, 12, 12] if low else [0, 1, 2, 3, 4, 4, 5, 6, 7, 8, 8, 9, 10, 11, 12]
    for k in range(40):
        try: ims, _ = pl.pose_frames(st, first, [kps[i] for i in idx], g.DESC["france"]["player"], w[:900], face, seed=5200 + sum(map(ord, t + foot + face)) + seed * 977, tag="v023_tackle_%s_%s_%s%s" % (t, foot, face, "_s%d" % seed if seed else "")); break
        except RuntimeError as e:
            if "429" not in str(e) or k == 39: raise
            time.sleep(30)
    ims = [pl.lone(im, 25) for im in ims]; got = [ims[j] for j in range(14 if low else 15) if j not in (4, 9)]; kps = kps[1:] if low else kps
    if T[t].get("rev"): got, kps = got[::-1], kps[::-1]
    os.makedirs(d, exist_ok=True); st.save(d + "/start.png")
    for k, im in enumerate(got): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(cat="tackle23", role="player", take=t, foot=foot, frames=len(got), loop=False, ev=T[t]["ev"] - (1 if low and not T[t].get("rev") else 0), facing=face, words=w, ground=gp, seed=seed, rev=T[t].get("rev", 0)), open(d + "/meta.json", "w"), indent=1)
    return t, foot, face, len(got)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a); cmd = av[0] if av else "dry"
    ts = av[1:] or ORDER; fs = op.get("face", ",".join(FACES)).split(","); ft = op.get("foot", "R,L").split(",")
    if cmd == "dry":
        from PIL import Image, ImageDraw
        os.makedirs(OUT + "/_dry", exist_ok=True); z = int(op.get("z", 150))
        for t in ts:
            for foot in [x for x in feet(t) if x in ft]:
                rows = []
                for f in fs:
                    _, _, k, gp = build(t, foot, f); k = k[::-1] if T[t].get("rev") else k; r = g.stick(k, z); dr = ImageDraw.Draw(r)
                    for i in range(N): x, y = i * z + gp[0] * z / C, gp[1] * z / C; dr.line((x - 5, y, x + 5, y), fill=(90, 220, 90)); dr.line((x, y - 3, x, y + 3), fill=(90, 220, 90))
                    rows.append(r)
                o = Image.new("RGB", (rows[0].width, z * len(rows)))
                for j, r in enumerate(rows): o.paste(r, (0, z * j))
                o.save(OUT + "/_dry/%s_%s.png" % (t, foot)); print(t, foot, o.size)
        sys.exit()
    for t in ts:
        for foot in feet(t):
            for f in fs: words(t, foot, f); build(t, foot, f)
    jobs = [(t, foot, f, int(op.get("seed", 0))) for t in ts for foot in feet(t) if foot in ft for f in fs]; print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:400], flush=True)
