"""World Cup 98 animation library: 40 categories, 25 takes each.
Every category is a motion builder plus a table of options. Hundreds of option mixes are built as stick figures (free),
and greedy farthest-point selection keeps the 25 whose joint paths differ most, so no two takes are near copies.
Right-footed. Prompts describe the body only (no football words). Keepers face the viewer, so left and right read clearly."""
import os, sys, random, itertools
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import numpy as np
import c1_motion3 as m3, c1_motion4 as m4, c1_motion5 as m5, c1_motion6 as m6
from c1_motion3 import seq, add, gait, kick_long, side_foot, RK, TOUCH, ARMS
from c1_motion import world, mirror
from poses import project
N = 25

# ------------------------------------------------------------------------------------------------ shared pieces
ST = dict(r_el=14, l_el=14, r_shabd=12, l_shabd=12, r_abd=4, l_abd=4, r_knee=5, l_knee=5)
def st(**k): return dict(ST, **k)
def R(leg, lean=10, s=1.0, **k):
    p = dict(lean=lean, r_hip=32 * s, r_knee=18, l_hip=-25 * s, l_knee=70, r_sh=-35 * s, l_sh=35 * s, r_el=85, l_el=85)
    return dict(p if leg == "r" else mirror(p), **k)
def loop(keys, n): return m3.sample([(t * n, p) for t, p in keys], n, loop=True)
ARM = {"wide": (dict(r_shabd=65, l_shabd=65, r_el=20, l_el=20), "arms spread wide"),
       "low": (dict(r_shabd=22, l_shabd=22, r_el=35, l_el=35), "arms low"),
       "left high": (dict(l_shabd=115, l_el=15, r_shabd=35, r_el=40), "left arm thrown up high"),
       "both high": (dict(l_shabd=125, r_shabd=125, l_el=20, r_el=20), "both arms thrown up"),
       "back": (dict(l_sh=-45, r_sh=-45, l_el=15, r_el=15, l_shabd=20, r_shabd=20), "arms swept back")}

# ------------------------------------------------------------------------------------------------ standing
IDLE = {
 "hands on hips": (dict(r_sh=-18, l_sh=-18, r_shabd=48, l_shabd=48, r_el=95, l_el=95), "hands on his hips"),
 "loose": (dict(r_shabd=10, l_shabd=10, r_el=15, l_el=15), "arms hanging loose"),
 "arms folded": (dict(r_sh=35, l_sh=35, r_el=95, l_el=95, r_shabd=-25, l_shabd=-25), "arms folded across his chest"),
 "hands on knees": (dict(lean=52, head=-30, r_hip=28, l_hip=28, r_knee=34, l_knee=34, r_sh=45, l_sh=45, r_el=12, l_el=12), "bent over, hands on his knees, catching his breath".replace("catching", "getting")),
 "hands behind": (dict(r_sh=-35, l_sh=-35, r_el=40, l_el=40, r_shabd=-4, l_shabd=-4), "hands behind his back"),
 "stretch arms": (dict(r_sh=165, l_sh=165, r_el=25, l_el=25, lean=-6), "stretching both arms up overhead"),
 "quad stretch": (dict(r_hip=-8, r_knee=130, r_sh=-30, r_el=20, l_shabd=60), "stretching his right thigh, heel held up behind him, left arm out"),
 "arm circle": (dict(r_sh=110, l_sh=-60, r_el=12, l_el=12), "circling his arms to stay loose"),
 "wipe brow": (dict(r_sh=80, r_el=125, r_shabd=8, head=8), "wiping his forehead with his right forearm"),
 "point": (dict(l_sh=88, l_el=6, l_shabd=10), "pointing ahead with his left arm, organising"),
 "shout": (dict(r_sh=70, l_sh=70, r_el=110, l_el=110, r_shabd=10, l_shabd=10, head=-8), "both hands cupped to his mouth, shouting"),
 "boots": (dict(lean=44, head=8, r_hip=85, r_knee=90, l_hip=-2, l_knee=98, r_sh=80, l_sh=80, r_el=15, l_el=15, free=1), "down on one knee, fixing his boot")}
SWAY = {"still": (dict(), .4, "barely moving"), "bounce": (dict(air=.05), 1, "bouncing on his toes"), "rock": (dict(roll=7), 1, "rocking from foot to foot"),
        "look": (dict(twist=32), 1, "turning to look around"), "dip": (dict(r_knee=28, l_knee=28, r_hip=14, l_hip=14), 1, "dipping his knees")}
def idle(v):
    a, (s, _k, _w) = IDLE[v["arms"]][0], SWAY[v["move"]]
    b = st(**a); x = dict(b)
    for k, q in s.items(): x[k] = b.get(k, 0) + q if k not in ("air",) else q
    y = dict(b)
    for k, q in s.items(): y[k] = b.get(k, 0) - q if k in ("roll", "twist") else b.get(k, 0)
    if a.get("free"): x.pop("air", None); x["lean"] = b["lean"] - 8
    return loop([(0, b), (.25, x), (.5, add(b, lean=b.get("lean", 0) + 2)), (.75, y)], 12)
def w_idle(v): return "standing and waiting, %s, %s" % (IDLE[v["arms"]][1], SWAY[v["move"]][2])

def stance(v):
    k, w, ln = v["low"], v["wide"], v["lean"]; a = ARM[v["arms"]][0] if v["arms"] in ARM else dict(r_sh=45, l_sh=45, r_el=70, l_el=70, r_shabd=20, l_shabd=20)
    b = dict(a, lean=ln, head=-ln * .5, r_hip=k * .6, l_hip=k * .6, r_knee=k, l_knee=k, r_abd=w, l_abd=w)
    if v["feet"] == "split": b.update(l_hip=k * .6 + 24, r_hip=k * .6 - 24)
    if v["feet"] == "side on": b.update(yaw=-35)
    m = v["move"]
    if m == "bounce": x, y = add(b, air=.05), add(b, r_knee=k + 12, l_knee=k + 12)
    elif m == "shuffle": x, y = add(b, fwd=.12, l_hip=b["l_hip"] + 12), add(b, fwd=-.06, r_hip=b["r_hip"] + 10)
    else: x, y = add(b, roll=8, twist=10), add(b, roll=-8, twist=-10)
    return loop([(0, b), (.25, x), (.5, b), (.75, y)], 12)
def w_stance(v): return "ready defensive stance, %s, %s feet, %s, %s" % ("crouched very low" if v["low"] > 55 else "knees bent" if v["low"] > 30 else "upright and alert", v["feet"], ARM[v["arms"]][1] if v["arms"] in ARM else "hands up in front", {"bounce": "bouncing on his toes", "shuffle": "shuffling his feet", "sway": "swaying side to side"}[v["move"]])

# ------------------------------------------------------------------------------------------------ gaits
def gaiter(n, **fix): return lambda v: gait(dict({k: x for k, x in v.items() if k != "touch"}, n=n, **fix), TOUCH[v["touch"]] if v.get("touch") else None)
def w_gait(kind):
    def f(v):
        w = ["%s" % kind, "long reaching strides" if v["stride"] >= v["_hi"] * .85 else "short quick steps" if v["stride"] <= v["_hi"] * .6 else "smooth strides"]
        w.append("leaning far forward" if v["lean"] > 17 else "leaning back, chest out" if v["lean"] < 0 else "upright posture" if v["lean"] < 6 else "leaning into each step")
        if v["knee"] > 1.3: w.append("very high knees")
        if v["heel"] > 1.25: w.append("heels flicking up behind")
        w.append("arms flung out wide" if v["sb"] > 28 else "arms swinging across his chest" if v["cross"] > 20 else "arms hanging almost straight" if v["el"] < 45 else "arms pumping hard" if v["arm"] > 55 else "compact arms")
        if v["roll"] > 5: w.append("shoulders rolling side to side")
        if v["head"] > 8: w.append("head down")
        if v["head"] < -5: w.append("head up, scanning")
        if v["air"] > .09: w.append("springing high off every step")
        return ", ".join(w)
    return f
def gaitopts(hi, stride, lean, knee, heel, arm, air, **more):
    o = dict(stride=stride, lean=lean, knee=knee, heel=heel, arm=arm, air=air, el=[40, 75, 95, 110], sb=[0, 12, 34], cross=[-10, 6, 28], twist=[6, 14, 24], roll=[1, 4, 9], bob=[.3, .7, 1.1], head=[-8, 0, 12], hb=[2, 6], _hi=[hi])
    o.update(more); return o

# ------------------------------------------------------------------------------------------------ kicks
def w_kick(kind):
    def f(v):
        w = [kind, {0: "from a standstill", 1: "one step in", 2: "a two-stride run-up", 3: "a long curved run-up"}[v["app"]]]
        if v["skip"]: w.append("a little skip step")
        w.append("leaning well back" if v["lb"] > 13 else "body leaning forward" if v["lb"] < -3 else "balanced upright")
        w.append("huge high backswing" if v["bs"] > 60 else "short snappy backlift" if v["bs"] < 45 else "full backswing")
        w.append("left arm flung high" if v["arm"] > 100 else "arms out for balance")
        w.append("right leg follows through above his waist" if v["hi"] > 92 else "short punchy follow-through" if v["hi"] < 66 else "clean follow-through")
        w.append({"right": "hopping onto the right foot", "run": "running straight on", "fall": "falling away onto the grass", "plant": "holding the finish"}[v["land"]])
        return ", ".join(w)
    return f
def kickopts(lb, bs, hi, wrap, yaw): return dict(app=[0, 1, 2, 3], yaw=yaw, lb=lb, roll=[2, 10, 20], arm=[60, 85, 118], bs=bs, hi=hi, wrap=wrap, land=["right", "run", "plant", "fall"], skip=[0, 0, 1], lift=[.3, 1, 1.8], bound=[.04, .12])
def w_side(kind):
    def f(v): return "%s of the right leg: foot turned out, %s, %s backswing, %s, %s, %s" % (kind, {"stand": "from standing", "walk": "walking up", "jog": "jogging in", "run": "running in"}[v["app"]], "big" if v["bs"] > 45 else "tiny" if v["bs"] < 26 else "easy", "arched over the foot" if v["lean"] > 16 else "upright" if v["lean"] < 6 else "leaning in", {"wide": "both arms wide", "left_up": "left arm up", "low": "arms low", "both_up": "both arms up"}[v["arms"]], {"step": "steps on", "hold": "holds the finish", "hop": "hops through", "jog": "jogs on", "settle": "settles back"}[v["finish"]])
    return f

