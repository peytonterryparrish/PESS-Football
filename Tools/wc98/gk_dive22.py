"""v0.21 (switch gkdive22): the keeper's dives, get-ups and saves drawn for the match camera itself.

  python Tools/wc98/gk_dive22.py dry [take ...]             stick figures (free), ArtWork/wc98/takes/france/gk_dive22/_dry
  python Tools/wc98/gk_dive22.py draw [take ...] [--view=front,back] [--side=R,L] [--seed=N]

Owner (2026-12-12): "some of the goalkeeper dives don't look correct ... they should be looking sideways and flat ... symmetrically
correct for the north-facing goal and the south-facing goal ... how they dive and how they land and how they get up".
Until now a dive down the screen was the dive up the screen mirrored. The match camera shows the goal line as a 40.6 degree slope
(upper left to lower right), so the mirror pointed his head up at the net, across his own line. Here every dive is posed once in
metres (to his right; his left is the same pose mirrored in 3D), stood on the goal line, and seen through the game's own
projection (PFCore.h FPFProjection, heights at the figure's scale), so the flat body lies along the line on both sides at both
goals: four drawings per dive, none of them an engine mirror.

Base figure, model and settings as the approved keeper takes (Tools/wc98/generate.py): France keeper, 256 canvas, 128 px man,
animate-with-skeleton-v3. Output per drawing: <take>/<view>_<side>/fNN.png, kps.json, meta.json (ground point, pelvis travel,
gloves). Finished drawings are kept, never paid for twice."""
import os, sys, json, math, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import numpy as np
from scipy.interpolate import PchipInterpolator
from poses import fk, NEUTRAL
import generate as g, gk_moves as gm

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_dive22")
C = 256; PXM = 128 / 1.82                       # canvas px per metre of him
GX = np.array([.97, -.085]); GY = np.array([-.759, -.652]); GZ = np.array([0., -1.])   # the match camera per metre, heights = 1
CAM = np.array([-.57, -.66, .48])               # towards the camera (for the joints' depth)
FACE = {"front": "south-west", "back": "north-east"}
SETP = dict(lean=16, r_hip=32, r_knee=50, l_hip=32, l_knee=50, r_sh=36, l_sh=36, r_el=52, l_el=52, r_shabd=26, l_shabd=26, r_abd=10, l_abd=10, head=-6)
READY = dict(lean=10, r_hip=20, r_knee=32, l_hip=20, l_knee=32, r_sh=26, l_sh=26, r_el=48, l_el=48, r_shabd=22, l_shabd=22, r_abd=8, l_abd=8, head=-4)


def A(**k): return k
def K(f, base=None, **k): return (f, dict(base or {}, **k))


# ---- keys: roll > 0 falls to his right; spin > 0 turns his chest toward that side (down, once he lies); pel = pelvis height in m
# (none: the lowest joint is on the grass); sx = how far along the line his pelvis has gone (m)
def lying(**k): return dict(dict(roll=88, spin=8, r_hip=24, r_knee=44, l_hip=42, l_knee=66, r_sh=112, l_sh=104, r_el=40, l_el=56, r_shabd=2, l_shabd=0, head=4), **k)


D = {}
# low, both hands: drops onto his side behind the ball, hands first along the grass
D["low2"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=20, lean=30, r_hip=66, r_knee=96, r_abd=14, l_hip=30, l_knee=44, l_abd=14, r_sh=40, l_sh=46, r_el=40, l_el=44, r_shabd=30, l_shabd=6, sx=.18),
    K(4, roll=50, spin=8, lean=22, r_hip=40, r_knee=62, r_abd=6, l_hip=34, l_knee=40, l_abd=18, r_sh=92, l_sh=96, r_el=16, l_el=18, r_shabd=24, l_shabd=0, pel=.52, sx=.5),
    K(6, roll=74, spin=10, lean=8, r_hip=12, r_knee=28, l_hip=30, l_knee=44, l_abd=14, r_sh=138, l_sh=134, r_el=8, l_el=10, r_shabd=10, l_shabd=0, pel=.34, sx=.95),
    K(8, roll=88, spin=10, lean=2, r_hip=4, r_knee=18, l_hip=24, l_knee=40, l_abd=12, r_sh=160, l_sh=152, r_el=5, l_el=8, r_shabd=4, l_shabd=0, sx=1.4),
    K(10, roll=90, spin=10, r_hip=10, r_knee=28, l_hip=32, l_knee=54, l_abd=6, r_sh=150, l_sh=142, r_el=14, l_el=20, sx=1.75), K(13, lying(), sx=1.95)], land=9, words="pushes off one leg and drops sideways onto his side along the grass, both gloved hands stretched out together past his head low to the ground, body long and flat")
