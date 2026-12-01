"""v0.11 round 2: character-1 animations driven by authored motion instead of a text guess.
Each action is a set of key poses (joint angles on a 3D stick figure, see poses.fk), varied per take within real
football ranges (stride, lean, knee drive, arm swing, backswing, follow-through...). The poses are projected to PixelLab
keypoints and /animate-with-skeleton-v3 paints character 1 onto every frame, so a run is a real run cycle and a cross is
a real crossing action.
  python Tools/pixellab/c1_motion.py [action ...] [--n=40] [--only=0,1]
Output: ArtWork/c1_round2/<action>/<NN>/f00.png... + meta.json"""
import os, sys, json, math, random, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
import poses
from poses import fk, project, cam_depth, NEUTRAL
poses.TILT = math.radians(16)    # the NOV 28 pack is drawn from a low, near side-on camera
from c1_candidates import key_pose, ST, GD, ROOT

OUT = os.path.join(ROOT, "ArtWork", "c1_round2")
KC = os.path.join(OUT, "_kps")
DESC = {"P": "retro 16-bit pixel art footballer, short black hair, claret shirt with sky blue sleeves, white shorts, "
             "white socks with claret and sky hoops, black boots, empty hands, nothing at his feet",
        "K": "retro 16-bit pixel art goalkeeper, short black hair, long-sleeved green jersey, white gloves, black shorts, "
             "green socks, black boots"}
START = {"P": (ST + "stance_03_right.png", "east"), "K": ("gk_ready_08_front_left.png", "south-west")}
# the start image's own pose, so frame deltas are measured from what is actually drawn
REST = {"P": dict(r_el=12, l_el=12),
        "K": dict(lean=16, r_hip=38, r_knee=60, l_hip=38, l_knee=60, r_sh=40, l_sh=40, r_el=45, l_el=45, r_shabd=25, l_shabd=25)}
KEYS = list(NEUTRAL) + ["air", "roll", "pitch", "yaw", "fwd", "free"]

# ---------------------------------------------------------------- body model
def world(p):
    """joint positions (metres) for pose p: fk, whole-body yaw/roll/pitch, forward shift, then grounded so the lower
    ankle sits on the grass (+ air). free=1 grounds on the lowest joint of all (dives, falls)."""
    q = {k: v for k, v in p.items() if k in NEUTRAL}
    J = fk(q)
    yw, rl, pt = (math.radians(p.get(k, 0)) for k in ("yaw", "roll", "pitch"))
    out = {}
    for k, (x, y, z) in J.items():
        if pt: y, z = y * math.cos(pt) - z * math.sin(pt), y * math.sin(pt) + z * math.cos(pt)
        if rl: x, y = x * math.cos(rl) + y * math.sin(rl), -x * math.sin(rl) + y * math.cos(rl)
        if yw: x, z = x * math.cos(yw) + z * math.sin(yw), -x * math.sin(yw) + z * math.cos(yw)
        out[k] = (x, y, z + p.get("fwd", 0))
    feet = out.values() if p.get("free") else [out["LEFT LEG"], out["RIGHT LEG"]]
    lift = -min(v[1] for v in feet) + p.get("air", 0)
    return {k: (v[0], v[1] + lift, v[2]) for k, v in out.items()}

def mirror(p):
    """the same pose on the other side (left <-> right, twist/roll/side/yaw flipped)"""
    o = {}
    for k, v in p.items():
        if k.startswith("r_"): o["l_" + k[2:]] = v
        elif k.startswith("l_"): o["r_" + k[2:]] = v
        elif k in ("twist", "roll", "side", "yaw"): o[k] = -v
        else: o[k] = v
    return o

def lerp(a, b, t):
    t = t * t * (3 - 2 * t)
    return {k: a.get(k, NEUTRAL.get(k, 0)) * (1 - t) + b.get(k, NEUTRAL.get(k, 0)) * t for k in set(a) | set(b)}

def expand(keys, n):
    """keys: [(frame, pose)] sorted -> n poses, smooth in between"""
    out = []
    for f in range(n):
        for (fa, a), (fb, b) in zip(keys, keys[1:]):
            if fa <= f <= fb: out.append(lerp(a, b, (f - fa) / max(1, fb - fa))); break
        else: out.append(dict(keys[-1][1] if f > keys[-1][0] else keys[0][1]))
    return out

def U(r, a, b): return r.uniform(a, b)

# ---------------------------------------------------------------- locomotion
def cycle(half, n=8):
    """half: 4 poses for the right-foot half of a stride; returns the full loop of 8"""
    return half + [mirror(p) for p in half]