def volley(v):
    k, a, h = v["kind"], ARM[v["arms"]][0], v["air"]
    p = [(0, {"run": R("l"), "wait": st(), "back": st(lean=-4, r_hip=-14, r_knee=24, fwd=0)}[v["app"]])]
    if v["app"] == "run": p += [(2, R("r", air=.03))]
    if v["app"] == "back": p += [(2, st(lean=-6, l_hip=-14, l_knee=24, fwd=-.12))]
    if k == "side":
        p += [(2, dict(a, roll=-16, lean=-4, l_knee=22, r_hip=-10, r_abd=40, r_knee=95, twist=-25)), (2, dict(a, roll=-34, air=h * .4, l_knee=18, r_hip=12, r_abd=72, r_knee=85, twist=-22)),
              (1, dict(a, roll=-38, air=h * .4, l_knee=14, r_hip=42, r_abd=70, r_knee=12, twist=15)), (2, dict(a, roll=-22, l_knee=24, r_hip=72, r_abd=35, r_knee=18, twist=42)), (2, st(lean=6, l_knee=24, r_hip=14, twist=24))]
    if k == "laces":
        p += [(2, dict(a, lean=2, l_hip=12, l_knee=26, r_hip=-42, r_knee=105)), (1.5, dict(a, lean=-8, l_knee=24, r_hip=20, r_knee=88)), (1, dict(a, lean=-14, air=h * .5, l_knee=14, r_hip=64, r_knee=14)),
              (2, dict(a, lean=-18, air=h * .6, l_knee=14, r_hip=98, r_knee=10)), (2, dict(a, lean=0, l_hip=-10, l_knee=30, r_hip=28, r_knee=24))]
    if k == "half":
        p += [(2, dict(a, lean=8, l_hip=22, l_knee=44, r_hip=-46, r_knee=110)), (1.5, dict(a, lean=20, head=10, l_hip=14, l_knee=48, r_hip=4, r_knee=62)), (1, dict(a, lean=20, head=8, l_hip=6, l_knee=40, r_hip=34, r_knee=14)),
              (2, dict(a, lean=12, l_hip=-8, l_knee=34, r_hip=62, r_knee=8)), (2, R("r", 10))]
    if k == "jumping":
        p += [(2, dict(lean=14, l_hip=44, l_knee=64, r_hip=-8, r_knee=60, l_sh=-30, r_sh=-30)), (2, dict(a, lean=-8, air=.22 + h, l_hip=70, l_knee=80, r_hip=-20, r_knee=110)), (1, dict(a, lean=-18, air=.3 + h, l_hip=20, l_knee=70, r_hip=82, r_knee=8)),
              (2, dict(a, lean=-8, air=.12, l_hip=10, l_knee=50, r_hip=70, r_knee=22)), (2, dict(a, lean=16, l_hip=40, l_knee=62, r_hip=34, r_knee=60))]
    if k == "bicycle":
        p += [(2, dict(lean=6, l_hip=30, l_knee=60, r_hip=10, r_knee=50, r_sh=-30, l_sh=-30)), (2, dict(pitch=-40, lean=-6, air=.4 + h, free=1, l_hip=95, l_knee=40, r_hip=10, r_knee=70, r_shabd=60, l_shabd=60)),
              (1.5, dict(pitch=-82, air=.5 + h, free=1, l_hip=70, l_knee=60, r_hip=112, r_knee=8, r_shabd=70, l_shabd=70)), (2, dict(pitch=-92, air=.22, free=1, l_hip=80, l_knee=50, r_hip=84, r_knee=20, r_sh=-40, l_sh=-40, r_shabd=40, l_shabd=40)),
              (2, dict(pitch=-88, free=1, l_hip=45, l_knee=70, r_hip=35, r_knee=50, r_sh=-20, l_sh=-20, r_shabd=50, l_shabd=50))]
    if k == "stretch":
        p += [(2, dict(a, lean=16, l_hip=50, l_knee=66, r_hip=-30, r_knee=50)), (2, dict(a, lean=-14, air=.1 + h, l_hip=-20, l_knee=80, r_hip=86, r_knee=14)), (1, dict(a, lean=-24, air=.12, free=1, l_hip=-10, l_knee=95, r_hip=94, r_knee=2)),
              (2, dict(lean=-40, free=1, l_hip=40, l_knee=112, r_hip=76, r_knee=8, r_sh=-40, l_sh=-40)), (2, dict(lean=-34, free=1, l_hip=55, l_knee=110, r_hip=70, r_knee=22, r_sh=-36, l_sh=-36))]
    return seq(p, 15)
def w_volley(v): return "a martial artist practising alone, raising his right leg: %s, %s, %s" % ({"side": "leans right over to his left and swings the right leg round at hip height", "laces": "leans back and swings the right leg straight up through", "half": "crouches over and snaps the right leg through low", "jumping": "leaps and extends the right leg at the top of the jump", "bicycle": "flips backwards into the air, legs scissoring overhead, lands on his back", "stretch": "lunges and stretches the right leg out high, sliding down onto the grass"}[v["kind"]], ARM[v["arms"]][1], {"run": "from a run", "wait": "standing", "back": "backing up first"}[v["app"]])

def chest(v):
    a, b, h = ARM[v["arms"]][0], v["bend"], v["air"]
    p = [(0, {"run": R("l", 8), "wait": st(), "back": st(lean=-4)}[v["app"]])]
    if v["app"] == "back": p += [(2, st(lean=-4, r_hip=-16, r_knee=26, fwd=-.1))]
    split = dict(l_hip=24, r_hip=-18) if v["feet"] == "split" else dict(l_abd=12, r_abd=12)
    if h: p += [(1.5, dict(lean=14, r_hip=40, l_hip=40, r_knee=70, l_knee=70, r_sh=-30, l_sh=-30))]
    p += [(2, dict(a, **split, lean=-b, head=b + 14, r_knee=30, l_knee=34, air=h)), (1, dict(a, **split, lean=-b * 1.1, head=b + 22, r_knee=40, l_knee=44, air=h * .9)),
          (2, dict(a, **split, lean=10, head=26, r_knee=44, l_knee=46))]
    e = v["end"]
    if e == "sole": p += [(2, dict(a, lean=8, head=24, l_knee=26, r_hip=44, r_knee=52)), (2, dict(a, lean=8, head=22, l_knee=22, r_hip=28, r_knee=30))]
    if e == "inside": p += [(2, dict(a, lean=10, head=24, l_knee=26, r_hip=26, r_knee=40, r_abd=24)), (2, st(lean=6, head=14, r_hip=12, r_knee=18))]
    if e == "go": p += [(2, dict(lean=14, head=12, l_hip=-18, l_knee=26, r_hip=44, r_knee=40, l_sh=30, r_sh=-30, r_el=80, l_el=80)), (2, R("l", 16))]
    if e == "turn": p += [(2, dict(a, lean=8, yaw=-60, l_knee=30, r_hip=26, r_knee=40)), (2, R("l", 12, yaw=-120))]
    if e == "knee": p += [(2, dict(a, lean=0, head=24, l_knee=22, r_hip=78, r_knee=88)), (2, st(lean=6, head=20, r_hip=16, r_knee=24))]
    return seq(p, 15)
def w_chest(v): return "leaning back with his chest pushed out towards the sky, then folding forward to look down at his feet: %s, %s, %s, then %s" % ({"run": "on the run", "wait": "standing", "back": "backing up"}[v["app"]], "jumps and arches back" if v["air"] else "leans far back" if v["bend"] > 24 else "leans back a little", ARM[v["arms"]][1], {"sole": "lowers the sole of his right foot softly", "inside": "turns his right foot out and down softly", "go": "bursts forward", "turn": "spins away", "knee": "lifts his right knee softly"}[v["end"]])

def slide(v):
    """leads with the feet: drops onto the hip, lead leg straight out in front, body leaning back behind the feet"""
    ll = v["lead"]; d = v["dist"]; rl = v["roll"]; bk = v["back"]
    p = [(0, R("l", 14, 1.1))]
    if v["app"] > 1: p += [(1.5, R("r", 16, 1.1, air=.03, fwd=.12))]
    f = .14 * v["app"]
    if ll == "right": L = dict(r_hip=88, r_knee=v["kn"], l_hip=46, l_knee=118)
    elif ll == "left": L = dict(l_hip=88, l_knee=v["kn"], r_hip=46, r_knee=118)
    else: L = dict(r_hip=90, r_knee=v["kn"] + 4, l_hip=78, l_knee=v["kn"] + 14, r_abd=12, l_abd=12)
    ar = ARM[v["arms"]][0]
    p += [(1.5, dict(lean=-10, r_hip=62 if ll != "left" else 10, r_knee=24 if ll != "left" else 90, l_hip=10 if ll != "left" else 62, l_knee=92 if ll != "left" else 24, fwd=f + .1, r_sh=-20, l_sh=-20, r_shabd=40, l_shabd=40)),
          (1.5, dict(ar, **L, lean=-bk * .7, roll=rl * .6, free=1, fwd=f + d * .35)), (2, dict(ar, **L, lean=-bk, roll=rl, free=1, head=bk * .5, fwd=f + d * .75)),
          (2, dict(ar, **L, lean=-bk, roll=rl, free=1, head=bk * .5, fwd=f + d))]
    e = v["end"]; f += d
    if e == "stay": p += [(3, dict(ar, **L, lean=-bk * .8, roll=rl, free=1, fwd=f + .04))]
    if e == "up": p += [(2, dict(lean=14, r_hip=88, r_knee=100, l_hip=10, l_knee=110, free=1, l_sh=-20, r_sh=30, fwd=f + .04)), (2, dict(lean=22, r_hip=44, r_knee=50, l_hip=-10, l_knee=40, r_sh=-20, l_sh=20, r_el=60, l_el=60, fwd=f + .1))]
    if e == "roll": p += [(2, dict(roll=rl + (55 if rl >= 0 else -55), free=1, r_hip=70, l_hip=70, r_knee=90, l_knee=90, r_sh=40, l_sh=40, r_el=80, l_el=80, fwd=f)), (2, dict(lean=55, free=1, r_hip=80, l_hip=80, r_knee=112, l_knee=112, r_sh=60, l_sh=60, fwd=f))]
    if e == "kneel": p += [(2, dict(lean=12, r_hip=80, r_knee=92, l_hip=0, l_knee=100, free=1, r_sh=20, l_sh=-10, fwd=f)), (2, dict(lean=6, r_hip=86, r_knee=92, l_hip=-4, l_knee=98, free=1, fwd=f))]
    return seq(p, 15)
def w_slide(v): return "a man slipping and sliding along the grass feet first: %s stretched out in front, hip on the ground, body leaning back behind his feet, %s, %s, then %s" % ({"right": "right leg", "left": "left leg", "both": "both legs"}[v["lead"]], "a long slide" if v["dist"] > .8 else "a short sharp slide", ARM[v["arms"]][1], {"stay": "stays down", "up": "springs back up to his feet", "roll": "rolls over", "kneel": "comes up onto one knee"}[v["end"]])