# low, one hand at full stretch
D["low1"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=22, lean=26, r_hip=60, r_knee=92, r_abd=14, l_hip=24, l_knee=38, l_abd=16, r_sh=40, l_sh=30, r_el=40, l_el=50, r_shabd=36, l_shabd=16, sx=.2),
    K(4, roll=54, lean=10, r_hip=22, r_knee=34, l_hip=52, l_knee=70, l_abd=10, r_sh=120, l_sh=70, r_el=14, l_el=50, r_shabd=26, l_shabd=10, pel=.6, sx=.6),
    K(6, roll=78, spin=4, lean=0, r_hip=0, r_knee=14, l_hip=40, l_knee=60, l_abd=10, r_sh=168, l_sh=80, r_el=4, l_el=50, r_shabd=6, l_shabd=4, pel=.42, sx=1.15),
    K(8, roll=90, spin=6, lean=-2, r_hip=-6, r_knee=20, l_hip=22, l_knee=40, l_abd=14, r_sh=178, l_sh=96, r_el=2, l_el=40, r_shabd=0, l_shabd=6, pel=.24, sx=1.65),
    K(10, roll=90, spin=10, r_hip=8, r_knee=30, l_hip=34, l_knee=56, l_abd=6, r_sh=160, l_sh=100, r_el=14, l_el=54, sx=1.95), K(13, lying(l_sh=90, l_el=70), sx=2.1)], land=9, words="at full stretch he dives flat and low along the grass on his side, the lower gloved arm stretched right out past his head along the ground, the other arm across in front of his chest, body one long straight line")
# mid height, both hands: a flat flight
D["mid2"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=18, lean=24, r_hip=60, r_knee=90, r_abd=14, l_hip=20, l_knee=36, l_abd=14, r_sh=34, l_sh=34, r_el=56, l_el=56, r_shabd=26, l_shabd=14, sx=.18),
    K(4, roll=54, lean=10, r_hip=14, r_knee=20, l_hip=62, l_knee=84, l_abd=6, r_sh=112, l_sh=112, r_el=30, l_el=32, r_shabd=14, l_shabd=4, pel=.84, sx=.55),
    K(6, roll=80, lean=2, r_hip=-2, r_knee=14, l_hip=46, l_knee=66, l_abd=8, r_sh=150, l_sh=148, r_el=10, l_el=12, r_shabd=6, l_shabd=2, pel=.92, sx=1.05),
    K(8, roll=88, spin=4, lean=-2, r_hip=-8, r_knee=22, l_hip=20, l_knee=40, l_abd=10, r_sh=166, l_sh=162, r_el=5, l_el=6, r_shabd=2, l_shabd=0, pel=.72, sx=1.6),
    K(10, roll=90, spin=8, r_hip=0, r_knee=30, l_hip=24, l_knee=48, l_abd=8, r_sh=150, l_sh=146, r_el=18, l_el=22, pel=.34, sx=2.0), K(11, roll=90, spin=8, r_hip=12, r_knee=36, l_hip=34, l_knee=58, r_sh=134, l_sh=126, r_el=30, l_el=38, sx=2.15), K(13, lying(), sx=2.3)], land=11, words="springs sideways off one leg and flies flat and level through the air on his side, both gloved arms stretched out together past his head, legs trailing, then lands on his side")