def run_like(r, kind):
    R = {"jog":    dict(s=(.55, .75), lean=(3, 7), kl=(.55, .75), hk=(.6, .8), arm=(.55, .75), el=(80, 95), air=(.015, .03)),
         "run":    dict(s=(.9, 1.1), lean=(7, 12), kl=(.9, 1.1), hk=(.9, 1.1), arm=(.9, 1.15), el=(78, 92), air=(.035, .06)),
         "sprint": dict(s=(1.15, 1.35), lean=(14, 22), kl=(1.3, 1.5), hk=(1.15, 1.3), arm=(1.4, 1.7), el=(82, 98), air=(.06, .09))}[kind]
    v = {k: U(r, *rng) for k, rng in R.items()}
    s, kl, hk, a, L = v["s"], v["kl"], v["hk"], v["arm"], v["lean"]
    com = dict(lean=L, head=-L * .6, r_el=v["el"], l_el=v["el"], r_shabd=10, l_shabd=10)
    half = [dict(com, r_hip=28 * s, r_knee=12, l_hip=-22 * s, l_knee=75 * hk, r_sh=-38 * a, l_sh=38 * a, twist=-5 * a),
            dict(com, r_hip=8, r_knee=38, l_hip=10 * kl, l_knee=min(135, 112 * hk), r_sh=-12 * a, l_sh=12 * a),
            dict(com, lean=L + 2, r_hip=-30 * s, r_knee=12, l_hip=52 * kl, l_knee=82, r_sh=40 * a, l_sh=-40 * a, twist=5 * a),
            dict(com, r_hip=-20 * s, r_knee=min(135, 72 * hk), l_hip=42 * kl, l_knee=30, r_sh=34 * a, l_sh=-34 * a, twist=4 * a, air=v["air"])]
    words = {"jog": "jogging, an easy relaxed running stride, light on his feet",
             "run": "running at speed: knees driving forward, heels kicking up behind, arms pumping from the shoulders, "
                    "both feet off the grass between strides",
             "sprint": "sprinting flat out: body leaning forward, big powerful strides, knees driving high, heels up to the "
                       "backside, fists pumping hard from hip to chin, both feet off the grass between strides"}[kind]
    return cycle(half), words, v

def burst(r):
    """first explosive steps from a standstill"""
    L = U(r, 30, 42); a = U(r, 1.3, 1.6); s = U(r, .7, .9)
    st = dict(r_el=12, l_el=12)
    k = [(0, st), (1, dict(lean=12, r_hip=20, r_knee=40, l_hip=20, l_knee=40, r_sh=-10, l_sh=-10)),
         (2, dict(lean=L, head=-L * .7, r_hip=-30 * s, r_knee=10, l_hip=70, l_knee=95, r_sh=60 * a, l_sh=-50 * a, r_el=85, l_el=85)),
         (4, dict(lean=L - 4, head=-L * .7, l_hip=-30 * s, l_knee=10, r_hip=70, r_knee=95, l_sh=60 * a, r_sh=-50 * a, r_el=85, l_el=85, air=.03)),
         (6, dict(lean=L - 9, head=-L * .6, r_hip=-30 * s, r_knee=12, l_hip=70, l_knee=100, r_sh=60 * a, l_sh=-50 * a, r_el=88, l_el=88, air=.05)),
         (8, dict(lean=L - 14, head=-L * .5, l_hip=-30 * s, l_knee=15, r_hip=72, r_knee=105, l_sh=60 * a, r_sh=-55 * a, r_el=90, l_el=90, air=.07)),
         (9, dict(lean=L - 16, head=-L * .5, l_hip=-10, l_knee=80, r_hip=40, r_knee=40, l_sh=30, r_sh=-30, r_el=90, l_el=90, air=.08))]
    return expand(k, 10), "exploding into a sprint from a standstill: low drive phase, body leaning far forward, short powerful pushing steps, arms pumping hard", {"lean": L}

def backpedal(r):
    L = U(r, -8, -2); s = U(r, .4, .6); kb = U(r, 30, 50)
    com = dict(lean=L, head=4, r_el=70, l_el=70, r_shabd=U(r, 15, 35), l_shabd=U(r, 15, 35))
    half = [dict(com, r_hip=-18 * s * 2, r_knee=kb, l_hip=20, l_knee=kb + 15, r_sh=15, l_sh=-15),
            dict(com, r_hip=0, r_knee=kb + 10, l_hip=30, l_knee=kb + 30, r_sh=5, l_sh=-5),
            dict(com, r_hip=18, r_knee=kb, l_hip=-10, l_knee=kb + 35, r_sh=-15, l_sh=15),
            dict(com, r_hip=10, r_knee=kb + 5, l_hip=-25, l_knee=kb + 10, r_sh=-10, l_sh=10, air=.02)]
    return cycle(half), "back-pedalling: running backwards with short quick steps, on his toes, knees bent, chest up, arms out for balance", {}