def header(v):
    k, a, h = v["kind"], ARM[v["arms"]][0], v["air"]; p = [(0, {"run": R("l"), "wait": st(), "back": st(lean=-4)}[v["app"]])]
    if v["app"] == "run": p += [(1.5, R("r"))]
    if k == "stand": p += [(2, dict(a, lean=-18, head=-8, l_hip=20, r_hip=-14, r_knee=24, l_knee=24)), (1.5, dict(a, lean=24, head=14, l_hip=20, r_hip=-20, r_knee=24, l_knee=24, twist=v["tw"])), (2, dict(a, lean=14, head=6, l_hip=16, r_hip=-8, r_knee=16, l_knee=16))]
    if k in ("jump", "hang"):
        L = dict(r_hip=-14, l_hip=-14, r_knee=80, l_knee=80) if k == "hang" else dict(l_hip=-8, l_knee=40, r_hip=64, r_knee=84)
        p += [(1.5, dict(lean=18, r_hip=46, l_hip=46, r_knee=80, l_knee=80, r_sh=-40, l_sh=-40)), (2, dict(a, **L, lean=-20, head=-12, air=.3 + h)), (1, dict(a, **L, lean=20, head=20, air=.32 + h, twist=v["tw"])), (2, dict(a, lean=14, air=.1, r_hip=20, l_hip=20, r_knee=40, l_knee=40)), (2, dict(lean=20, r_hip=46, l_hip=42, r_knee=72, l_knee=68))]
    if k == "dive": p += [(1.5, dict(lean=40, r_hip=-20, r_knee=20, l_hip=40, l_knee=60, r_sh=60, l_sh=60)), (2, dict(pitch=72, air=.28 + h, free=1, r_hip=-12, l_hip=-4, r_knee=24, l_knee=40, r_sh=-40, l_sh=-40, r_shabd=40, l_shabd=40, head=-34, fwd=.4)), (1.5, dict(pitch=84, air=.2, free=1, r_knee=40, l_knee=26, r_sh=40, l_sh=40, head=-20, fwd=.65)), (3, dict(pitch=90, free=1, r_knee=44, l_knee=30, r_sh=120, l_sh=120, r_el=60, l_el=60, head=-20, fwd=.8))]
    if k == "flick": p += [(2, dict(a, lean=8, r_knee=34, l_knee=34, r_hip=18, l_hip=18)), (2, dict(a, lean=-8, head=-6, air=.12 + h, r_knee=20, l_knee=40)), (1.5, dict(a, lean=-24, head=-34, air=.1 + h, r_knee=20, l_knee=30, twist=v["tw"])), (2, dict(a, lean=-4, r_knee=30, l_knee=30))]
    return seq(p, 15)
def w_header(v): return "nodding his head hard: %s, %s%s" % ({"stand": "feet on the ground, arches back and snaps his forehead forward", "jump": "leaps off the left foot with the right knee up and snaps his forehead forward", "hang": "hangs in the air with his heels tucked up behind, then thrusts his forehead through", "dive": "dives forward full length, forehead first, and slides on his chest", "flick": "arches and tips his head right back"}[v["kind"]], ARM[v["arms"]][1], ", twisting his neck to one side" if abs(v["tw"]) > 10 else "")

def trap(v):
    k, a = v["kind"], ARM[v["arms"]][0]; p = [(0, {"run": R("l", 8), "wait": st(), "walk": st(l_hip=14, r_hip=-12, r_knee=20)}[v["app"]])]
    hi = {"inside": dict(r_hip=34, r_knee=40, r_abd=34), "sole": dict(r_hip=54, r_knee=46), "laces": dict(r_hip=70, r_knee=24), "outside": dict(r_hip=36, r_knee=44, r_abd=-18, twist=14), "thigh": dict(r_hip=88, r_knee=96), "heel": dict(r_hip=-34, r_knee=88), "high": dict(r_hip=104, r_knee=28)}[k]
    lo = {"inside": dict(r_hip=-4, r_knee=30, r_abd=30), "sole": dict(r_hip=32, r_knee=36), "laces": dict(r_hip=22, r_knee=16), "outside": dict(r_hip=16, r_knee=30, r_abd=-10), "thigh": dict(r_hip=48, r_knee=70), "heel": dict(r_hip=-8, r_knee=50), "high": dict(r_hip=26, r_knee=16)}[k]
    b = v["bend"]
    p += [(2, dict(a, lean=0 if k in ("high", "thigh") else 8, head=12, l_knee=b, l_hip=b * .4, **hi)), (1.5, dict(a, lean=4, head=16, l_knee=b + 6, l_hip=b * .4, **{q: hi[q] * .85 if q != "twist" else hi[q] for q in hi})), (2, dict(a, lean=10, head=20, l_knee=b + 14, l_hip=b * .6, **lo))]
    e = v["end"]
    if e == "settle": p += [(3, st(lean=4, head=10))]
    if e == "go": p += [(2, R("r", 16)), (2, R("l", 18, air=.03))]
    if e == "turn": p += [(2, st(lean=10, yaw=-70, r_knee=40, l_knee=30)), (2, R("l", 14, yaw=-150))]
    if e == "shield": p += [(3, dict(lean=20, yaw=30, l_shabd=70, r_shabd=60, l_el=30, r_el=30, r_knee=50, l_knee=50, r_hip=20, l_hip=34))]
    return seq(p, 15)
def w_trap(v): return "a soft control step: %s, %s, %s, then %s" % ({"inside": "lifts the right foot turned out then draws his foot back softly", "sole": "presses the sole of the right foot down in front", "laces": "lifts the right foot straight out then lowers his foot slowly", "outside": "lifts the right foot across then sweeps his foot outwards", "thigh": "raises the right thigh level then lowers his foot softly", "heel": "flicks the right heel up behind him", "high": "stretches the right foot up very high then lowers his foot slowly"}[v["kind"]], ARM[v["arms"]][1], "low" if v["bend"] > 30 else "upright", {"settle": "settles", "go": "bursts away", "turn": "spins away", "shield": "shields with his body"}[v["end"]])

def throwin(v):
    f = v["feet"]; b = v["bend"]; up = dict(r_sh=172 + v["back"], l_sh=172 + v["back"], r_el=v["el"], l_el=v["el"], r_shabd=-4, l_shabd=-4)
    F = {"together": dict(r_hip=4, l_hip=4), "split": dict(l_hip=24, r_hip=-22, r_knee=22), "wide": dict(r_abd=16, l_abd=16)}[f]
    p = [(0, dict(r_sh=60, l_sh=60, r_el=90, l_el=90, r_shabd=-10, l_shabd=-10))]
    hold = dict(r_sh=165, l_sh=165, r_el=60, l_el=60)
    for i in range(v["run"]): p += [(2, dict(R("r" if i % 2 else "l", 4, .8), **hold))]
    p += [(2, dict(F, **up, lean=-b, l_knee=18)), (2, dict(F, **add(up, r_el=v["el"] + 18, l_el=v["el"] + 18), lean=-b * 1.15, l_knee=26)), (1.5, dict(F, lean=b * .4, r_sh=150, l_sh=150, r_el=12, l_el=12, l_knee=14)),
          (1.5, dict(F, lean=b * .9 + 6, r_sh=96, l_sh=96, r_el=6, l_el=6, l_knee=12)), (2, dict(F, lean=b * .7 + 4, r_sh=58, l_sh=58, r_el=10, l_el=10, l_knee=10))]
    if v["end"] == "step": p += [(2, R("r", 8))]
    if v["end"] == "hop": p += [(1.5, st(lean=14, r_knee=30, l_knee=30, air=.04)), (1.5, st(lean=6))]
    return seq(p, 15)
def w_throwin(v): return "a two-handed overhead throw from the touchline, both hands empty and together: %s, feet %s, %s, both arms swing from behind his head to straight out in front, %s" % ({0: "standing", 1: "one step", 2: "two steps", 3: "a run-up"}[v["run"]], v["feet"], "arches far back" if v["bend"] > 22 else "leans back", {"stay": "stays planted", "step": "steps on", "hop": "hops forward"}[v["end"]])

def stand_tackle(v):
    a = ARM[v["arms"]][0]; k, lo = v["kind"], v["low"]; p = [(0, {"run": R("l", 12), "jockey": dict(a, lean=16, r_knee=40, l_knee=40, r_hip=24, l_hip=24, r_abd=10, l_abd=10)}[v["app"]])]
    if k == "poke": p += [(2, dict(a, lean=8, l_hip=20, l_knee=lo, r_hip=-12, r_knee=50)), (1.5, dict(a, lean=-4, l_hip=30, l_knee=lo + 20, r_hip=66, r_knee=6)), (2, dict(a, lean=10, l_hip=20, l_knee=lo, r_hip=30, r_knee=24))]
    if k == "block": p += [(2, dict(a, lean=14, l_hip=24, l_knee=lo, r_hip=-30, r_knee=60, r_abd=20)), (1.5, dict(a, lean=24, l_hip=26, l_knee=lo + 10, r_hip=24, r_knee=26, r_abd=34)), (2.5, dict(a, lean=28, l_hip=10, l_knee=lo, r_hip=34, r_knee=20, r_abd=26))]
    if k == "lunge": p += [(2, dict(a, lean=10, l_hip=-10, l_knee=40, r_hip=40, r_knee=40)), (2, dict(a, lean=6, l_hip=-34, l_knee=50, r_hip=78, r_knee=28, fwd=.2)), (2, dict(a, lean=20, l_hip=-30, l_knee=66, r_hip=84, r_knee=74, fwd=.3))]
    if k == "barge": p += [(2, dict(lean=20, roll=-8, r_sh=-20, l_sh=10, r_el=90, l_el=90, l_hip=30, l_knee=30, r_hip=-20, r_knee=50)), (2, dict(lean=22, roll=26, twist=26, r_sh=10, l_sh=-10, r_el=110, l_el=70, r_hip=26, r_knee=40, l_hip=-20, l_knee=30)), (2, dict(lean=14, roll=10, r_hip=-20, r_knee=60, l_hip=30, l_knee=20))]
    if k == "hook": p += [(2, dict(a, lean=10, l_hip=14, l_knee=lo, r_hip=20, r_knee=30, r_abd=46)), (1.5, dict(a, lean=16, l_hip=20, l_knee=lo + 10, r_hip=44, r_knee=20, r_abd=-18, twist=-24)), (2, dict(a, lean=12, l_knee=lo, r_hip=-10, r_knee=56, r_abd=-14, twist=-10))]
    p += {"go": [(2, R("r", 14)), (2, R("l", 16))], "hold": [(3, dict(a, lean=16, r_knee=44, l_knee=44, r_hip=26, l_hip=26, r_abd=10, l_abd=10))]}[v["end"]]
    return seq(p, 15)
def w_stand_tackle(v): return "a low lunging step: %s, %s, %s, then %s" % ({"poke": "pokes the right toe out in front", "block": "swings the right foot in low and hard", "lunge": "lunges deep onto the right leg", "barge": "leans in with a shoulder barge", "hook": "hooks the right leg round and across"}[v["kind"]], ARM[v["arms"]][1], "running in" if v["app"] == "run" else "jockeying low", "drives away" if v["end"] == "go" else "stays in a low stance")