# high, both hands
D["high2"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=14, lean=24, r_hip=64, r_knee=96, r_abd=12, l_hip=20, l_knee=36, l_abd=12, r_sh=14, l_sh=14, r_el=50, l_el=50, r_shabd=24, l_shabd=16, sx=.16),
    K(4, roll=46, lean=4, r_hip=6, r_knee=10, l_hip=70, l_knee=94, r_sh=130, l_sh=130, r_el=26, l_el=26, r_shabd=10, l_shabd=6, pel=1.0, sx=.5),
    K(6, roll=72, lean=-2, r_hip=-8, r_knee=12, l_hip=52, l_knee=76, l_abd=6, r_sh=162, l_sh=160, r_el=8, l_el=10, r_shabd=4, l_shabd=2, pel=1.28, sx=.95),
    K(8, roll=85, lean=-4, r_hip=-14, r_knee=26, l_hip=20, l_knee=44, l_abd=10, r_sh=172, l_sh=170, r_el=4, l_el=5, r_shabd=2, l_shabd=0, pel=1.22, sx=1.5),
    K(10, roll=90, spin=6, r_hip=-4, r_knee=34, l_hip=18, l_knee=46, l_abd=10, r_sh=158, l_sh=152, r_el=14, l_el=18, pel=.72, sx=1.95), K(11.4, roll=90, spin=8, r_hip=8, r_knee=36, l_hip=30, l_knee=56, r_sh=138, l_sh=130, r_el=30, l_el=36, pel=.26, sx=2.15), K(13, lying(), sx=2.3)], land=12, words="spectacular high flying dive: springs up and sideways off one leg and flies stretched out flat on his side high in the air, both gloved arms reaching far past his head together, body long, legs trailing, then comes down and lands on his side")
# high, the top hand tips it away
D["high1"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=16, lean=22, r_hip=64, r_knee=96, r_abd=12, l_hip=18, l_knee=34, l_abd=14, r_sh=10, l_sh=10, r_el=46, l_el=46, r_shabd=28, l_shabd=20, sx=.18),
    K(4, roll=48, lean=2, r_hip=4, r_knee=8, l_hip=74, l_knee=98, r_sh=100, l_sh=138, r_el=40, l_el=18, r_shabd=16, l_shabd=6, pel=1.02, sx=.55),
    K(6, roll=74, lean=-4, r_hip=-12, r_knee=16, l_hip=46, l_knee=70, l_abd=8, r_sh=116, l_sh=172, r_el=44, l_el=4, r_shabd=12, l_shabd=-2, pel=1.3, sx=1.05),
    K(8, roll=86, lean=-8, r_hip=-18, r_knee=34, l_hip=12, l_knee=40, l_abd=14, r_sh=120, l_sh=180, r_el=46, l_el=2, r_shabd=8, l_shabd=-6, pel=1.22, sx=1.65),
    K(10, roll=90, spin=6, r_hip=-6, r_knee=36, l_hip=18, l_knee=48, l_abd=10, r_sh=130, l_sh=164, r_el=34, l_el=12, pel=.7, sx=2.1), K(11.4, roll=90, spin=8, r_hip=8, r_knee=36, l_hip=30, l_knee=56, r_sh=126, l_sh=134, r_el=36, l_el=34, pel=.26, sx=2.3), K(13, lying(), sx=2.45)], land=12, words="spectacular fingertip dive: springs up and sideways off one leg and flies stretched out flat on his side high in the air, the upper gloved arm reaching as far as possible past his head, the other arm bent in front of him, legs trailing, then lands on his side")
# close to him: the step and fall
D["short"] = dict(keys=[K(0, SETP, sx=0), K(2, roll=14, lean=34, r_hip=62, r_knee=92, r_abd=8, l_hip=40, l_knee=52, l_abd=10, r_sh=56, l_sh=58, r_el=30, l_el=32, r_shabd=20, l_shabd=0, sx=.1),
    K(5, roll=50, spin=6, lean=26, r_hip=70, r_knee=104, l_hip=44, l_knee=60, l_abd=8, r_sh=92, l_sh=92, r_el=26, l_el=28, r_shabd=10, l_shabd=-4, pel=.36, sx=.34),
    K(8, roll=84, spin=8, lean=18, r_hip=52, r_knee=78, l_hip=48, l_knee=72, l_abd=4, r_sh=104, l_sh=100, r_el=40, l_el=46, r_shabd=4, l_shabd=-4, sx=.7),
    K(10, lying(lean=14, r_hip=48, r_knee=74, l_hip=54, l_knee=80, r_sh=80, l_sh=78, r_el=80, l_el=86), sx=.85), K(13, lying(lean=16, r_hip=50, r_knee=78, l_hip=58, l_knee=84, r_sh=66, l_sh=64, r_el=100, l_el=104), sx=.9)], land=9, words="collapses sideways onto his hip and side on the grass to gather something low close beside him, both gloved hands in front of him low to the ground, then hugs something round to his chest with both arms")