# ---------------------------------------------------------------- dribbling
def dribble(r, style=None):
    """samba-style close control: low centre of gravity, hips swaying, arms loose and wide, quick touches with the
    right foot every stride"""
    style = style or r.choice(["samba", "samba", "close", "stutter", "sway"])
    low = U(r, 18, 32); L = U(r, 12, 20); s = U(r, .45, .62); sw = U(r, .03, .06); rl = U(r, 4, 9); ab = U(r, 35, 65)
    if style == "close": s *= .75; low += 6
    if style == "sway": sw *= 1.5; rl *= 1.6
    com = dict(lean=L, head=U(r, 8, 18), r_el=U(r, 35, 70), l_el=U(r, 35, 70))
    f = [dict(com, r_hip=18 * s, r_knee=low + 10, l_hip=-18 * s, l_knee=low + 50, side=sw, roll=rl, r_shabd=ab * .6, l_shabd=ab, r_sh=-15, l_sh=15),
         dict(com, r_hip=2, r_knee=low + 22, l_hip=15 * s, l_knee=low + 60, side=sw * .5, roll=rl * .4, r_shabd=ab * .7, l_shabd=ab * .8),
         dict(com, r_hip=-18 * s, r_knee=low + 8, l_hip=32 * s, l_knee=low + 25, side=-sw * .2, r_shabd=ab * .8, l_shabd=ab * .6, r_sh=15, l_sh=-15, air=.02),
         dict(com, r_hip=-8, r_knee=low + 45, l_hip=25 * s, l_knee=low + 12, side=-sw * .6, roll=-rl * .5, r_shabd=ab, l_shabd=ab * .6, air=.01)]
    g = [mirror(p) for p in f]
    # the touch: right foot reaches forward, toes turned in, nudging it on with the outside of the boot
    g[2] = dict(com, l_hip=-15 * s, l_knee=low + 8, r_hip=40 * s + 10, r_knee=low * .5, r_abd=-10, side=sw * .2, lean=L + 3,
                r_shabd=ab * .6, l_shabd=ab, r_sh=-20, l_sh=20, air=.015)
    g[3] = dict(com, l_hip=-10, l_knee=low + 40, r_hip=22 * s + 6, r_knee=low + 10, r_abd=-6, side=sw * .6, roll=rl * .5, r_shabd=ab * .7, l_shabd=ab)
    frames = f + g
    if style == "stutter":   # little double steps on the spot before the touch
        for p in frames[::2]: p["air"] = p.get("air", 0) + .025
    words = {"samba": "dribbling with flair: low centre of gravity, quick dancing feet, hips swaying, shoulders loose, arms out wide and relaxed, little touches with the outside of the right boot",
             "close": "close control dribble: crouched low over his feet, tiny quick steps, arms out wide for balance, head down",
             "stutter": "dribbling with stutter steps: quick little hops and shuffles on the spot, hips swaying, arms out wide, ready to burst past",
             "sway": "dribbling with big body swerves: dipping one shoulder then the other, hips swaying side to side, arms flapping out for balance, light quick feet"}[style]
    return frames, words, {"style": style}

def dribble_speed(r):
    fr, _, v = run_like(r, "run")
    t = U(r, 30, 42)
    fr[6] = dict(fr[6], r_hip=t, r_knee=25, r_abd=-8, air=0)     # pushes it ahead with the laces/outside of the right foot mid-stride
    return fr, "running fast, nudging forward every other stride with the outside of the right boot, arms pumping, head up", v

