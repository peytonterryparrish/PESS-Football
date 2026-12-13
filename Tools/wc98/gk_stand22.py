"""v0.21.2 (switch gkstand22): the keeper's moves on his feet, drawn for the match camera like his dives (gk_dive22.py): the drop
into his set stance and its bounce, the shuffle along the line, the ball in front of him taken low, at the chest and overhead,
the tip over the bar, the punch, the quick parry beside him and the spread at a forward's feet.

  python Tools/wc98/gk_stand22.py dry  [take ...]
  python Tools/wc98/gk_stand22.py draw [take ...] [--view=front,back] [--seed=N]

13 drawings a take (0..12): 15 are asked for, the 5th and 10th come back grainy and are doubles that are thrown away.
Output ArtWork/wc98/takes/france/gk_stand22/<take>/<view>_<side>[_s<seed>]/ (as gk_dive22)."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path[:0] = [HERE, os.path.join(ROOT, "Tools", "pixellab")]
import numpy as np
import gk_dive22 as d22
from gk_dive22 import K, NEUTRAL, PARAM, SETP, READY, FACE, body
OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_stand22"); N = 13


def up(a, base=None, **k):
    """a pose whose lowest joint is a metres off the grass"""
    p = dict(base or {}, **k); J = body({q: p.get(q, NEUTRAL.get(q, 0)) for q in PARAM}); p["pel"] = a - min(v[1] for v in J.values()) + .045; return p


WIDE = dict(SETP, r_hip=40, r_knee=60, l_hip=40, l_knee=60, r_abd=17, l_abd=17, lean=20, r_sh=40, l_sh=40, r_el=50, l_el=50, r_shabd=30, l_shabd=30, head=-10)
HUG = dict(r_sh=14, l_sh=10, r_el=106, l_el=110, r_shabd=-4, l_shabd=-6)
STANDHUG = dict(HUG, lean=4, r_hip=6, r_knee=8, l_hip=4, l_knee=6, r_abd=6, l_abd=6)
LOAD = dict(lean=26, r_hip=58, r_knee=88, l_hip=58, l_knee=88, r_abd=10, l_abd=10, head=-14)
T = {}
T["set"] = dict(sides="R", ev=5, loop=[6, 12], keys=[K(0, READY), K(2.5, up(.09, READY, r_hip=30, r_knee=52, l_hip=30, l_knee=52, r_abd=14, l_abd=14)), K(5, WIDE, lean=24, r_hip=48, r_knee=72, l_hip=48, l_knee=72), K(6, WIDE),
    K(9, WIDE, r_hip=33, r_knee=50, l_hip=33, l_knee=50, r_el=44, l_el=44, lean=17), K(12, WIDE)], words="hops on the spot and lands in a wide low crouch, knees bent, both open hands held out beside his knees, then stays there bouncing lightly on his toes")
T["shuf"] = dict(sides="RL", ev=-1, loop=[0, 12], keys=[K(0, WIDE), K(3, WIDE, r_abd=30, r_hip=44, r_knee=58, l_abd=16, l_hip=30, l_knee=40, roll=-3), K(5, WIDE, r_abd=26, l_abd=24, r_hip=40, r_knee=60, l_hip=28, l_knee=38),
    K(8, up(.03, WIDE, r_abd=6, l_abd=3, r_hip=34, r_knee=52, l_hip=44, l_knee=74, roll=3)), K(10, WIDE, r_abd=7, l_abd=8, r_hip=36, r_knee=54, l_hip=38, l_knee=58), K(12, WIDE)],
    words="shuffles sideways along a line in a low crouch with quick small side steps, feet never crossing, chest square to the front, both open hands held out beside his knees")
T["chest"] = dict(sides="R", ev=4, keys=[K(0, WIDE), K(2, WIDE, lean=20, r_sh=44, l_sh=44, r_el=62, l_el=62, r_shabd=2, l_shabd=2, r_hip=44, r_knee=40, l_hip=20, l_knee=44, r_abd=8, l_abd=8),
    K(4, WIDE, lean=22, r_sh=46, l_sh=46, r_el=66, l_el=66, r_shabd=-6, l_shabd=-6, r_hip=40, r_knee=44, l_hip=18, l_knee=44, r_abd=8, l_abd=8), K(6, HUG, lean=34, r_hip=44, r_knee=56, l_hip=34, l_knee=52, r_abd=8, l_abd=8, head=8),
    K(9, HUG, lean=18, r_hip=26, r_knee=36, l_hip=22, l_knee=34, r_abd=7, l_abd=7), K(12, STANDHUG)], words="steps forward, cups both gloved hands in front of his belly and pulls them in tight, folding over both forearms held against his chest, then stands up straight still hugging his chest")
T["over"] = dict(sides="R", ev=5, keys=[K(0, WIDE), K(2, LOAD, r_sh=20, l_sh=20, r_el=60, l_el=60, r_shabd=16, l_shabd=16), K(4, up(.24, lean=2, r_hip=52, r_knee=76, l_hip=4, l_knee=14, r_sh=146, l_sh=146, r_el=32, l_el=32, r_shabd=2, l_shabd=2)),
    K(5, up(.44, lean=0, r_hip=74, r_knee=94, l_hip=-4, l_knee=16, r_sh=166, l_sh=166, r_el=12, l_el=12, r_shabd=0, l_shabd=0, head=-18)), K(7, up(.2, lean=4, r_hip=52, r_knee=70, l_hip=8, l_knee=20, r_sh=96, l_sh=96, r_el=84, l_el=84, r_shabd=-2, l_shabd=-2)),
    K(9, HUG, lean=22, r_hip=46, r_knee=68, l_hip=40, l_knee=62, r_abd=8, l_abd=8), K(12, STANDHUG)], words="jumps straight up with one knee raised, both gloved hands stretched together high above his head, then pulls both forearms down tight against his chest as he lands and stands up straight")
T["low"] = dict(sides="R", ev=4, keys=[K(0, WIDE), K(2, lean=46, r_hip=40, r_knee=92, l_hip=84, l_knee=92, r_abd=6, l_abd=8, r_sh=62, l_sh=62, r_el=14, l_el=14, r_shabd=0, l_shabd=0, head=-18),
    K(4, lean=58, r_hip=18, r_knee=106, l_hip=98, l_knee=100, r_abd=4, l_abd=8, r_sh=64, l_sh=64, r_el=12, l_el=12, r_shabd=-6, l_shabd=-6, head=-22), K(6.5, HUG, lean=50, r_hip=22, r_knee=108, l_hip=94, l_knee=100, r_abd=4, l_abd=8),
    K(9, HUG, lean=28, r_hip=48, r_knee=82, l_hip=62, l_knee=74, r_abd=6, l_abd=8), K(12, STANDHUG)], words="drops onto one knee, bends right down with both gloved hands low to the grass in front of him, scoops them up tight against his chest, then stands up straight still hugging his chest")
T["tip"] = dict(sides="RL", ev=5, keys=[K(0, WIDE), K(2, LOAD, r_sh=10, l_sh=10, r_el=50, l_el=50, r_shabd=20, l_shabd=20), K(4, up(.3, lean=-4, r_hip=8, r_knee=22, l_hip=48, l_knee=72, r_sh=150, l_sh=96, r_el=24, l_el=50, r_shabd=6, l_shabd=14)),
    K(5, up(.52, lean=-12, r_hip=-12, r_knee=26, l_hip=40, l_knee=66, r_sh=178, l_sh=92, r_el=4, l_el=56, r_shabd=6, l_shabd=18, head=-14)), K(7.5, up(.26, lean=-12, r_hip=-4, r_knee=34, l_hip=24, l_knee=46, r_sh=150, l_sh=70, r_el=24, l_el=50, r_shabd=18, l_shabd=24)),
    K(10, LOAD, lean=20, r_sh=50, l_sh=30, r_el=40, l_el=50, r_shabd=30, l_shabd=30, r_abd=14, l_abd=14), K(12, READY)], words="springs straight up leaning back, one gloved hand stretched as high as he can above his head, his other arm bent, then lands on both feet in a crouch")
T["punch"] = dict(sides="R", ev=4, keys=[K(0, WIDE), K(2, LOAD, r_sh=30, l_sh=30, r_el=122, l_el=122, r_shabd=-2, l_shabd=-2), K(4, up(.38, lean=6, r_hip=78, r_knee=96, l_hip=-2, l_knee=14, r_sh=136, l_sh=136, r_el=8, l_el=8, r_shabd=-5, l_shabd=-5, head=-14)),
    K(6, up(.24, lean=8, r_hip=56, r_knee=70, l_hip=4, l_knee=18, r_sh=118, l_sh=118, r_el=16, l_el=16, r_shabd=0, l_shabd=0)), K(9, LOAD, lean=20, r_hip=46, r_knee=68, l_hip=46, l_knee=68, r_sh=56, l_sh=56, r_el=50, l_el=50, r_shabd=14, l_shabd=14), K(12, READY)],
    words="jumps up with one knee raised and drives both closed fists together forward and up in front of his face, then lands on both feet in a crouch")
T["parry"] = dict(sides="RL", ev=4, keys=[K(0, WIDE), K(2, WIDE, roll=8, lean=18, r_hip=50, r_knee=76, l_abd=22, l_hip=28, l_knee=36, r_sh=40, l_sh=62, r_el=24, l_el=24, r_shabd=56, l_shabd=-24),
    K(4, WIDE, roll=16, spin=14, lean=20, r_hip=58, r_knee=90, r_abd=20, l_abd=24, l_hip=12, l_knee=16, r_sh=34, l_sh=78, r_el=4, l_el=6, r_shabd=74, l_shabd=-46), K(6, WIDE, roll=14, spin=12, lean=18, r_hip=54, r_knee=84, r_abd=18, l_abd=24, l_hip=14, l_knee=20, r_sh=44, l_sh=82, r_el=14, l_el=14, r_shabd=66, l_shabd=-40),
    K(9, WIDE, roll=5, l_abd=20), K(12, WIDE)], words="from a low crouch he leans quickly to one side over one bent leg and thrusts both open gloved hands far out to that side of his body with straight arms, then pushes back up into the crouch")
T["spread"] = dict(sides="R", ev=4, keys=[K(0, WIDE), K(2, WIDE, lean=24, r_hip=64, r_knee=78, l_hip=30, l_knee=60, r_shabd=44, l_shabd=44), K(4, lean=12, r_hip=62, r_knee=112, r_abd=30, l_hip=34, l_knee=20, l_abd=48, r_sh=24, l_sh=24, r_el=12, l_el=12, r_shabd=66, l_shabd=66, head=-8),
    K(8, lean=14, r_hip=64, r_knee=114, r_abd=28, l_hip=36, l_knee=26, l_abd=46, r_sh=28, l_sh=28, r_el=18, l_el=18, r_shabd=60, l_shabd=60, head=-8), K(10, WIDE, r_hip=56, r_knee=86, l_hip=44, l_knee=66), K(12, WIDE)],
    words="rushes a step forward and makes himself big: drops low with one knee to the grass and the other leg stretched out wide, both arms spread wide to the sides, hands open, then gets back up into a crouch")
# v0.21.4 (switch gkout22): how he gives the ball back: thrown overarm, rolled out, kicked from his hands (all three start from the ball at his chest)
OUTS = ("toss", "bowl", "punt")
T["toss"] = dict(sides="R", ev=5, keys=[K(0, STANDHUG), K(2, lean=-6, spin=34, r_sh=52, r_shabd=84, r_el=58, l_sh=84, l_el=10, l_shabd=40, r_hip=-4, r_knee=26, l_hip=34, l_knee=40, r_abd=8, l_abd=6, head=-4),
    K(3.5, lean=-6, spin=26, r_sh=104, r_shabd=62, r_el=52, l_sh=88, l_el=12, l_shabd=36, r_hip=-24, r_knee=26, l_hip=44, l_knee=16, r_abd=8, l_abd=6, head=-6), K(5, lean=14, spin=-8, r_sh=150, r_shabd=10, r_el=12, l_sh=16, l_el=56, l_shabd=16, r_hip=-28, r_knee=30, l_hip=34, l_knee=30, r_abd=6, l_abd=6, head=-10),
    K(7, lean=32, spin=-22, r_sh=66, r_shabd=-22, r_el=14, l_sh=-24, l_el=40, l_shabd=14, r_hip=-22, r_knee=52, l_hip=44, l_knee=40, r_abd=6, l_abd=6, head=-14), K(9, READY, lean=20, r_hip=36, r_knee=58, l_hip=14, l_knee=24, r_sh=30, l_sh=10), K(12, READY)],
    words="stands with both gloved hands at his chest, turns side on and draws his right arm far back at shoulder height while his left arm points ahead, takes a long step onto his left foot and whips his straight right arm over his head and down in front of him like a javelin thrower, then steps up into a ready crouch")
T["bowl"] = dict(sides="R", ev=5, keys=[K(0, STANDHUG), K(2, lean=24, r_sh=-44, r_el=8, r_shabd=12, l_sh=56, l_el=16, l_shabd=12, l_hip=44, l_knee=46, r_hip=-4, r_knee=34, r_abd=6, l_abd=6, head=-10),
    K(3.7, lean=42, r_sh=-14, r_el=4, r_shabd=8, l_sh=50, l_el=24, l_shabd=22, l_hip=82, l_knee=88, r_hip=-6, r_knee=74, r_abd=6, l_abd=8, head=-18), K(5, lean=50, r_sh=34, r_el=4, r_shabd=2, l_sh=34, l_el=30, l_shabd=26, l_hip=90, l_knee=96, r_hip=-8, r_knee=84, r_abd=6, l_abd=8, head=-24),
    K(7, lean=38, r_sh=84, r_el=10, r_shabd=0, l_sh=20, l_el=36, l_shabd=22, l_hip=74, l_knee=80, r_hip=-8, r_knee=70, r_abd=6, l_abd=8, head=-20), K(9, READY, lean=24, l_hip=46, l_knee=56, r_hip=18, r_knee=54, r_sh=52, r_el=30, l_sh=30), K(12, READY)],
    words="stands with both gloved hands at his chest, takes a long low step onto his left foot, bends right down, swings his straight right arm from behind him forward low along the grass like a man bowling, follows through with the arm reaching ahead of him, then gets up into a ready crouch")
T["punt"] = dict(sides="R", ev=5, keys=[K(0, STANDHUG), K(2, lean=12, r_sh=62, l_sh=62, r_el=26, l_el=26, r_shabd=-4, l_shabd=-4, r_hip=-20, r_knee=46, l_hip=28, l_knee=18, r_abd=5, l_abd=5, head=10),
    K(3.7, lean=4, r_sh=34, l_sh=62, r_el=20, l_el=10, r_shabd=24, l_shabd=46, r_hip=-30, r_knee=86, l_hip=10, l_knee=24, r_abd=6, l_abd=4, head=12), K(5, lean=-6, r_sh=-20, l_sh=70, r_el=18, l_el=8, r_shabd=34, l_shabd=56, r_hip=50, r_knee=24, l_hip=4, l_knee=18, r_abd=4, l_abd=4, head=12),
    K(6.5, lean=-12, r_sh=-30, l_sh=84, r_el=20, l_el=10, r_shabd=40, l_shabd=44, r_hip=98, r_knee=12, l_hip=0, l_knee=8, r_abd=2, l_abd=4, head=8), K(8.5, lean=0, r_sh=0, l_sh=50, r_el=30, l_el=24, r_shabd=30, l_shabd=34, r_hip=56, r_knee=44, l_hip=2, l_knee=12, r_abd=5, l_abd=5),
    K(10, lean=10, r_sh=20, l_sh=14, r_el=40, l_el=44, r_shabd=22, l_shabd=22, r_hip=32, r_knee=20, l_hip=-10, l_knee=28, r_abd=6, l_abd=6), K(12, READY)],
    words="stands with both gloved hands at his chest, stretches both hands out in front of him as he steps onto his left foot, then swings his right leg from behind him through and up high in front of his chest with a straight knee, left arm out wide for balance, and steps down into a ready stance")
d22.D.update({k: dict(keys=v["keys"], words=v["words"], ev=v["ev"], loop=v.get("loop")) for k, v in T.items()})


def build(take, view, side):
    f0 = d22.frames; d22.frames = lambda t, s, n=14, up=None: f0(t, s, N, up)
    try: return d22.build(take, view, side)
    finally: d22.frames = f0


def tdir(take, view, side, seed=0): return os.path.join(OUT, take, "%s_%s%s" % (view, side, "_s%d" % seed if seed else ""))


def one(take, view, side, seed=0):
    import plclient as pl
    d = tdir(take, view, side, seed)
    if os.path.exists(d + "/meta.json"): return take, view, side, "kept"
    st, first, kps, fr, gp = BUILT[take, view, side]
    words = (d22.gm.FRONTW if view == "front" else d22.gm.BACKW) + d22.gm.REAL + "athletic man in gloves " + T[take]["words"] + ", alone on the grass"
    for x in d22.gm.BAD: assert x not in " " + words.lower() + " ", (x, words)
    F = kps[:4] + [kps[3]] + kps[4:8] + [kps[7]] + kps[8:]; keep = [i for i in range(len(F)) if i not in (4, 9)]; assert len(F) == 15 and len(keep) == N
    ims, _ = pl.pose_frames(st, first, F, d22.gm.DESC, words[:900], FACE[view], seed=2222 + sum(map(ord, take + view + side)) + seed * 977, tag="v0212_gkstand22_%s_%s_%s_%d" % (take, view, side, seed))
    ims = [pl.lone(ims[i], 25) for i in keep]; os.makedirs(d, exist_ok=True); st.save(d + "/start.png")
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(take=take, view=view, side=side, frames=N, facing=FACE[view], ground=gp, h=[f["h"] for f in fr], ev=T[take]["ev"], loop=T[take].get("loop"), words=words, seed=seed), open(d + "/meta.json", "w"), indent=1)
    return take, view, side, len(ims)


BUILT = {}
if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")]; op = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a)
    cmd = av[0] if av else "dry"; takes = av[1:] or list(T); views = op.get("view", "front,back").split(",")
    for t in takes:
        for v in views:
            for s in T[t]["sides"]: BUILT[t, v, s] = build(t, v, s)
    if cmd == "dry":
        from PIL import Image
        os.makedirs(OUT + "/_dry", exist_ok=True); rows = [d22.g.stick(BUILT[k][2], 150) for k in BUILT]; o = Image.new("RGB", (rows[0].width, 150 * len(rows)))
        for j, r in enumerate(rows): o.paste(r, (0, 150 * j))
        o.save(OUT + "/_dry/all.png"); print(len(rows), o.size, list(BUILT)); sys.exit()
    jobs = [(t, v, s, int(op.get("seed", 0))) for t, v, s in BUILT]; print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:400], flush=True)