CL = dict(r_sh=12, l_sh=8, r_el=104, l_el=108, r_shabd=-4, l_shabd=-6)       # the ball hugged to his chest
# get-ups: posed lying -> standing; drawn the other way round (standing -> lying, as every approved get-up) and reversed
D["up_a"] = dict(rev=1, keys=[K(0, lying(), sx=0), K(2.5, roll=80, spin=44, lean=10, r_hip=40, r_knee=74, l_hip=66, l_knee=92, r_sh=78, l_sh=86, r_el=84, l_el=70, r_shabd=20, l_shabd=-6, head=-10, sx=0),
    K(5, roll=46, spin=46, lean=26, r_hip=58, r_knee=104, l_hip=84, l_knee=112, r_sh=84, l_sh=88, r_el=14, l_el=14, r_shabd=18, l_shabd=4, head=-16, sx=-.05),
    K(7.5, roll=14, spin=24, lean=38, r_hip=20, r_knee=108, l_hip=88, l_knee=92, l_abd=8, r_sh=70, l_sh=60, r_el=12, l_el=40, r_shabd=16, l_shabd=8, head=-20, sx=-.1),
    K(10, roll=2, spin=8, lean=28, r_hip=44, r_knee=72, l_hip=62, l_knee=74, l_abd=10, r_abd=6, r_sh=34, l_sh=34, r_el=40, l_el=40, r_shabd=20, l_shabd=20, head=-10, sx=-.1), K(13, READY, sx=-.1)],
    words="lowers himself to the grass: from a ready stance he goes down onto one knee, puts both gloved hands on the ground, rolls over onto his side and ends lying stretched out on his side")
D["up_b"] = dict(rev=1, keys=[K(0, lying(), sx=0), K(2.5, roll=72, spin=10, lean=22, r_hip=56, r_knee=90, l_hip=60, l_knee=84, r_sh=20, l_sh=60, r_el=40, l_el=50, r_shabd=40, l_shabd=0, head=-6, sx=0),
    K(5, roll=40, spin=10, lean=24, r_hip=78, r_knee=112, l_hip=70, l_knee=84, l_abd=12, r_sh=-6, l_sh=50, r_el=14, l_el=46, r_shabd=52, l_shabd=10, head=-10, sx=-.04),
    K(7.5, roll=16, spin=6, lean=36, r_hip=84, r_knee=118, l_hip=76, l_knee=88, l_abd=14, r_abd=8, r_sh=10, l_sh=44, r_el=14, l_el=50, r_shabd=34, l_shabd=16, head=-14, sx=-.08),
    K(10, roll=4, lean=28, r_hip=58, r_knee=84, l_hip=54, l_knee=74, l_abd=10, r_abd=10, r_sh=30, l_sh=34, r_el=44, l_el=44, r_shabd=24, l_shabd=22, head=-10, sx=-.08), K(13, READY, sx=-.08)],
    words="lowers himself to the grass: from a ready stance he squats down low, puts one gloved hand on the ground beside him, sits back onto his hip and ends lying stretched out on his side")
D["up_ball"] = dict(rev=1, keys=[K(0, lying(**dict(CL, lean=14, r_hip=40, r_knee=66, l_hip=50, l_knee=76)), sx=0), K(2.5, roll=70, spin=16, lean=26, r_hip=64, r_knee=98, l_hip=62, l_knee=88, sx=0, **CL),
    K(5, roll=34, spin=22, lean=32, r_hip=58, r_knee=112, l_hip=80, l_knee=100, l_abd=6, sx=-.04, **CL), K(7.5, roll=8, spin=14, lean=22, r_hip=8, r_knee=102, l_hip=82, l_knee=88, l_abd=8, sx=-.08, **CL),
    K(10, roll=2, spin=4, lean=18, r_hip=34, r_knee=56, l_hip=48, l_knee=58, l_abd=8, r_abd=6, sx=-.08, **CL), K(13, dict(lean=5, r_knee=8, l_knee=8, r_abd=6, l_abd=6, **CL), sx=-.08)],
    words="lowers himself to the grass: from standing he goes down onto one knee, then onto his hip and ends lying on his side, both forearms wrapped round something round held tight against his chest the whole time, never letting go")