def skill(r, kind):
    low = U(r, 22, 34); L = U(r, 14, 20); ab = U(r, 40, 75)
    D = dict(lean=L, head=12, r_knee=low, l_knee=low, r_hip=8, l_hip=8, r_shabd=ab * .7, l_shabd=ab * .7, r_el=50, l_el=50)
    run1 = dict(lean=L + 4, head=-6, l_hip=-25, l_knee=40, r_hip=45, r_knee=70, r_sh=-40, l_sh=40, r_el=85, l_el=85)
    run2 = mirror(dict(run1, air=.04))
    if kind == "stepover":
        sw = U(r, .06, .1); rl = U(r, 10, 18)
        k = [(0, D), (1, dict(D, r_hip=45, r_knee=85, r_abd=-22, l_knee=low + 10, side=-.01)),
             (2, dict(D, r_hip=42, r_knee=70, r_abd=35, side=sw * .5, roll=rl * .5, l_shabd=ab)),
             (3, dict(D, r_hip=8, r_knee=low + 20, r_abd=30, l_hip=-5, l_knee=low + 10, side=sw, roll=rl, lean=L + 4, l_shabd=ab * 1.2, r_shabd=ab * .4)),
             (5, dict(D, r_knee=low + 30, l_hip=25, l_knee=40, l_abd=25, side=-sw * .4, roll=-rl, lean=L + 8, r_shabd=ab, l_shabd=ab * .5)),
             (7, dict(run1, yaw=-25)), (9, dict(run2, yaw=-30)), (11, dict(run1, yaw=-30))]
        w = "a step-over: he swings his right leg round in a circle over the top without touching, drops low and lurches his body to the right, then pushes off his right foot and bursts away to the left"
        if r.random() < .5:
            k = k[:4] + [(5, mirror(dict(D, r_hip=45, r_knee=85, r_abd=-22))), (6, mirror(dict(D, r_hip=42, r_knee=70, r_abd=35, side=sw * .5, roll=rl))),
                         (7, mirror(dict(D, r_hip=8, r_knee=low + 20, r_abd=30, side=sw, roll=rl, lean=L + 4))), (9, dict(run1, yaw=25)), (11, dict(run2, yaw=30))]
            w = "a double step-over: the right leg circles over the top, then the left leg circles over the top, body lurching low one way then the other, then he bursts away"
        return expand(k, 12), w, {"kind": kind}
    if kind == "feint":
        sw = U(r, .07, .11); rl = U(r, 14, 22)
        k = [(0, D), (2, dict(D, side=sw, roll=rl, r_knee=low + 25, l_knee=low, l_hip=-5, r_shabd=ab * .3, l_shabd=ab * 1.3, lean=L + 6, twist=-15)),
             (3, dict(D, side=sw * 1.1, roll=rl * 1.1, r_knee=low + 35, l_knee=low + 5, r_shabd=ab * .3, l_shabd=ab * 1.3, lean=L + 8, twist=-18)),
             (5, dict(D, side=-sw * .5, roll=-rl, l_hip=30, l_abd=30, l_knee=45, r_knee=low + 20, lean=L + 10, twist=15, r_shabd=ab * 1.2, l_shabd=ab * .4)),
             (7, dict(run1, yaw=-35)), (9, dict(run2, yaw=-40)), (11, dict(run1, yaw=-40))]
        return expand(k, 12), "a body feint: he dips his shoulder and drops his whole body hard to the right, then explodes away to the left, arms out for balance", {"kind": kind}
    if kind == "elastico":
        k = [(0, D), (1, dict(D, r_hip=22, r_knee=low, r_abd=32, twist=12, side=.03, roll=6, l_shabd=ab)),
             (3, dict(D, r_hip=26, r_knee=low - 5, r_abd=38, twist=18, side=.05, roll=10, l_shabd=ab * 1.2)),
             (4, dict(D, r_hip=30, r_knee=low, r_abd=-20, twist=-12, side=-.02, roll=-6, r_shabd=ab)),
             (5, dict(D, r_hip=24, r_knee=low + 5, r_abd=-30, twist=-20, side=-.05, roll=-10, r_shabd=ab * 1.2)),
             (7, dict(run1, yaw=-30)), (9, dict(run2, yaw=-35)), (11, dict(run1, yaw=-35))]
        return expand(k, 12), "a flip-flap: the right foot pushes out to the side with the outside of the boot then snaps back across with the inside in one quick whip, body leaning, then he darts away", {"kind": kind}
    if kind == "dragback":
        k = [(0, D), (1, dict(D, r_hip=32, r_knee=28, air=.0, lean=L - 4)),
             (2, dict(D, r_hip=28, r_knee=30, lean=L - 6)),
             (4, dict(D, r_hip=-22, r_knee=45, lean=-4, l_knee=low + 15, twist=-20)),
             (6, dict(D, yaw=-90, lean=6, r_hip=-10, r_knee=40, l_hip=20, l_knee=40, twist=-20)),
             (8, dict(run1, yaw=-160)), (10, dict(run2, yaw=-180)), (11, dict(run1, yaw=-180))]
        return expand(k, 12), "a drag-back: he puts the sole of his right boot on top, rolls it back towards himself leaning back, turns away and goes the other way", {"kind": kind}
    if kind == "cut":
        bs = U(r, 40, 55)
        k = [(0, D), (1, dict(lean=6, l_hip=15, l_knee=25, r_hip=-bs, r_knee=95, l_shabd=60, r_shabd=40, twist=-15)),
             (3, dict(lean=8, l_hip=10, l_knee=35, r_hip=10, r_knee=60, r_abd=-30, twist=20, l_shabd=55, r_shabd=40)),
             (4, dict(lean=10, l_knee=40, r_hip=0, r_knee=70, r_abd=-35, twist=35, yaw=-40, l_shabd=50)),
             (6, dict(D, yaw=-110, lean=18)), (8, dict(run1, yaw=-160)), (10, dict(run2, yaw=-180)), (11, dict(run1, yaw=-180))]
        return expand(k, 12), "a fake kick and cut back: big wind-up of the right leg, then instead drags the inside of the boot back behind his standing leg, spins and accelerates away", {"kind": kind}

# ---------------------------------------------------------------- passing, crossing
def stand(**kw): return dict(dict(r_el=12, l_el=12), **kw)