CEL = {"fist pump": ([dict(lean=-6, r_sh=150, r_el=95, l_sh=20), dict(lean=16, r_sh=60, r_el=110, r_knee=40, l_knee=40, r_hip=20, l_hip=20), dict(lean=-8, r_sh=160, r_el=60)], "pumping his right fist"),
       "both arms up": ([dict(r_sh=170, l_sh=170, r_shabd=20, l_shabd=20), dict(lean=-12, r_sh=175, l_sh=175, r_shabd=34, l_shabd=34, air=.1), dict(r_sh=170, l_sh=170, r_shabd=20, l_shabd=20)], "both arms raised to the sky"),
       "leap punch": ([dict(lean=14, r_knee=80, l_knee=80, r_hip=44, l_hip=44, r_sh=-30, l_sh=-30), dict(lean=-6, air=.45, r_sh=175, r_el=8, l_hip=74, l_knee=96, l_sh=30), dict(lean=10, r_knee=50, l_knee=50, r_hip=30, l_hip=30)], "leaping and punching the air"),
       "knee slide": ([dict(lean=-6, free=1, r_hip=-4, l_hip=-4, r_knee=95, l_knee=95, fwd=.3, r_shabd=80, l_shabd=80), dict(lean=-26, head=-10, free=1, r_hip=-8, l_hip=-8, r_knee=104, l_knee=104, fwd=.8, r_shabd=110, l_shabd=110), dict(lean=-30, head=-14, free=1, r_hip=-8, l_hip=-8, r_knee=106, l_knee=106, fwd=1.0, r_shabd=120, l_shabd=120)], "sliding on both knees, arms wide"),
       "aeroplane": ([dict(R("r", 14), r_sh=0, l_sh=0, r_shabd=88, l_shabd=88, r_el=4, l_el=4, roll=16), dict(R("l", 14), r_sh=0, l_sh=0, r_shabd=88, l_shabd=88, r_el=4, l_el=4, roll=-16), dict(R("r", 14), r_sh=0, l_sh=0, r_shabd=88, l_shabd=88, r_el=4, l_el=4, roll=16)], "running with arms out like an aeroplane, swooping"),
       "hand to ear": ([dict(lean=8, r_sh=80, r_el=130, r_shabd=20, twist=20), dict(lean=14, r_sh=84, r_el=130, r_shabd=24, twist=34), dict(lean=10, l_sh=80, l_el=130, l_shabd=20, twist=-26)], "cupping a hand to his ear to the crowd"),
       "point to sky": ([dict(lean=-10, head=-20, r_sh=172, r_el=4, l_sh=172, l_el=4), dict(lean=-14, head=-26, r_sh=174, r_el=4, l_sh=174, l_el=4, r_hip=60, r_knee=70), dict(lean=-10, head=-22, r_sh=172, r_el=4, l_sh=172, l_el=4)], "head back, pointing both hands to the sky"),
       "prayer": ([dict(lean=20, free=1, r_hip=80, r_knee=92, l_hip=0, l_knee=98, r_sh=50, l_sh=50, r_el=80, l_el=80), dict(lean=34, head=20, free=1, r_hip=84, r_knee=94, l_hip=0, l_knee=98, r_sh=56, l_sh=56, r_el=88, l_el=88), dict(lean=14, free=1, r_hip=82, r_knee=92, l_hip=-2, l_knee=98, r_shabd=70, l_shabd=70)], "dropping to one knee, head bowed, then opening his arms"),
       "dance": ([dict(roll=14, r_hip=40, r_knee=60, r_sh=80, l_sh=-30, r_el=80, l_el=80, twist=20), dict(roll=-14, l_hip=40, l_knee=60, l_sh=80, r_sh=-30, r_el=80, l_el=80, twist=-20), dict(roll=14, r_hip=40, r_knee=60, r_sh=80, l_sh=-30, r_el=80, l_el=80, twist=20)], "a swaying dance, hips swinging"),
       "dive on belly": ([dict(lean=40, r_hip=-10, l_hip=30, l_knee=40, r_sh=90, l_sh=90), dict(pitch=80, free=1, air=.16, r_sh=165, l_sh=165, fwd=.3), dict(pitch=90, free=1, r_sh=170, l_sh=170, r_knee=40, fwd=.5, head=-24)], "diving forward onto his belly, sliding with arms outstretched"),
       "chest beat": ([dict(lean=-8, r_sh=40, r_el=120, l_shabd=60), dict(lean=-12, l_sh=40, l_el=120, r_shabd=60), dict(lean=-16, head=-16, r_shabd=85, l_shabd=85)], "beating his chest and roaring"),
       "spin jump": ([dict(lean=10, r_knee=70, l_knee=70, r_hip=40, l_hip=40, yaw=-40), dict(air=.35, yaw=-180, r_shabd=40, l_shabd=40, r_knee=30), dict(yaw=-330, lean=4, r_abd=18, l_abd=18, r_sh=-20, l_sh=-20, r_shabd=34, l_shabd=34)], "a spinning jump landing with legs wide and arms thrown down")}
def celebrate(v):
    A, B = CEL[v["first"]][0], CEL[v["then"]][0]
    p = [(0, R("l", 10) if v["app"] == "run" else st())] + ([(1.5, R("r", 10))] if v["app"] == "run" else [])
    p += [(2, A[0]), (2.5, A[1]), (2.5, A[2])]
    if v["then"] != v["first"]: p += [(2.5, B[1]), (2, B[2])]
    return seq(p, 15)
def w_celebrate(v): return "celebrating: %s%s%s" % ("running, then " if v["app"] == "run" else "", CEL[v["first"]][1], "" if v["then"] == v["first"] else ", then " + CEL[v["then"]][1])

# ------------------------------------------------------------------------------------------------ keeper
REACH = dict(m5.ONE, both=dict(r_sh=165, l_sh=158, r_shabd=30, l_shabd=18, r_el=6, l_el=10), both_low=dict(r_sh=110, l_sh=100, r_shabd=55, l_shabd=30, r_el=8, l_el=12),
             hug=dict(r_sh=80, l_sh=75, r_el=85, l_el=85, r_shabd=26, l_shabd=10), palms=dict(r_sh=150, l_sh=145, r_shabd=45, l_shabd=32, r_el=4, l_el=6), scoop=dict(r_sh=60, l_sh=58, r_el=30, l_el=30, r_shabd=40, l_shabd=24))
HANDW = {"near": "only the nearer hand reaching, other arm tucked", "near_low": "the nearer hand reaching low, other arm tucked", "near_high": "the nearer hand stretched as high as possible", "top": "the top hand arching over his head at full stretch",
         "trail": "one hand reaching, the other arm flung back behind him", "wrist": "one stiff arm with a strong wrist", "both": "both hands together at full stretch", "both_low": "both hands low along the grass", "hug": "both arms folding in to his chest", "palms": "both palms pushing out hard", "scoop": "both hands scooping low"}
ENDW = {"curl": "lands on his side and curls up", "stretched": "lands stretched out on his side", "front": "rolls over onto his front", "back": "lands twisted on his back", "knees": "slides and comes up onto his knees", "spring": "lands and springs up onto one knee"}
def dive(v):
    """to his own right; left-side categories mirror it"""
    h, L, stp, rc, ar, sc, tv = v["h"], v["roll"], v["step"], REACH[v["hand"]], v.get("arch", 0), v.get("scissor", 0), v.get("travel", 1.0)
    p = [(0, RK)]; pre = v.get("pre", "none"); s0 = 0
    if pre == "shuffle": p += [(1.5, dict(RK, side=.08, r_abd=14)), (1, dict(RK, side=.12, l_abd=6))]; s0 = .12
    if pre == "cross": p += [(2, dict(RK, side=.1, l_abd=-18, l_hip=50, r_abd=8))]; s0 = .1
    if pre == "hop": p += [(1.5, dict(RK, air=.06, r_knee=40, l_knee=40))]
    p += [(1.5, dict(lean=14, side=s0 + .12 * stp, r_abd=28 * stp, r_hip=36, r_knee=58, l_hip=30, l_knee=55, r_sh=30, l_sh=30, r_el=50, l_el=50, roll=6)),
          (1.5, dict(lean=12, side=s0 + .22 * stp, r_hip=-5, r_knee=10, r_abd=20, l_hip=70, l_knee=80, r_sh=rc["r_sh"] * .7, l_sh=rc["l_sh"] * .7, r_el=25, l_el=30, roll=L * .4, air=h * .35, free=1, head=-8))]
    legs = dict(r_hip=-6 - sc * 22, r_knee=10 + v.get("tuck", 0), l_hip=26 + sc * 34, l_knee=34 + sc * 22 + v.get("tuck", 0) * .6, l_abd=sc * 24, r_abd=-sc * 6, twist=v.get("tw", 0))
    p += [(2, dict(rc, **legs, roll=L * .85, air=h, free=1, lean=-ar * .7, side=s0 + .46 * tv, head=-10)), (1.5, dict(rc, **legs, roll=L, air=h * .92, free=1, lean=-ar, side=s0 + .68 * tv, head=-14)),
          (1.5, dict(rc, roll=min(92, L + 8), air=h * .35, free=1, r_hip=10, r_knee=20, l_hip=30, l_knee=45, lean=-ar * .4, side=s0 + .8 * tv)),
          (1.5, dict(roll=90, free=1, r_hip=25, r_knee=35, l_hip=35, l_knee=55, r_sh=rc["r_sh"] * .65, l_sh=rc["l_sh"] * .65, r_el=45, l_el=60, side=s0 + .85 * tv))]
    s1 = s0 + .85 * tv; e = v["end"]
    p += {"curl": [(2.5, dict(roll=90, free=1, r_hip=62, r_knee=95, l_hip=58, l_knee=92, r_sh=38, l_sh=38, r_el=140, l_el=140, lean=30, side=s1))],
          "stretched": [(2.5, dict(roll=90, free=1, r_hip=16, r_knee=22, l_hip=24, l_knee=34, r_sh=135, l_sh=80, r_el=35, l_el=70, side=s1))],
          "front": [(2.5, dict(roll=90, pitch=55, free=1, r_hip=15, r_knee=30, l_hip=15, l_knee=35, r_sh=70, l_sh=60, r_el=125, l_el=135, side=s1 + .05))],
          "back": [(2.5, dict(roll=78, lean=-30, twist=-30, free=1, r_hip=45, r_knee=60, l_hip=70, l_knee=80, r_sh=120, l_sh=90, r_el=50, l_el=60, side=s1))],
          "knees": [(2, dict(roll=45, lean=40, free=1, r_hip=70, r_knee=100, l_hip=65, l_knee=100, r_sh=60, l_sh=60, r_el=60, l_el=60, side=s1)), (2, dict(lean=26, free=1, r_hip=20, l_hip=20, r_knee=105, l_knee=105, r_sh=40, l_sh=40, r_el=80, l_el=80, side=s1 - .05))],
          "spring": [(1.5, dict(roll=50, lean=35, free=1, r_hip=80, r_knee=105, l_hip=40, l_knee=95, r_sh=50, l_sh=50, r_el=60, l_el=60, side=s1)), (2, dict(lean=16, free=1, r_hip=88, r_knee=96, l_hip=0, l_knee=98, r_sh=30, l_sh=30, r_el=60, l_el=60, side=s1 - .1))]}[e]
    return seq(p, 15)
def dive_left(v): return [mirror(q) for q in dive(v)]
def w_dive(side, kind):
    def f(v):
        hw = HANDW[v["hand"]]
        x = ["goalkeeper %s to his %s" % (kind, side), {"none": "one quick step", "shuffle": "shuffles across first", "cross": "a crossover step first", "hop": "a set hop first"}[v.get("pre", "none")], "pushes off hard", hw]
        if v.get("arch", 0) > 14: x.append("back arched like a bow")
        if v.get("scissor", 0) > .6: x.append("legs split and twisted like scissors")
        if v.get("tuck", 0) > 30: x.append("heels kicked up behind")
        return ", ".join(x + [ENDW[v["end"]]])
    return f