PARAM = sorted(set(NEUTRAL) | {"roll", "spin", "sx"})


LEVEL = 8.                                       # degrees, see frames()


def frames(take, side, n=14, up=None):
    """n poses (dicts of joints in metres: x right, y up, z forward; pelvis travel included) of a take to his side R or L.
    up: the dive goes up the screen (True) or down it (False): the flat body is turned LEVEL degrees nearer the horizontal of
    the picture either way, so a dive to the left and one to the right look equally flat (about 33 degrees each)"""
    ks = D[take]["keys"]; fs = [k[0] for k in ks]
    val = lambda p, k: p.get(k, NEUTRAL.get(k, 0))
    cur = {k: PchipInterpolator(fs, [val(p, k) for _, p in ks]) for k in PARAM}
    out = []
    # how high the pelvis is where a key says nothing: the lowest joint on the grass
    hs = []
    for f, p in ks:
        J = body({k: val(p, k) for k in PARAM}); hs.append(p["pel"] if "pel" in p else -min(v[1] for v in J.values()) + .045)
    hc = PchipInterpolator(fs, hs)
    for i in range(n):
        p = {k: float(cur[k](i)) for k in PARAM}; p["roll"] += 0. if up is None else LEVEL * (1 if up else -1) * min(1., max(0., p["roll"] / 80.)) ** 2; J = body(p); low = -min(v[1] for v in J.values()) + .045
        h = max(float(hc(i)), low)
        J = {k: np.array([v[0], v[1] + h, v[2]]) for k, v in J.items()}
        if side == "L":
            sw = lambda l: l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT")
            J = {sw(k): np.array([-v[0], v[1], v[2]]) for k, v in J.items()}
        out.append(dict(J=J, sx=p["sx"] * (1 if side == "R" else -1), h=h, roll=p["roll"]))
    return out


def body(p):
    """fk about the pelvis: spin round his own long axis, then roll onto his side"""
    J = fk({k: v for k, v in p.items() if k in NEUTRAL}); hc = (np.array(J["LEFT HIP"]) + np.array(J["RIGHT HIP"])) / 2
    sp, rl = math.radians(p["spin"]), math.radians(p["roll"]); o = {}
    for k, v in J.items():
        x, y, z = np.array(v) - hc
        x, z = x * math.cos(sp) + z * math.sin(sp), -x * math.sin(sp) + z * math.cos(sp)
        x, y = x * math.cos(rl) + y * math.sin(rl), -x * math.sin(rl) + y * math.cos(rl)
        o[k] = np.array([x, y, z])
    return o


def scr(v, view):
    """his metres (right, up, forward) -> canvas px from the ground point under his pelvis, and the depth"""
    s = 1. if view == "front" else -1.          # the far keeper looks to -x with his right to +y, the near one the other way
    W = np.array([-v[2] * s, v[0] * s, v[1]])
    return (GX * W[0] + GY * W[1] + GZ * W[2]) * PXM, float(W @ CAM)