def pass_inside(r, standing):
    bs = U(r, 30, 42) if not standing else U(r, 45, 62)       # backswing
    ft = U(r, 35, 48) if not standing else U(r, 52, 72)       # follow-through
    ab = U(r, 30, 45) if not standing else U(r, 55, 85)       # arms out
    lo = U(r, 4, 10) if not standing else U(r, 8, 15)         # body over it
    tw = U(r, 10, 16) if not standing else U(r, 16, 26)       # hips open then close
    op = U(r, 32, 42)                                          # how far the knee/foot turn out
    jog = dict(lean=6, l_hip=25, l_knee=18, r_hip=-20, r_knee=50, r_sh=25, l_sh=-25, r_el=80, l_el=80)
    k = [(0, stand() if standing else jog),
         (1, dict(lean=4, l_hip=12, l_knee=22, r_hip=-bs * .6, r_knee=55, r_abd=op * .5, twist=-tw * .6, l_shabd=ab * .7, r_shabd=ab * .6)),
         (3 if standing else 2, dict(lean=3, l_hip=8, l_knee=26, r_hip=-bs, r_knee=70, r_abd=op * .8, twist=-tw, l_shabd=ab, r_shabd=ab * .8, l_sh=15)),
         (5 if standing else 3, dict(lean=lo * .6, l_hip=4, l_knee=28, r_hip=0, r_knee=35, r_abd=op, twist=-tw * .3, l_shabd=ab, r_shabd=ab * .8, l_sh=18)),
         (6 if standing else 4, dict(lean=lo, l_hip=2, l_knee=26, r_hip=24, r_knee=12, r_abd=op, twist=tw * .4, l_shabd=ab, r_shabd=ab * .7, l_sh=20, head=10)),
         (8 if standing else 5, dict(lean=lo * .8, l_hip=0, l_knee=22, r_hip=ft, r_knee=10, r_abd=op * .9, twist=tw, l_shabd=ab * .9, r_shabd=ab * .6, l_sh=22, head=8)),
         (9 if standing else 6, dict(lean=lo * .6, l_hip=0, l_knee=20, r_hip=ft * .9, r_knee=12, r_abd=op * .8, twist=tw, l_shabd=ab * .8, r_shabd=ab * .5, head=6)),
         (11 if standing else 8, dict(lean=4, l_hip=0, l_knee=15, r_hip=18, r_knee=25, r_abd=10, l_shabd=25, r_shabd=20)),
         (13 if standing else 9, stand() if standing else dict(jog, air=.02))]
    n = 14 if standing else 10
    w = ("a big exaggerated standing side-foot kicking swing: plants his left foot, swings the right leg far back with the knee and foot turned out "
         "sideways, then sweeps the inside of the right foot through, ankle locked, body over it, both arms out wide, and follows through "
         "towards the target") if standing else \
        ("a side-foot kicking swing on the move: plants his left foot, the right foot turned out sideways so the inside of the boot faces forward, ankle "
         "locked, short swing through with the inside of the foot, arms out for balance, follow-through towards the target")
    return expand(k, n), w, {"backswing": round(bs), "follow": round(ft)}

def cross(r, kind):
    """Approach at an angle, a long last bound, plant foot planted, body leaning back and away from the kicking leg, the
    free arm thrown out high and wide, a full backswing, the hips whip through, and the kicking leg wraps high across the
    body, landing on the kicking foot."""
    lean_back = U(r, 8, 16); roll = U(r, 10, 18); arm = U(r, 90, 115); bs = U(r, 48, 60)
    wrap = U(r, 22, 38) if kind == "cross" else U(r, 0, 12)
    hi = U(r, 80, 100) if kind == "cross" else U(r, 60, 95)
    ya = U(r, 20, 32)
    rs = dict(lean=8, r_hip=30, r_knee=15, l_hip=-25, l_knee=70, r_sh=-35, l_sh=35, r_el=85, l_el=85, yaw=-ya)
    k = [(0, rs), (1, dict(mirror(rs), yaw=-ya, air=.04)),
         (2, dict(lean=4, air=.09, r_hip=-30, r_knee=65, l_hip=45, l_knee=30, l_sh=30, l_shabd=60, r_sh=-30, r_shabd=30, yaw=-ya * .8)),
         (3, dict(lean=-lean_back * .5, roll=-roll * .7, l_hip=18, l_knee=28, r_hip=-bs * .8, r_knee=110, l_sh=25, l_shabd=arm * .9, l_el=20,
                  r_sh=-25, r_shabd=35, twist=-20, yaw=-ya * .5)),
         (4, dict(lean=-lean_back * .6, roll=-roll, l_hip=12, l_knee=30, r_hip=-bs, r_knee=125, l_sh=30, l_shabd=arm, l_el=15,
                  r_sh=-30, r_shabd=40, twist=-26, yaw=-ya * .3)),
         (5, dict(lean=-lean_back * .7, roll=-roll, l_hip=8, l_knee=28, r_hip=-8, r_knee=80, l_shabd=arm, l_sh=30, l_el=15, r_shabd=40, twist=-6)),
         (6, dict(lean=-lean_back * .8, roll=-roll * 1.1, l_hip=5, l_knee=24, r_hip=32, r_knee=22, r_abd=8, l_shabd=arm, l_sh=35, l_el=15, r_shabd=40, twist=14, head=12)),
         (7, dict(lean=-lean_back, roll=-roll, air=.04, l_hip=0, l_knee=20, r_hip=hi * .8, r_knee=10, r_abd=-wrap * .7, l_shabd=arm * 1.05, l_sh=40, r_shabd=35, r_sh=-10, twist=28)),
         (8, dict(lean=-lean_back * 1.1, roll=-roll * .8, air=.06, l_hip=-5, l_knee=25, r_hip=hi, r_knee=14, r_abd=-wrap, l_shabd=arm, l_sh=45, twist=38)),
         (10, dict(lean=-4, roll=-roll * .3, air=.05, l_hip=-20, l_knee=55, r_hip=35, r_knee=30, r_abd=-wrap * .6, l_shabd=60, twist=30)),
         (11, dict(lean=2, l_hip=-22, l_knee=60, r_hip=4, r_knee=28, r_abd=-wrap * .4, l_shabd=45, twist=22)),
         (12, dict(lean=4, l_hip=15, l_knee=25, r_hip=-5, r_knee=30, l_shabd=30, r_shabd=20, twist=10)),
         (14, stand())]
    w = ("a whipped kicking swing: approaching at an angle, a long last stride, plants the left foot, leans back and away with the left arm "
         "flung out high and wide, full backswing of the right leg, hips whip through and the right leg wraps high across his body, landing on "
         "the right foot") if kind == "cross" else \
        ("a long raking kicking swing: angled approach, long last stride, plants the left foot, leans back, left arm thrown out wide, big backswing, "
         "strikes through with the laces and follows through high and straight towards the target, landing on the kicking foot")
    return expand(k, 15), w, {"wrap": round(wrap), "lean_back": round(lean_back)}