def mixed(v): return dive(v) if v["way"] == "near" else dive_left(v)     # a right-hand stop either side of him
def dopts(h, roll, hand, **k):
    o = dict(h=h, roll=roll, hand=hand, step=[.6, 1.0, 1.3], pre=["none", "shuffle", "cross", "hop"], end=["curl", "stretched", "front", "back", "knees", "spring"], arch=[0, 10, 22], scissor=[0, .5, 1.1], tuck=[0, 45], tw=[-18, 0, 22], travel=[.75, 1.0]); o.update(k); return o
def tipw(v): return "goalkeeper going up and backwards over the bar: %s, %s, %s, %s" % ({0: "no steps", 1: "one crossover step back", 2: "two crossover steps back"}[v["cross"]], "a huge arching leap, back bent like a bow" if v["back"] > 32 else "a tall leap", {"one": "right fingertips flicking up and back", "two": "both palms pushing up", "palm": "the heel of the right hand pushing up", "far": "the left hand stretching across and up"}[v["arm"]], {"land": "lands on his feet", "fall": "crashes down on his back", "side": "twists and lands on his side"}[v["end"]])
def w_set(v): return "goalkeeper setting himself, gloves %s, %s, %s" % ({"open": "open at his sides", "high": "up by his face", "low": "low by his knees", "forward": "out in front"}[v["arms"]], "crouched very low" if v["low"] > 18 else "knees bent", {"none": "bouncing on his toes", "shuffle": "shuffling sideways", "step": "stepping forward", "back": "stepping back"}[v["move"]])
def w_high(v): return "goalkeeper rising high with both empty hands above his head, %s, %s, then gloves in to his body, %s" % ({"step": "one step in", "run": "running off his line", "back": "back-pedalling", "none": "straight up"}[v["app"]], "off both feet" if v["two"] else "right knee driven up", {"crouch": "lands in a crouch", "stand": "lands tall", "knee": "drops to one knee", "step": "steps on", "front": "folds down onto his knees"}[v["end"]])
def w_punch(v): return "goalkeeper punching: arms out in front, right knee driven up to protect himself, %s through, %s, %s" % ({"two": "both fists", "right": "right fist", "left": "left fist"}[v["fists"]], {"step": "one step in", "run": "charging out", "back": "stepping back", "none": "standing spring"}[v["app"]], {"crouch": "lands crouched", "knee": "lands on one knee", "step": "strides on", "back": "falls onto his back"}[v["end"]])
def w_getup(v): return "goalkeeper lowering himself to the grass from his set stance, %s, %s" % ("through a quick squat" if v["spring"] else "one knee then both hands", {"curl": "ends curled on his side", "front": "ends face down", "stretched": "ends stretched on his side", "knees": "ends on his side with knees up", "push": "ends on his side, one arm out"}[v["from"]])

# ------------------------------------------------------------------------------------------------ the 40 categories
#  key: (role, label, builder, words, options, loop, seconds per frame, also-reverse)
P, K = "player", "keeper"
PERS = dict(app=["stand", "walk", "jog", "run"], op=[34, 44], tw=[4, 18, 34], finish=["step", "hold", "hop", "jog", "settle"], arms=list(ARMS))
DL = dict(left=dive_left, right=dive)
CATS = {
 "idle": (P, "Idle", idle, w_idle, dict(arms=list(IDLE), move=list(SWAY)), True, .13),
 "stance": (P, "Ready stance", stance, w_stance, dict(low=[18, 42, 70], wide=[3, 12, 22], lean=[4, 18, 34], arms=["wide", "low", "back", "guard"], feet=["square", "split", "side on"], move=["bounce", "shuffle", "sway"]), True, .1),
 "walk": (P, "Walk", gaiter(12, air=0), w_gait("walking"), gaitopts(.75, [.4, .6, .75], [-5, 2, 10], [.25, .4, .6], [.35, .55], [10, 22, 36], [0]), True, .1),
 "jog": (P, "Jog", gaiter(12), w_gait("jogging"), gaitopts(.95, [.5, .72, .95], [-3, 4, 13], [.55, .8, 1.1], [.5, .85, 1.2], [16, 30, 46], [.0, .04, .09]), True, .08),
 "run": (P, "Run", gaiter(12), w_gait("running"), gaitopts(1.25, [.75, 1.0, 1.25], [1, 10, 21], [.85, 1.15, 1.5], [.7, 1.0, 1.4], [26, 44, 62], [.02, .06, .12]), True, .065),
 "sprint": (P, "Sprint", gaiter(12), w_gait("sprinting flat out"), gaitopts(1.55, [1.05, 1.3, 1.55], [7, 17, 29], [1.2, 1.45, 1.7], [1.0, 1.25, 1.5], [60, 76, 92], [.04, .08, .14]), True, .055),
 "short_pass": (P, "Short pass", side_foot, w_side("a short sideways push"), dict(PERS, bs=[16, 28, 38], ft=[22, 36], arm=[20, 45], lean=[2, 10, 20], speed=[.7, 1.1], lunge=[0, 0, 18]), False, .07),
 "pass": (P, "Pass", side_foot, w_side("a firm sideways sweep"), dict(PERS, bs=[38, 50, 64], ft=[46, 60, 74], arm=[35, 65, 90], lean=[2, 12, 26], speed=[.9, 1.3], lunge=[0, 0, 26]), False, .07),
 "long_pass": (P, "Long pass", kick_long, w_kick("a dancer swinging his right leg in a long high arc, a warm-up leg swing"), kickopts([6, 14, 24], [46, 58, 68], [60, 82, 104], [0, 8], [10, 28, 48]), False, .07),
 "cross": (P, "Cross", kick_long, w_kick("a dancer swinging his right leg round across his body, a warm-up leg swing"), kickopts([4, 12, 22], [40, 54, 64], [62, 82, 102], [24, 42], [16, 36, 60]), False, .07),
 "shoot": (P, "Shoot", kick_long, w_kick("a dancer swinging his right leg powerfully straight through, a warm-up leg swing"), kickopts([-18, -6, 8, 18], [50, 64, 78], [50, 80, 114], [-6, 10, 24], [4, 18, 34]), False, .065),
 "volley": (P, "Volley", volley, w_volley, dict(kind=["side", "laces", "half", "jumping", "bicycle", "stretch"], arms=list(ARM), app=["run", "wait", "back"], air=[0, .06, .12]), False, .07),
 "chest": (P, "Chest down", chest, w_chest, dict(bend=[14, 24, 34], air=[0, 0, .2], arms=["wide", "low", "left high", "back"], app=["run", "wait", "back"], feet=["split", "wide"], end=["sole", "inside", "go", "turn", "knee"]), False, .075),
 "slide_tackle": (P, "Slide tackle (feet first)", slide, w_slide, dict(lead=["right", "right", "left", "both"], app=[1, 2], dist=[.5, .8, 1.15], roll=[-34, 0, 34], back=[22, 40, 56], kn=[0, 12], arms=["wide", "low", "left high", "back"], end=["stay", "up", "kneel"]), False, .07),
 "stand_tackle": (P, "Standing tackle", stand_tackle, w_stand_tackle, dict(kind=["poke", "block", "lunge", "barge", "hook"], low=[20, 44], arms=["wide", "low", "back"], app=["run", "jockey"], end=["go", "hold"]), False, .07),
 "header": (P, "Header", header, w_header, dict(kind=["stand", "jump", "hang", "dive", "flick"], arms=["wide", "low", "back", "left high"], app=["run", "wait", "back"], air=[0, .1, .18], tw=[-30, 0, 30]), False, .07),
 "first_touch": (P, "First touch", trap, w_trap, dict(kind=["inside", "sole", "laces", "outside", "thigh", "heel", "high"], arms=["wide", "low", "left high", "back"], app=["run", "wait", "walk"], bend=[12, 36], end=["settle", "go", "turn", "shield"]), False, .075),
 "dribble": (P, "Dribble", gaiter(12), w_gait("quick dancing steps, the right foot prodding forward"), gaitopts(.85, [.35, .6, .85], [4, 13, 22], [.5, .75, 1.0], [.45, .7, 1.0], [14, 26, 42], [0, .03, .07], touch=list(TOUCH), sb=[10, 34, 56], roll=[2, 8, 16]), True, .08),
 "throw_in": (P, "Throw-in", throwin, w_throwin, dict(run=[0, 1, 2, 3], feet=["together", "split", "wide"], bend=[12, 24, 36], back=[4, 22], el=[40, 85], end=["stay", "step", "hop"]), False, .08),
 "celebrate": (P, "Celebration", celebrate, w_celebrate, dict(first=list(CEL), then=list(CEL), app=["run", "stand"]), False, .09),
 "gk_set": (K, "Keeper set position", lambda v: m3.gk_set(dict(v, n=12, move=None if v["move"] == "none" else v["move"])), w_set, dict(wide=[2, 12, 24], low=[0, 12, 28], arms=["open", "high", "low", "forward"], move=["none", "shuffle", "step", "back"], hops=[1, 2], h=[.02, .07], lean=[8, 20, 32]), False, .08),
}
for side in ("left", "right"):
    b = DL[side]; S = side.capitalize()
    CATS.update({
     "gk_low_" + side: (K, "Low dive " + side, b, w_dive(side, "diving low along the grass"), dopts([.01, .05, .09], [80, 88], ["both_low", "near_low", "scoop", "hug", "wrist", "both"]), False, .07),
     "gk_mid_" + side: (K, "Medium dive " + side, b, w_dive(side, "diving at waist height"), dopts([.15, .22, .28], [70, 80], ["both", "near", "palms", "hug", "trail", "wrist", "top"]), False, .07),
     "gk_high_" + side: (K, "High dive " + side, b, w_dive(side, "flying high into the top corner"), dopts([.36, .44, .52], [54, 64, 72], ["both", "near_high", "top", "trail", "palms"]), False, .07),
     "gk_long_" + side: (K, "Long extension dive " + side, b, w_dive(side, "at full horizontal extension, a long flight"), dopts([.2, .3, .4], [72, 82], ["both", "near", "top", "trail", "near_high"], step=[1.1, 1.4], travel=[1.1, 1.3], arch=[0, 14], tuck=[0]), False, .07),
     "gk_short_" + side: (K, "Short extension dive " + side, b, w_dive(side, "in a short sharp reaction"), dopts([.03, .12, .2], [58, 72, 84], ["hug", "scoop", "wrist", "palms", "near"], step=[.35, .6], travel=[.4, .6], pre=["none", "hop"]), False, .065),
     "gk_dramatic_" + side: (K, "Dramatic save " + side, b, w_dive(side, "in a spectacular full-stretch leap"), dopts([.34, .46, .58], [50, 64, 78], ["top", "trail", "near_high", "near", "both"], arch=[16, 28, 40], scissor=[.6, 1.2, 1.7], tuck=[0, 50, 90], tw=[-38, 0, 38], step=[1.0, 1.4], travel=[.9, 1.1]), False, .07)})