def build(take, view, side):
    fr = frames(take, side, up=(side == "R") == (view == "front"))
    if D[take].get("rev"): fr = fr[::-1]
    im, rest = g.base("france", "keeper", FACE[view]); R = {p["label"]: p for p in rest}
    J0 = fk(g.REST["keeper"]); J0 = {k: np.array(v) for k, v in J0.items()}; low = min(v[1] for v in J0.values()); J0 = {k: v - np.array([0, low - .045, 0]) for k, v in J0.items()}
    hipx = (R["LEFT HIP"]["x"] + R["RIGHT HIP"]["x"]) / 2 * C; foot = max(R["LEFT LEG"]["y"], R["RIGHT LEG"]["y"]) * C
    G0 = np.array([hipx, foot - 4.])            # the ground point under him in the base drawing
    err = {k: np.array([R[k]["x"] * C, R[k]["y"] * C]) - G0 - scr(J0[k], view)[0] for k in R if k in J0}
    first = [dict(p, z_index=int(round(scr(J0[p["label"]], view)[1] * 20)) if p["label"] in J0 else 0) for p in rest]
    P, kps = [], []
    for f in fr:
        up = max(0., math.cos(math.radians(f["roll"]))) ** 2; q = []
        for p in rest:
            lab = p["label"]; xy, dz = scr(f["J"][lab], view); xy = xy + err[lab] * up
            q.append((lab, xy, dz))
        P.append(q)
    xs = [x[1][0] for q in P for x in q] + [(R[k]["x"] * C - G0[0]) for k in R]; ys = [x[1][1] for q in P for x in q] + [(R[k]["y"] * C - G0[1]) for k in R]
    lo, hi, top, bot = min(xs) - 12, max(xs) + 12, min(ys) - 16, max(ys) + 12
    assert hi - lo <= C and bot - top <= C, (take, view, side, hi - lo, bot - top)
    ox = min(max(128., -lo), C - hi); oy = min(max(206., -top), C - bot)
    off = (int(round(ox - G0[0])), int(round(oy - G0[1]))); ox, oy = G0[0] + off[0], G0[1] + off[1]
    from PIL import Image
    st = Image.new("RGBA", (C, C), (0, 0, 0, 0)); st.paste(im, off)
    first = [dict(p, x=p["x"] + off[0] / C, y=p["y"] + off[1] / C) for p in first]
    for q in P:
        kps.append([dict(next(p for p in rest if p["label"] == lab), x=float((xy[0] + ox) / C), y=float((xy[1] + oy) / C), z_index=int(round(dz * 20))) for lab, xy, dz in q])
    return st, first, kps, fr, [ox, oy]


def tdir(take, view, side): return os.path.join(OUT, take, "%s_%s" % (view, side))


def one(take, view, side, seed=0):
    import plclient as pl
    d = tdir(take, view, side)
    if seed: d += "_s%d" % seed
    if os.path.exists(d + "/meta.json"): return take, view, side, "kept"
    st, first, kps, fr, gp = build(take, view, side)
    toward = (side == "R") == (view == "back")          # down the screen, toward the viewer
    where = "toward the lower right of the picture" if toward else "toward the upper left of the picture"
    act = "goalkeeper in gloves " + D[take]["words"]
    words = (gm.FRONTW if view == "front" else gm.BACKW) + gm.REAL + act + (", his head " + where if D[take].get("rev") else ", head first " + where) + ", alone on the grass"
    words = words.replace("goalkeeper in gloves", "athletic man in gloves")
    for x in gm.BAD: assert x not in " " + words.lower() + " ", (x, words)
    kf = kps + [kps[-1]]
    ims, _ = pl.pose_frames(st, first, kf, gm.DESC, words[:900], FACE[view], seed=2122 + sum(map(ord, take + view + side)) + seed * 977, tag="v021_gkdive22_%s_%s_%s%s" % (take, view, side, "_s%d" % seed if seed else ""))
    ims = [pl.lone(im, 25) for im in ims][:14]
    if D[take].get("rev"): ims, kps, fr = ims[::-1], kps[::-1], fr[::-1]
    os.makedirs(d, exist_ok=True); st.save(d + "/start.png")
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(take=take, view=view, side=side, frames=len(ims), facing=FACE[view], ground=gp, sx=[f["sx"] for f in fr], h=[f["h"] for f in fr], roll=[f["roll"] for f in fr],
                   land=D[take].get("land", -1), rev=D[take].get("rev", 0), words=words, seed=seed), open(d + "/meta.json", "w"), indent=1)
    return take, view, side, len(ims)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a)
    cmd = av[0] if av else "dry"; takes = av[1:] or list(D); views = op.get("view", "front,back").split(","); sides = op.get("side", "R,L").split(",")
    if cmd == "dry":
        from PIL import Image
        os.makedirs(OUT + "/_dry", exist_ok=True)
        for t in takes:
            rows = [g.stick(build(t, v, s)[2], 150) for v in views for s in sides]
            o = Image.new("RGB", (rows[0].width, 150 * len(rows)))
            for j, r in enumerate(rows): o.paste(r, (0, 150 * j))
            o.save(OUT + "/_dry/%s.png" % t); print(t)
        sys.exit()
    jobs = [(t, v, s, int(op.get("seed", 0))) for t in takes for v in views for s in sides]; print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:400], flush=True)