# ---------------------------------------------------------------- goalkeeper
def gk_high(r):
    two = r.random() < .3; side = r.choice([0, 0, 1, -1]); h = U(r, .26, .36); knee = r.choice(["l", "r"])
    rest = REST["K"]; up = U(r, 168, 180); lb = U(r, -4, 4)
    sa = dict(r_shabd=8 + side * 25, l_shabd=8 - side * 25)
    k = [(0, rest),
         (1, dict(lean=10, r_hip=22, r_knee=30, l_hip=-8, l_knee=35, r_sh=-15, l_sh=-15, r_el=25, l_el=25) if not two else dict(rest, lean=12)),
         (2, dict(lean=14, r_hip=30, r_knee=55, l_hip=10, l_knee=45, r_sh=-40, l_sh=-40, r_el=15, l_el=15) if not two else
             dict(lean=22, r_hip=45, r_knee=85, l_hip=45, l_knee=85, r_sh=-45, l_sh=-45, r_el=15, l_el=15)),
         (3, dict(lean=4, air=.06, r_hip=0, r_knee=10, l_hip=80, l_knee=100, r_sh=110, l_sh=110, r_el=20, l_el=20, head=-15) if not two else
             dict(lean=2, air=.08, r_hip=10, r_knee=15, l_hip=10, l_knee=15, r_sh=120, l_sh=120, r_el=20, l_el=20, head=-15)),
         (5, dict(lean=lb, air=h * .8, r_hip=5, r_knee=20, l_hip=88, l_knee=105, r_sh=up - 10, l_sh=up - 10, r_el=10, l_el=10, head=-28, roll=side * 8, **sa) if not two else
             dict(lean=lb, air=h * .8, r_hip=40, r_knee=70, l_hip=40, l_knee=70, r_sh=up - 10, l_sh=up - 10, r_el=10, l_el=10, head=-28, roll=side * 8, **sa)),
         (6, dict(lean=lb, air=h, r_hip=5, r_knee=25, l_hip=85, l_knee=100, r_sh=up, l_sh=up, r_el=6, l_el=6, head=-30, roll=side * 10, **sa) if not two else
             dict(lean=lb, air=h, r_hip=45, r_knee=80, l_hip=45, l_knee=80, r_sh=up, l_sh=up, r_el=6, l_el=6, head=-30, roll=side * 10, **sa)),
         (7, dict(lean=lb, air=h * .95, r_hip=5, r_knee=25, l_hip=80, l_knee=95, r_sh=up - 5, l_sh=up - 5, r_el=28, l_el=28, head=-25, roll=side * 8, **sa)),
         (9, dict(lean=6, air=h * .5, r_hip=10, r_knee=20, l_hip=55, l_knee=65, r_sh=70, l_sh=70, r_el=105, l_el=105, head=-5)),
         (10, dict(lean=12, air=h * .15, r_hip=15, r_knee=15, l_hip=35, l_knee=40, r_sh=40, l_sh=40, r_el=125, l_el=125)),
         (11, dict(lean=20, r_hip=40, r_knee=55, l_hip=35, l_knee=55, r_sh=30, l_sh=30, r_el=135, l_el=135)),
         (12, dict(lean=24, r_hip=50, r_knee=70, l_hip=45, l_knee=70, r_sh=30, l_sh=30, r_el=135, l_el=135)),
         (14, dict(lean=8, r_hip=12, r_knee=18, l_hip=12, l_knee=18, r_sh=30, l_sh=30, r_el=130, l_el=130))]
    if knee == "r": k = [(f, mirror(p)) for f, p in k]
    w = ("goalkeeper high catch: steps in, takes off from one foot and drives the other knee up high to protect himself, both arms "
         "stretch straight up above his head, gloves together with thumbs behind, clasps at the highest point, pulls his gloves down into his chest "
         "with elbows tucked, lands and crouches over it") if not two else \
        ("goalkeeper high catch off two feet: dips, springs straight up with both knees tucked, arms at full stretch overhead, gloves together, "
         "clasps at the top of the jump, brings his gloves down to his chest, lands softly and crouches over it")
    return expand(k, 15), w, {"two_feet": two, "side": side}

def gk_set(r):
    rest = REST["K"]; h = U(r, .02, .05); dl = U(r, 5, 15)
    k = [(0, rest), (2, dict(rest, air=h, r_knee=45, l_knee=45, r_hip=30, l_hip=30)),
         (4, dict(rest, r_knee=60 + dl, l_knee=60 + dl, r_hip=40 + dl * .6, l_hip=40 + dl * .6, lean=18, r_sh=35, l_sh=35, r_shabd=35, l_shabd=35, r_el=40, l_el=40)),
         (6, dict(rest, r_knee=62 + dl, l_knee=62 + dl, r_hip=42 + dl * .6, l_hip=42 + dl * .6, lean=18, r_sh=32, l_sh=32, r_shabd=38, l_shabd=38)),
         (7, rest)]
    return expand(k, 8), "goalkeeper setting himself: a small hop onto the balls of his feet, lands wide and low, knees bent, weight forward, gloves open at his sides, ready to spring", {}