CATS.update({
 "gk_parry_right": (K, "Parry, right hand", dive, w_dive("right", "parrying with a strong right hand"), dopts([.06, .2, .34], [60, 74, 86], ["wrist", "near", "near_low", "near_high", "trail"]), False, .07),
 "gk_parry_left": (K, "Parry, left hand", dive_left, w_dive("left", "parrying with a strong left hand"), dopts([.06, .2, .34], [60, 74, 86], ["wrist", "near", "near_low", "near_high", "trail"]), False, .07),
 "gk_tip_over": (K, "Tip over the bar", m4.gk_tip, tipw, dict(h=[.14, .24, .32], back=[12, 22, 32], cross=[0, 1, 2], drop=[0, 1], arm=["one", "two", "palm", "far"], end=["land", "fall", "side"]), False, .075),
 "gk_fly_over": (K, "Flying over-the-bar save", m4.gk_tip, tipw, dict(h=[.38, .48, .6], back=[34, 44, 56], cross=[0, 1, 2], drop=[0, 1], arm=["one", "two", "palm", "far"], end=["land", "fall", "side"]), False, .07),
 "gk_high_catch": (K, "High catch", m6.high, w_high, dict(h=[.2, .3, .4], app=["step", "run", "back", "none"], up=[122, 150, 162], two=[0, 1], side=[-1.4, 0, 1.4], ln=[-4, 8], end=["crouch", "stand", "knee", "step", "front"]), False, .07),
 "gk_punch": (K, "Punch (right knee up)", m5.gk_punch, w_punch, dict(h=[.16, .28, .38], app=["step", "run", "back", "none"], fists=["two", "right", "left"], ang=[100, 128, 160], end=["crouch", "knee", "step", "back"]), False, .07),
})
# drawn backwards from the clean standing keeper, then the frames are reversed
CATS["gk_getup"] = (K, "Getting up after a dive", m5.gk_getup, w_getup, {"from": ["curl", "front", "stretched", "knees", "push"], "low": [0, 1], "sit": [0, 1], "spring": [0, 1], "shuffle": [0, 1], "speed": [.7, 1, 1.5]}, False, .07)
REVERSED = {"gk_getup"}

def facing(cat):
    """players run to the right; keepers are seen three-quarter on: dives to his right go screen-left, to his left screen-right"""
    return "east" if CATS[cat][0] == P else "south-east" if cat.endswith("_left") else "south-west"

def variants(cat):
    """every option mix, or a random 700 of them, for this category"""
    o = CATS[cat][4]; keys = list(o); rnd = random.Random(1998 + sum(map(ord, cat)))
    tot = np.prod([len(v) for v in o.values()], dtype=float)
    if tot <= 700: return [dict(zip(keys, c)) for c in itertools.product(*o.values())]
    return [{k: rnd.choice(o[k]) for k in keys} for _ in range(700)]

def feature(frames, direction, loop_):
    """joint paths on screen at 8 moments, limbs weighted up: how different two takes look"""
    fr = [frames[int(round(i * (len(frames) - 1) / 7))] for i in range(8)]; out = []
    for f in fr:
        J = world(f)
        for j, w in (("RIGHT ARM", 1.3), ("LEFT ARM", 1.3), ("RIGHT ELBOW", .6), ("LEFT ELBOW", .6), ("RIGHT LEG", 1.2), ("LEFT LEG", 1.2), ("RIGHT KNEE", .9), ("LEFT KNEE", .9), ("NECK", 1.0), ("NOSE", 1.0)):
            x, y = project(J[j], direction); out += [x * w, y * w]
    return np.array(out)

_c = {}
def takes(cat, n=N):
    """[(frames, words, options, distance to the nearest other take in metres)] for this category"""
    if (cat, n) in _c: return _c[cat, n]
    role, label, fn, words, opts, lp, dt = CATS[cat]; d = facing(cat)
    vs = variants(cat); fs = [fn(dict(v)) for v in vs]; X = np.array([feature(f, d, lp) for f in fs]); scale = np.sqrt(8 * 10)
    start = int(np.argmin(((X - X.mean(0)) ** 2).sum(1))); pick = [start]; D = np.sqrt(((X - X[start]) ** 2).sum(1))
    while len(pick) < n:
        i = int(D.argmax()); pick.append(i); D = np.minimum(D, np.sqrt(((X - X[i]) ** 2).sum(1)))
    Y = X[pick]; G = np.sqrt(((Y[:, None] - Y[None]) ** 2).sum(2)) / scale; np.fill_diagonal(G, 9)
    r = [(fs[i], words(vs[i]), vs[i], float(G[k].min())) for k, i in enumerate(pick)]
    _c[cat, n] = r; return r

BAD = ("ball", " pass", "shot", "shoot", " it ", " it,", " it.", "catch", "save")
def clean_words(w):
    for a, b in (("catch", "take"), ("save", "stop"), ("boot", "shoe"), ("goalkeeper", "man in gloves"), ("over the bar", "over a high fence")): w = w.replace(a, b)
    w += ", alone on the grass, empty hands"
    for x in BAD: assert x not in " " + w.lower() + " ", (x, w)
    return w

if __name__ == "__main__":
    print(len(CATS), "categories")
    for c in CATS:
        t = takes(c); [clean_words(x[1]) for x in t]
        print("%-18s nearest pair %.2f m  median %.2f m  | %s" % (c, min(x[3] for x in t), np.median([x[3] for x in t]), t[1][1][:90]))

# ------------------------------------------------------------------------------------------------ remakes from the owner's notes (2026-12-03)
# walk: "too unnatural, make it more relaxed and casual"; jog: "a more relaxed and natural jog"; shoot: "leans forward and strikes and a little hop
# like real players when they shoot hard". New categories, so the old take numbers keep their meaning.
RELAX = dict(el=[82, 92, 100], sb=[3, 7], cross=[0, 6, 10], twist=[6, 9, 12], roll=[1, 2, 3], bob=[.3, .45, .6], head=[-3, 0, 4], hb=[2, 3])
CATS.update({
 "walk_easy": (P, "Walk (relaxed)", gaiter(12, air=0), w_gait("strolling casually"), gaitopts(.75, [.48, .55, .62], [1, 3, 5], [.28, .34, .4], [.38, .46], [12, 17, 22], [0], **RELAX), True, .1),
 "jog_easy": (P, "Jog (relaxed)", gaiter(12), w_gait("an easy relaxed jog"), gaitopts(1.0, [.68, .76, .85], [4, 7, 10], [.6, .7, .8], [.75, .9, 1.0], [26, 32, 38], [.02, .035, .05], **RELAX), True, .08),
 "shoot_hop": (P, "Shoot (lean and hop)", kick_long, w_kick("a dancer leaning forward over his left foot and swinging his right leg powerfully straight through"),
               dict(kickopts([-24, -18, -12], [64, 72, 80], [86, 100, 114], [-6, 4, 12], [4, 12, 20]), app=[1, 2, 3], land=["right"], skip=[0, 1], bound=[.12, .18]), False, .065),
})

# ------------------------------------------------------------------------------------------------ keeper gaits (owner, 2026-12-03: "make the keepers walk and run")
# Drawn facing east like the player gaits, in the keeper kit, so the engine can use all 8 directions (west ones are mirrors).
GKARM = dict(el=[60, 75, 88], sb=[12, 18, 24], cross=[-6, 0, 6], twist=[6, 10, 14], roll=[1, 3, 5], bob=[.3, .5, .7], head=[-4, 0, 4], hb=[2, 4])
CATS.update({
 "gk_walk": (K, "Keeper walk", gaiter(12, air=0), w_gait("goalkeeper walking calmly, gloves held a little out from his sides"), gaitopts(.75, [.45, .55, .65], [0, 3, 6], [.28, .36, .44], [.36, .46], [12, 18, 24], [0], **GKARM), True, .1),
 "gk_run": (K, "Keeper run", gaiter(12), w_gait("goalkeeper running, gloves pumping"), gaitopts(1.15, [.8, .95, 1.1], [4, 9, 14], [.8, 1.0, 1.2], [.75, .95, 1.15], [30, 42, 54], [.02, .05, .08], **GKARM), True, .07),
})
GAITS_K = {"gk_walk", "gk_run"}
_facing0 = facing
def facing(cat): return "east" if cat in GAITS_K else _facing0(cat)

# ------------------------------------------------------------------------------------------------ round 5 (owner, 2026-12-03), drawn by Tools/wc98/round5.py
# 1 dribble_close: "I'm not really feeling the one that's in the game": close control, relaxed upright running, small touches, varied arm swing.
# 2 run_nat / sprint_nat: "more relaxed and more photorealistic, more natural ... especially when they're running northwest".
# 3 gk_<cat>_back (the name build_anims.py looks for): "we need all the same animations done from the back": the owner's approved keeper takes seen from behind (the keeper
#   defending the south goal), facing north-east. Dives are drawn to his RIGHT only (screen-right); the engine mirrors them for the left.
# 4 gkick_*: the goal kick as four takes: walk back, idle with a hand up, run-up, the long kick off the ground.
import json as _json
def w_gait5(kind):
    """gait words with the arm swing spelled out (the old words said "compact arms" for every relaxed take)"""
    def f(v):
        w = [kind, "long easy strides" if v["stride"] >= v["_hi"] * .9 else "short light steps" if v["stride"] <= v["_hi"] * .65 else "smooth natural strides"]
        w.append("tall upright posture" if v["lean"] < 6 else "leaning slightly into each step" if v["lean"] < 12 else "leaning forward")
        w.append("arms held low and quiet" if v["arm"] < 20 else "a light easy arm swing" if v["arm"] < 30 else "a natural relaxed arm swing" if v["arm"] < 45 else "a strong rhythmic arm drive")
        if v["sb"] > 15: w.append("elbows a little out from his sides")
        if v["cross"] > 9: w.append("hands swinging slightly across his body")
        if v["el"] < 65: w.append("arms fairly straight")
        if v["head"] > 3: w.append("eyes down on his feet")
        if v["head"] < -1: w.append("head up")
        return ", ".join(w)
    return f
NATURAL = "natural human running form like a real athlete, relaxed shoulders, loose open hands"
CATS.update({
 "dribble_close": (P, "Dribble (close control)", gaiter(12), w_gait5("running relaxed and upright with close control, small soft touches of the right foot"),
                   gaitopts(.8, [.5, .6, .7], [3, 6, 9], [.55, .65, .75], [.55, .7, .85], [14, 24, 34, 44], [.01, .03], touch=["inside", "outside", "laces", "toe"],
                            el=[55, 75, 95], sb=[6, 14, 22], cross=[-6, 4, 14], twist=[6, 10, 16], roll=[2, 4, 7], bob=[.4, .6, .8], head=[-2, 4, 8], hb=[2, 4]), True, .08),
 "run_nat": (P, "Run (natural)", gaiter(12), w_gait5("running, " + NATURAL),
             gaitopts(1.1, [.95, 1.05, 1.15], [5, 8, 11], [.85, .95, 1.05], [.85, 1.0, 1.15], [34, 40, 48], [.04, .06, .08],
                      el=[78, 88, 96], sb=[3, 7], cross=[2, 8, 12], twist=[7, 10, 13], roll=[1, 2, 3], bob=[.35, .5, .65], head=[-3, 0, 3], hb=[2, 3]), True, .065),
 "sprint_nat": (P, "Sprint (natural)", gaiter(12), w_gait5("sprinting fast, " + NATURAL),
                gaitopts(1.45, [1.25, 1.35, 1.45], [10, 13, 17], [1.2, 1.35, 1.5], [1.05, 1.2, 1.35], [56, 64, 72], [.07, .09, .11],
                         el=[82, 90, 98], sb=[3, 7], cross=[2, 8], twist=[8, 11, 14], roll=[1, 2, 3], bob=[.35, .5], head=[-2, 0, 3], hb=[2, 3]), True, .055),
})