def gk_dive_catch(r):
    side = 1; L = U(r, 60, 80); h = U(r, .15, .3)
    k = [(0, REST["K"]), (1, dict(lean=10, r_hip=20, r_knee=60, l_hip=40, l_knee=60, side=.08, r_sh=40, l_sh=40, r_el=30, l_el=30)),
         (3, dict(roll=L * .7, air=h, free=1, r_hip=10, r_knee=20, l_hip=20, l_knee=40, r_sh=150, l_sh=150, r_shabd=40, l_shabd=10, r_el=10, l_el=10)),
         (5, dict(roll=L, air=h * .8, free=1, r_hip=15, r_knee=20, l_hip=25, l_knee=35, r_sh=160, l_sh=150, r_shabd=30, l_shabd=20, r_el=20, l_el=20)),
         (7, dict(roll=85, air=.02, free=1, r_hip=30, r_knee=40, l_hip=40, l_knee=60, r_sh=60, l_sh=60, r_el=120, l_el=120)),
         (9, dict(roll=88, free=1, r_hip=60, r_knee=90, l_hip=60, l_knee=90, r_sh=40, l_sh=40, r_el=130, l_el=130, lean=30)),
         (11, dict(roll=40, free=1, r_hip=70, r_knee=110, l_hip=60, l_knee=100, r_sh=30, l_sh=30, r_el=135, l_el=135, lean=30)),
         (13, dict(lean=20, r_hip=40, r_knee=60, l_hip=40, l_knee=60, r_sh=30, l_sh=30, r_el=130, l_el=130))]
    if r.random() < .5: k = [(f, mirror(p)) for f, p in k]
    return expand(k, 14), "goalkeeper diving catch: pushes off sideways, flies horizontally with both arms stretched out, gloves clasp at full stretch, lands on his side with gloves clutched to his chest, curls round and gets up", {}

def gk_tip_over(r):
    h = U(r, .2, .3)
    k = [(0, REST["K"]), (2, dict(lean=-4, r_hip=-10, r_knee=30, l_hip=20, l_knee=35, r_sh=20, l_sh=20, r_el=40, l_el=40)),
         (3, dict(lean=-6, r_hip=10, r_knee=50, l_hip=30, l_knee=60, r_sh=-20, l_sh=10)),
         (5, dict(lean=-18, air=h * .8, r_hip=5, r_knee=15, l_hip=60, l_knee=80, r_sh=175, r_el=5, l_sh=60, l_el=50, head=-30)),
         (6, dict(lean=-24, air=h, r_hip=0, r_knee=15, l_hip=60, l_knee=85, r_sh=190, r_el=15, l_sh=70, l_el=50, head=-35)),
         (8, dict(lean=-20, air=h * .5, r_hip=10, r_knee=30, l_hip=40, l_knee=60, r_sh=140, r_el=30, l_sh=50, head=-20)),
         (10, dict(lean=-8, r_hip=-15, r_knee=40, l_hip=25, l_knee=50, r_sh=40, l_sh=30)),
         (12, REST["K"])]
    if r.random() < .5: k = [(f, mirror(p)) for f, p in k]
    return expand(k, 13), "goalkeeper tipping over the bar: back-pedals, leaps backwards off one foot with the near knee up, stretches one arm up and back over his head to flick upwards with his fingertips, lands and steadies himself", {}

# ---------------------------------------------------------------- the actions
# action: (who, frames fn, loop, dt, canvas, x)
ACTIONS = {
 "run": ("P", lambda r: run_like(r, "run"), True, .07, 128, .5),
 "sprint": ("P", lambda r: run_like(r, "sprint"), True, .06, 128, .5),
 "jog": ("P", lambda r: run_like(r, "jog"), True, .09, 128, .5),
 "burst": ("P", burst, False, .07, 128, .4),
 "backpedal": ("P", backpedal, True, .09, 128, .5),
 "dribble": ("P", dribble, True, .085, 128, .5),
 "dribble_speed": ("P", dribble_speed, True, .07, 128, .5),
 "skill_stepover": ("P", lambda r: skill(r, "stepover"), False, .08, 128, .5),
 "skill_feint": ("P", lambda r: skill(r, "feint"), False, .08, 128, .5),
 "skill_flipflap": ("P", lambda r: skill(r, "elastico"), False, .07, 128, .5),
 "skill_dragback": ("P", lambda r: skill(r, "dragback"), False, .08, 128, .5),
 "skill_cut": ("P", lambda r: skill(r, "cut"), False, .08, 128, .5),
 "pass": ("P", lambda r: pass_inside(r, False), False, .07, 128, .5),
 "pass_standing": ("P", lambda r: pass_inside(r, True), False, .075, 128, .5),
 "cross": ("P", lambda r: cross(r, "cross"), False, .075, 160, .5),
 "long_pass": ("P", lambda r: cross(r, "long"), False, .075, 160, .5),
 "gk_high": ("K", gk_high, False, .08, 160, .5),
 "gk_set": ("K", gk_set, False, .07, 128, .5),
 "gk_dive_catch": ("K", gk_dive_catch, False, .075, 160, .5),
 "gk_tip_over": ("K", gk_tip_over, False, .08, 160, .5),
}
STYLE = ["", "smooth fluid motion", "weighty and athletic", "snappy readable key poses", "loose and natural", "powerful"]

# ---------------------------------------------------------------- PixelLab
def rest_kps(who, canvas, x):
    os.makedirs(KC, exist_ok=True)
    f = os.path.join(KC, f"{who}_{canvas}_{x}.json")
    if os.path.exists(f): return json.load(open(f))
    k = pl.estimate_skeleton(key_pose(START[who][0], canvas, x))["keypoints"]
    json.dump(k, open(f, "w")); return k

def to_kps(rest, rest_pose, poses, direction, canvas):
    R = {p["label"]: p for p in rest}
    J0 = world(rest_pose)
    def mid(D, a): return ((D["LEFT " + a][0] + D["RIGHT " + a][0]) / 2, (D["LEFT " + a][1] + D["RIGHT " + a][1]) / 2)
    P0 = {k: project(v, direction) for k, v in J0.items()}
    # canvas fraction per metre from the drawn hips-to-ankles length, so a swung leg is as long as the drawn one
    hpx = (R["LEFT LEG"]["y"] + R["RIGHT LEG"]["y"] - R["LEFT HIP"]["y"] - R["RIGHT HIP"]["y"]) / 2
    hm = mid(P0, "LEG")[1] - mid(P0, "HIP")[1]
    s = hpx / hm                        # canvas fraction per projected metre
    # match near/far sides: if the drawing's nearer hip is the other label from the model's, swap labels
    near_draw = R["LEFT HIP"].get("z_index", 0) - R["RIGHT HIP"].get("z_index", 0)
    near_mod = cam_depth(J0["LEFT HIP"], direction) - cam_depth(J0["RIGHT HIP"], direction)
    swap = direction in ("east", "west") and near_draw * near_mod < 0
    sw = (lambda l: l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT")) if swap else (lambda l: l)
    first = []
    for k in rest:
        nk = dict(k); lab = sw(k["label"])
        nk["z_index"] = int(round(cam_depth(J0[lab], direction) * 20)) if lab in J0 else int(round(k.get("z_index", 0)))
        first.append(nk)
    out = []
    for p in poses:
        J1 = world(p); fr = []
        for k in rest:
            lab = sw(k["label"]); nk = dict(k)
            if lab in J1:
                a, b = P0[lab], project(J1[lab], direction)
                nk["x"] = min(1, max(0, k["x"] + (b[0] - a[0]) * s))
                nk["y"] = min(1, max(0, k["y"] + (b[1] - a[1]) * s))
                nk["z_index"] = int(round(cam_depth(J1[lab], direction) * 20))
            else: nk["z_index"] = int(round(k.get("z_index", 0)))
            fr.append(nk)
        out.append(fr)
    return first, out

def clean(im, keeper):
    if not keeper:
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, a = px[x, y]
                if a and g > r + 25 and g > b + 15: px[x, y] = (0, 0, 0, 0)
    return pl.lone(im, max_px=400)

def one(action, i, dry=False):
    who, fn, loop, dt, canvas, x = ACTIONS[action]
    d = os.path.join(OUT, action, "%02d" % i)
    if os.path.exists(os.path.join(d, "meta.json")) and not dry: return action, i, "kept"
    r = random.Random(f"{action}-{i}")
    poses, words, var = fn(r)
    style = STYLE[i % len(STYLE)]
    rest = rest_kps(who, canvas, x)
    rest, kps = to_kps(rest, REST[who], poses, START[who][1], canvas)
    if dry: return kps, poses
    st = key_pose(START[who][0], canvas, x)
    act = words + (", " + style if style else "")
    ims = []
    seed = 2200 + i * 13
    if len(kps) <= 15:
        ims, _ = pl.pose_frames(st, rest, kps, DESC[who], act[:900], START[who][1], seed=seed, tag=f"c1r2_{action}_{i:02d}")
    else:
        ims, _ = pl.pose_frames(st, rest, kps[:15], DESC[who], act[:900], START[who][1], seed=seed, tag=f"c1r2_{action}_{i:02d}")
    ims = [clean(im, who == "K") for im in ims][:len(kps)]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
    json.dump({"action": action, "who": who, "loop": loop, "frames": len(ims), "dt": dt, "prompt": act, "seed": seed,
               "var": {k: (round(v, 2) if isinstance(v, float) else v) for k, v in var.items()}},
              open(os.path.join(d, "meta.json"), "w"), indent=1)
    return action, i, len(ims)

if __name__ == "__main__":
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(ACTIONS)
    n = next((int(a[4:]) for a in sys.argv if a.startswith("--n=")), 40)
    only = next(([int(x) for x in a[7:].split(",")] for a in sys.argv if a.startswith("--only=")), None)
    idx = only if only is not None else list(range(n))
    jobs = [(a, i) for i in idx for a in acts]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