# ---- 3: the keeper seen from behind. The sources are the owner's approved keeper takes (approved_france.json on 2026-12-03, frozen here so
# take numbers never move), a dive to his left drawn as the same dive to his right, then other takes of the category up to 8.
BACK_SRC = {
 "gk_set_back": ["gk_set/02", "gk_set/05", "gk_set/06", "gk_set/14"],
 "gk_getup_back": ["gk_getup/13", "gk_getup/24"],
 "gk_high_catch_back": ["gk_high_catch/04", "gk_high_catch/07", "gk_high_catch/10"],
 "gk_punch_back": ["gk_punch/00", "gk_punch/20"],
 "gk_tip_over_back": ["gk_tip_over/01", "gk_tip_over/04"],
 "gk_fly_over_back": ["gk_fly_over/00"],
 "gk_short_right_back": ["gk_short_right/08", "gk_short_right/16", "gk_short_right/24", "gk_short_left/03", "gk_short_left/07", "gk_short_left/08", "gk_short_left/12", "gk_short_left/23"],
 "gk_low_right_back": ["gk_low_right/09", "gk_low_right/10", "gk_low_right/11", "gk_low_right/13", "gk_low_right/19", "gk_low_right/24", "gk_low_left/16", "gk_low_left/21"],
 "gk_mid_right_back": ["gk_mid_right/05", "gk_mid_right/10", "gk_mid_right/11", "gk_mid_right/12", "gk_mid_right/13", "gk_mid_right/21", "gk_mid_right/22", "gk_mid_left/13", "gk_mid_left/22"],
 "gk_high_right_back": ["gk_high_right/00", "gk_high_right/13", "gk_high_right/17", "gk_high_right/18", "gk_high_right/22", "gk_high_right/24", "gk_high_left/07", "gk_high_left/16", "gk_high_left/24"],
 "gk_long_right_back": ["gk_long_right/14", "gk_long_right/15", "gk_long_right/20", "gk_long_right/21", "gk_long_left/10", "gk_long_left/14", "gk_long_left/15"],
 "gk_dramatic_right_back": ["gk_dramatic_right/06", "gk_dramatic_right/16", "gk_dramatic_right/17", "gk_dramatic_right/21", "gk_dramatic_left/00", "gk_dramatic_left/01",
                            "gk_dramatic_left/04", "gk_dramatic_left/09", "gk_dramatic_left/13", "gk_dramatic_left/14", "gk_dramatic_left/15", "gk_dramatic_left/19", "gk_dramatic_left/21", "gk_dramatic_left/23"],
 "gk_parry_right_back": ["gk_parry_right/19", "gk_parry_right/23", "gk_parry_left/08"],
}
BACK_MIN = 8
BACK_WORDS = "seen from behind, his back and the number 1 on his shirt toward the viewer the whole time, his face is never seen, "
def _right(c): return c[:-5] + "_right" if c.endswith("_left") else c
for _b in BACK_SRC:
    _s = _right(BACK_SRC[_b][0].split("/")[0]); _c0 = CATS[_s]
    CATS[_b] = (K, ("Parry" if "parry" in _b else _c0[1].replace(" right", "")) + " (from behind" + (", to his right)" if "_right" in _b else ")"), _c0[2], _c0[3], _c0[4], False, _c0[6])
REVERSED = REVERSED | {"gk_getup_back"}
def back_takes(cat):
    """[(frames, words, options, source)]: each source take's own drawn options (remakes included) built as the right-side move, then top-ups"""
    out, seen = [], []
    for s in BACK_SRC[cat]:
        c, n = s.split("/"); m = _json.load(open(os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", c, n, "meta.json"))); o = m["opts"]; r = _right(c)
        out.append((CATS[r][2](dict(o)), BACK_WORDS + CATS[r][3](o), o, s)); seen.append(o)
    r = _right(BACK_SRC[cat][0].split("/")[0])
    for i, (fr, w, o, _far) in enumerate(_takes0(r)):
        if len(out) >= BACK_MIN: break
        if o not in seen: out.append((fr, BACK_WORDS + w, o, "%s/%02d (new)" % (r, i))); seen.append(o)
    return out

# ---- 4: the goal kick. Drawn facing north (the south-goal keeper kicking up the pitch) and south (the north-goal keeper), see GKICK_FACES.
def walkback(v): return gaiter(12, air=0)(v)[::-1]                    # a walk played backwards is a walk backwards
HANDUP = {"right straight": (dict(r_sh=172, r_el=4, r_shabd=8), "right arm raised straight up high"),
          "left straight": (dict(l_sh=172, l_el=4, l_shabd=8), "left arm raised straight up high"),
          "right bent": (dict(r_sh=135, r_el=45, r_shabd=30), "right hand raised beside his head, palm open"),
          "right forward": (dict(r_sh=125, r_el=8, r_shabd=4), "right arm raised up and forward, pointing up the field"),
          "right wave": (dict(r_sh=165, r_el=10, r_shabd=6), "right arm up, waving his hand slowly side to side")}
OTHER = {"loose": (dict(), "other arm loose at his side"), "hip": (dict(l_sh=-18, l_shabd=48, l_el=95), "other hand on his hip"),
         "low": (dict(l_shabd=24, l_el=30), "other arm held a little out")}
def handup(v):
    a = dict(HANDUP[v["hand"]][0]); o = OTHER[v["other"]][0] if v["hand"].startswith("right") else {("r" + k[1:]): x for k, x in OTHER[v["other"]][0].items()}
    b = st(lean=v["lean"], **a, **o); s = v["sway"]
    x = add(b, roll=4 * s, twist=6 * s, r_knee=8, l_knee=2); y = add(b, roll=-4 * s, twist=-6 * s, l_knee=8, r_knee=2)
    if v["hand"] == "right wave": x = add(x, r_shabd=30, r_el=20); y = add(y, r_shabd=-6)
    return loop([(0, b), (.25, x), (.5, add(b, head=v["look"])), (.75, y)], 12)
def w_handup(v): return "goalkeeper standing and waiting, %s, %s, %s%s" % (HANDUP[v["hand"]][1], OTHER[v["other"]][1], "shifting his weight from foot to foot" if v["sway"] > .6 else "standing calmly",
                                                                         ", glancing down" if v["look"] > 6 else "")
def runup(v):
    ya, A = v["yaw"], v["arms"]; p = [(0, st(yaw=-ya))] if v["start"] == "stand" else [(0, dict(lean=3, l_hip=15, l_knee=10, r_hip=-12, r_knee=20, r_sh=12, l_sh=-12, r_el=25, l_el=25, yaw=-ya))]
    for i in range(v["steps"]):
        s = min(1.15, .45 + .2 * i); q = dict(lean=v["lean"] * (i + 1) / v["steps"], r_hip=32 * s, r_knee=18, l_hip=-25 * s, l_knee=45 + 25 * s, r_sh=-A * s, l_sh=A * s, r_el=85, l_el=85, air=.015 * i)
        p.append((2, add(q if i % 2 == 0 else mirror(q), yaw=-ya)))
    return seq(p, 15)
def w_runup(v): return "goalkeeper starting %s, %d accelerating strides forward%s, %s, %s" % ("from standing still" if v["start"] == "stand" else "from a slow walk", v["steps"], "" if v["yaw"] < 8 else " on a slight curve" if v["yaw"] < 22 else " on a curved angled approach",
                                                                          "arms pumping" if v["arms"] > 40 else "arms swinging easily", "leaning into the run" if v["lean"] > 8 else "upright")
def w_goalkick(v):
    w = ["goalkeeper, a long powerful swing of his right leg from the hip up through in a huge high arc", {1: "one stride in", 2: "two strides in"}[v["app"]],
         "plants the left foot hard", "leaning well back" if v["lb"] > 13 else "leaning back a little", "left arm flung out high for balance" if v["arm"] > 100 else "left arm out for balance",
         "right leg finishing above his head" if v["hi"] > 110 else "right leg finishing high", {"right": "hopping onto the right foot", "run": "running straight on", "plant": "holding the finish"}[v["land"]]]
    return ", ".join(w)
CATS.update({
 "gkick_walkback": (K, "Goal kick 1: walk back", walkback, lambda v: "goalkeeper walking slowly backwards, small steps back, looking ahead, " + w_gait5("")(v).lstrip(", "),
                    gaitopts(.7, [.35, .45, .55], [-2, 1, 4], [.25, .35], [.3, .4], [8, 14, 20], [0], el=[40, 60, 80], sb=[10, 16, 22], cross=[-4, 0, 4], twist=[4, 8], roll=[1, 3], bob=[.3, .5], head=[-4, 0, 4], hb=[2, 3]), True, .11),
 "gkick_idle": (K, "Goal kick 2: idle, hand up", handup, w_handup, dict(hand=list(HANDUP), other=list(OTHER), sway=[.3, 1], lean=[0, 4], look=[-4, 0, 10]), True, .12),
 "gkick_runup": (K, "Goal kick 3: run-up", runup, w_runup, dict(start=["stand", "walk"], steps=[3, 4, 5], lean=[4, 8, 12], yaw=[0, 15, 30], arms=[25, 38, 52]), False, .07),
 "gkick_kick": (K, "Goal kick 4: the kick", kick_long, w_goalkick, dict(app=[1, 2], yaw=[10, 25, 40], lb=[8, 14, 20], roll=[4, 12], arm=[85, 110, 130], bs=[60, 70, 80], hi=[96, 108, 120], wrap=[0, 6],
                                                                       land=["right", "run", "plant"], skip=[0], lift=[1, 1.6], bound=[.06, .1]), False, .065),
})

# ---- facings and words
R5 = {"dribble_close": ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"],     # right-footed: all 8 drawn
      "run_nat": ["east", "north-east", "north", "north-west", "south", "south-east"], "sprint_nat": ["east", "north-east", "north", "north-west", "south", "south-east"],
      "gkick_walkback": ["north", "north-east", "south", "south-east"], "gkick_idle": ["north", "north-east", "south", "south-east"],
      "gkick_runup": ["north", "north-east", "south", "south-east"], "gkick_kick": ["north", "north-east", "north-west", "south", "south-east", "south-west"]}
R5.update({b: ["north-east"] for b in BACK_SRC})
_facing1 = facing
def facing(cat): return R5[cat][0] if cat in R5 else _facing1(cat)
_takes0 = takes
def takes(cat, n=N): return back_takes(cat) if cat in BACK_SRC else _takes0(cat, n)
def face_words(cat, face, words):
    """round 5 only: say which side of him we see, so a figure facing away is not drawn turned round"""
    if cat not in R5 or cat in BACK_SRC: return words
    num = "1" if CATS[cat][0] == K else "10"
    if face == "north": return "seen from behind, his back and the number %s toward the viewer the whole time, his face is never seen, " % num + words
    if face.startswith("north"): return "seen from behind at an angle, his back and the number %s toward the viewer, moving away from the viewer, " % num + words
    if face == "south": return "seen from the front, chest and face toward the viewer, " + words
    return words

# ------------------------------------------------------------------------------------------------ round 6 (owner's notes on the round 5 board, 2026-12-04), drawn by Tools/wc98/round6.py
# run_nat 03 (Best): "the N, S, SW, NW, NE and SE run the arms need to go across chest, not flair outwards"
# sprint_nat 00 (Best): "a little too lunge looking, feet shouldnt go back too far, N and S run the arms flair out too much, the arms need to flow in
#   front of the chest, not out and away from the chest. try again"
# gk_long_right_back (no Best): "need to be better, more realistic and no limbs breaking"; low 05 "elbow looks broken"; mid 08 and short 02 "could be better"
# Arms: hands cross in front of the chest (cross 14..26 with no outward sb), elbows stay bent (open 0..4: the back arm no longer straightens out).
# Sprint: a shorter stride (the push-off leg reaches less far behind), less lean, high knees in front and quick tucked heels.
ARMS6 = "elbows bent and tucked in close to his sides, hands swinging forward and across the front of his chest"
def w_gait6(kind, legs):
    def f(v): return ", ".join([kind, legs, "tall upright posture" if v["lean"] < 7 else "leaning slightly into each step", ARMS6,
                                "a relaxed easy arm swing" if v["arm"] < 46 else "a strong rhythmic arm drive", NATURAL])
    return f
CATS.update({
 "run_nat2": (P, "Run (natural), arms across the chest", gaiter(12), w_gait6("running", "smooth natural strides, each foot landing under his hips"),
              gaitopts(1.1, [.9, .95, 1.0], [4, 6, 8], [.9, 1.0, 1.1], [1.05, 1.15, 1.25], [38, 44, 50], [.06, .08],
                       el=[88, 96, 104], sb=[-6, -2], cross=[14, 20, 26], open=[0, 4], twist=[10, 13, 16], roll=[2, 3], bob=[.35, .45], head=[0, 3], hb=[2, 3]), True, .065),
 "sprint_nat2": (P, "Sprint (natural), less lunge, arms across the chest", gaiter(12),
                 w_gait6("sprinting fast", "upright sprinter's form, knees driving up high in front, each foot landing under his hips, heels tucking up quickly under him"),
                 gaitopts(1.45, [1.0, 1.1, 1.2], [6, 8, 10], [1.35, 1.5, 1.65], [1.3, 1.45], [52, 58, 64], [.07, .09],
                          el=[84, 90, 96], sb=[-6, -2], cross=[12, 18, 24], open=[0, 4], twist=[9, 12], roll=[2, 3], bob=[.35, .45], head=[0, 3], hb=[2]), True, .055),
})
R5.update({"run_nat2": R5["run_nat"], "sprint_nat2": R5["sprint_nat"]})

# the dives from behind: more takes after the round 5 ones (their numbers never move), built only from untwisted options: no scissor legs, no body
# twist, no arched back, no arm flung back behind him, no landing twisted on his back
REAL = "realistic human anatomy, arms and legs bending only at the elbows and knees, smooth natural movement, "
_DIVE_CALM = dict(scissor=[0, .25], tw=[0], arch=[0, 6], end=["curl", "stretched", "spring", "knees"], pre=["none", "shuffle"])
REAL_MORE = {"gk_long_right_back": ("gk_long_right", 10, dict(_DIVE_CALM, hand=["both", "near", "near_high"])),
             "gk_low_right_back": ("gk_low_right", 6, dict(_DIVE_CALM, hand=["both_low", "near_low", "scoop", "both"])),
             "gk_mid_right_back": ("gk_mid_right", 6, dict(_DIVE_CALM, hand=["both", "near", "palms"])),
             "gk_short_right_back": ("gk_short_right", 6, dict(_DIVE_CALM, hand=["scoop", "palms", "near", "hug"], pre=["none", "hop"]))}
for _b, (_s, _n, _o) in REAL_MORE.items():
    _c0 = CATS[_s]; CATS["_real_" + _b] = (K, _c0[1], _c0[2], _c0[3], dict(_c0[4], **_o), False, _c0[6])
_back5 = back_takes
def back_takes(cat):
    out = _back5(cat)
    if cat in REAL_MORE:
        seen = [o for _f, _w, o, _s in out]; s, n, _o = REAL_MORE[cat]; k = 0
        for fr, w, o, _far in _takes0("_real_" + cat, 3 * n):
            if k >= n: break
            if o not in seen: out.append((fr, BACK_WORDS + REAL + w, o, "%s/%02d (new, round 6)" % (s, k))); seen.append(o); k += 1
    return out

# ------------------------------------------------------------------------------------------------ round 7 (owner, 2026-12-04): dives from behind posed from photos
# Notes on the round 6 board: long dive "none work ... need to find references online of real goalkeepers from this view"; mid 10 "could still be
# better. look up real goalkeepers dives from this angle and match it". The owner sent 11 photos of real keepers diving, five of them shot through
# the net from straight behind. What they share, and what dive_ref() builds:
# - one load step, then the push off the near (right) leg, which stays straight and trails; the far knee drives up
# - at full stretch the body is ONE straight line from fingers to feet (no arch, no twist): level for low/mid/long, a clean diagonal for high
# - arms locked straight: both together past his head, or the top arm reaching with the lower arm under it, or the lower arm reaching with the
#   top arm across; the head sits between the arms, eyes on the hands
# - legs together with soft knees, or split (push leg straight behind, top knee bent), or both knees bent with the heels up
# - he comes down hip and forearm first and gathers the ball in
# Drawn facing north (straight from behind the goal, as in the photos), not north-east as in rounds 5 and 6; dives to his right travel screen-right.
REFARM = {"both": (dict(r_sh=172, l_sh=168, r_shabd=10, l_shabd=6, r_el=4, l_el=5), "both arms locked straight past his head together, hands side by side, fingers spread"),
          "top": (dict(l_sh=174, l_shabd=8, l_el=3, r_sh=125, r_shabd=35, r_el=18), "the top arm locked straight past his head reaching for the corner, the lower arm reaching underneath"),
          "near": (dict(r_sh=172, r_shabd=8, r_el=3, l_sh=120, l_shabd=-10, l_el=30), "the lower arm locked straight past his head along the ground, the top arm coming across his chest")}
REFLEG = {"together": (dict(r_hip=6, r_knee=22, l_hip=10, l_knee=30, l_abd=4), "legs together behind him, knees slightly bent"),
          "split": (dict(r_hip=-12, r_knee=6, l_hip=50, l_knee=78, l_abd=6), "the push leg straight out behind him, the top knee bent"),
          "heels": (dict(r_hip=12, r_knee=68, l_hip=16, l_knee=82, l_abd=4), "both knees bent, heels lifted up behind him")}
REFEND = {"gather": (dict(roll=90, free=1, r_hip=35, r_knee=55, l_hip=40, l_knee=62, r_sh=70, l_sh=72, r_el=100, l_el=105, head=-6), "lands on his hip and forearm and pulls his hands in to his chest"),
          "stretched": (dict(roll=90, free=1, r_hip=12, r_knee=20, l_hip=16, l_knee=28, r_sh=160, l_sh=150, r_el=12, l_el=18), "lands on his side and stays stretched out"),
          "kneel": (dict(roll=40, lean=34, free=1, r_hip=75, r_knee=100, l_hip=60, l_knee=98, r_sh=55, l_sh=55, r_el=70, l_el=70), "lands on his side and rolls up onto his knees")}
def dive_ref(v):
    """to his own right; every key from the reference photos (the comment above)"""
    h, L, tv = v["h"], v["roll"], v["travel"]; a, _aw = REFARM[v["arms"]]; g, _gw = REFLEG[v["legs"]]
    p = [(0, RK),
         (1.5, dict(RK, lean=14, side=.08 * tv, r_abd=24, r_hip=42, r_knee=64, l_hip=36, l_knee=60, r_sh=-8, l_sh=-8, r_shabd=28, l_shabd=28, r_el=30, l_el=30, roll=5)),   # load
         (1.5, dict(lean=6, side=.2 * tv, r_hip=-6, r_knee=6, r_abd=20, l_hip=62, l_knee=88, l_abd=8, r_sh=a["r_sh"] * .55, l_sh=a["l_sh"] * .55, r_shabd=30, l_shabd=20,
                    r_el=20, l_el=24, roll=L * .35, air=h * .3, free=1, head=-6)),                                                                                       # push
         (1.5, dict(a, r_hip=-10, r_knee=8, l_hip=48, l_knee=70, roll=L * .72, air=h * .82, free=1, side=.44 * tv, head=-8)),                                           # take-off
         (2, dict(a, **g, roll=L, air=h, free=1, side=.64 * tv, head=-10)),                                                                                             # full stretch
         (1.5, dict(a, **g, roll=min(92, L + 6), air=h * .55, free=1, side=.78 * tv, head=-10)),                                                                        # coming down
         (1.5, dict(roll=90, free=1, r_hip=18, r_knee=28, l_hip=26, l_knee=40, r_sh=a["r_sh"] * .8, l_sh=a["l_sh"] * .8, r_el=30, l_el=36, side=.86 * tv)),           # hip and forearm
         (2.5, dict(REFEND[v["end"]][0], side=.88 * tv))]
    return seq(p, 15)
def w_dref(kind):
    def f(v): return ", ".join(["goalkeeper %s to his right, moving like a real athlete in a sports photo" % kind, "one step and a powerful push off the right leg",
                                "his body stretched out in one straight line from his fingertips to his feet", REFARM[v["arms"]][1], REFLEG[v["legs"]][1],
                                "head between his arms, eyes on his hands", REFEND[v["end"]][1]])
    return f
REF_MORE = {"gk_long_right_back": (10, "at full horizontal stretch, flying level", dict(h=[.8, .9, 1.0], roll=[84, 90], travel=[1.1, 1.3], arms=["both", "top", "near"], legs=list(REFLEG), end=list(REFEND))),
            "gk_mid_right_back": (8, "diving at waist height, flying level", dict(h=[.55, .65], roll=[80, 88], travel=[.9, 1.05], arms=["both", "top", "near"], legs=list(REFLEG), end=list(REFEND))),
            "gk_high_right_back": (6, "diving high for the top corner, his body a straight diagonal", dict(h=[.58, .7], roll=[56, 64, 72], travel=[.8, 1.0], arms=["both", "top"], legs=list(REFLEG), end=["gather", "stretched"])),
            "gk_low_right_back": (6, "diving low along the grass", dict(h=[.1, .16], roll=[86, 90], travel=[.75, .9], arms=["both", "near"], legs=["together", "split"], end=["gather", "stretched"]))}
REF_WORDS = "seen from directly behind, his back and the number 1 on his shirt toward the viewer the whole time, his face is never seen, realistic human anatomy, "
for _b, (_n, _k, _o) in REF_MORE.items(): CATS["_ref_" + _b] = (K, CATS[_b][1], dive_ref, w_dref(_k), _o, False, .07)
_back6 = back_takes
def back_takes(cat):
    out = _back6(cat)
    if cat in REF_MORE:
        seen = [o for _f, _w, o, _s in out]; n = REF_MORE[cat][0]; k = 0
        for fr, w, o, _far in _takes0("_ref_" + cat, 3 * n):
            if k >= n: break
            if o not in seen: out.append((fr, REF_WORDS + w, o, "reference dive %02d (new, round 7)" % k)); seen.append(o); k += 1
    return out
R5.update({c: ["north"] for c in REF_MORE})        # straight from behind; the round 5/6 takes of these categories keep their own facing (meta.json)
