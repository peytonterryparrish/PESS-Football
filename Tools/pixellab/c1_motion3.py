"""v0.11 round 3: character-1 casting, 10 genuinely different takes per action.
Changes from round 2 (Tools/pixellab/c1_motion.py), after the owner's notes:
 - every take is its own hand-authored archetype (different structure, timing and prompt), not one motion with small jitter
 - right-footed: near/far legs are matched from the drawing (the lower drawn boot is the near leg), not from the
   estimator's z order, which flipped the 128-px canvas and made round 2's kicks left-footed
 - fluid motion: Catmull-Rom (Hermite) interpolation instead of smoothstep at every key; loops are cyclic; runs are
   12-frame cycles with counter-rotating shoulders, elbow opening on the back swing, arms crossing, stance-knee bob, head bob
 - nothing cut off: the take is placed (canvas size and x) so every keypoint stays inside the frame with a margin
 - cleaning only drops specks (<= 25 px islands) and the green the outfielder is never drawn in
 - the diving catch ends on the ground
  python Tools/pixellab/c1_motion3.py [action ...] [--only=0,1] [--dry]
Output: ArtWork/c1_round3/<action>/<NN>/f00.png... + meta.json"""
import os, sys, json, math, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
import poses
from poses import project, cam_depth, NEUTRAL
import c1_motion as m2
from c1_motion import world, mirror, key_pose, rest_kps, START, DESC, REST, ROOT
poses.TILT = math.radians(16)

OUT = os.path.join(ROOT, "ArtWork", "c1_round3")
NOWORDS = ("ball", " pass", "shot", "shoot")

# ---------------------------------------------------------------- interpolation
def _val(p, k): return p.get(k, NEUTRAL.get(k, 0))

def sample(keys, n, loop=False):
    """keys: [(time in frames, pose)]. Hermite/Catmull-Rom through every key (no ease-in/out stop at each key).
    loop: times in [0, n), wrapped. Returns n poses."""
    keys = sorted(keys, key=lambda k: k[0])
    if loop:
        ext = [(t - n, p) for t, p in keys[-2:]] + keys + [(t + n, p) for t, p in keys[:2]]
    else:
        ext = [(keys[0][0] - 1, keys[0][1])] + keys + [(keys[-1][0] + 1, keys[-1][1])]
    names = set(NEUTRAL) | {"air", "roll", "pitch", "yaw", "fwd"}
    for _, p in keys: names |= {k for k in p if k != "free"}
    out = []
    for f in range(n):
        j = 1
        while j < len(ext) - 3 and f > ext[j + 1][0]: j += 1
        t0, p0 = ext[j - 1]; t1, p1 = ext[j]; t2, p2 = ext[j + 1]; t3, p3 = ext[j + 2]
        h = max(1e-6, t2 - t1); u = min(1, max(0, (f - t1) / h))
        h00, h10, h01, h11 = 2*u**3 - 3*u**2 + 1, u**3 - 2*u**2 + u, -2*u**3 + 3*u**2, u**3 - u**2
        q = {}
        for k in names:
            a, b, c, d = _val(p0, k), _val(p1, k), _val(p2, k), _val(p3, k)
            m1 = (c - a) / max(1e-6, t2 - t0) * h; m2_ = (d - b) / max(1e-6, t3 - t1) * h
            if (k == "air"):                          # no overshoot below the grass
                m1, m2_ = (m1 if b > 0 else 0), (m2_ if c > 0 else 0)
            q[k] = h00 * b + h10 * m1 + h01 * c + h11 * m2_
        q["air"] = max(0, q.get("air", 0))
        if (p1.get("free") if u < .5 else p2.get("free")): q["free"] = 1
        out.append(q)
    return out

def seq(parts, n):
    """parts: [(frames since previous key, pose)] -> n poses spread over the whole sequence"""
    t = 0; keys = []
    for dt, p in parts: t += dt; keys.append((t, p))
    t0, T = keys[0][0], keys[-1][0]
    keys = [((k - t0) / max(1e-6, T - t0) * (n - 1), p) for k, p in keys]
    return sample(keys, n)

def W(**kw): return kw
def add(p, **kw): q = dict(p); q.update(kw); return q

# ---------------------------------------------------------------- gait engine (run, sprint, jog, back-pedal, dribble)
GD = dict(stride=1, lean=8, knee=1, heel=1, arm=40, el=85, open=15, cross=6, sb=10, twist=10, roll=2, bob=.5, air=.04,
          head=0, hb=4, n=12)

def gait_keys(v, touch=None):
    """one full cycle, right foot lands at t=0. Returns keys in [0, n)."""
    g = dict(GD); g.update(v)
    s, A, T, sb, cr, el, op = g["stride"], g["arm"], g["twist"], g["sb"], g["cross"], g["el"], g["open"]
    kn, hk, R = g["knee"], g["heel"], g["roll"]
    hd = g["head"] - g["lean"] * .55
    c = dict(lean=g["lean"])
    k0 = dict(c, head=hd, r_hip=28 * s, r_knee=10, l_hip=-24 * s, l_knee=min(140, 62 * hk), r_sh=-A * .8, l_sh=A,
              r_el=el - op, l_el=el + 8, twist=-T, r_shabd=sb + cr * .4, l_shabd=sb - cr)
    k1 = dict(c, lean=g["lean"] + 2, head=hd + g["hb"], r_hip=6 * s, r_knee=22 + 30 * g["bob"], l_hip=14 * kn,
              l_knee=min(140, 108 * hk), r_sh=-A * .25, l_sh=A * .3, r_el=el, l_el=el, twist=-T * .3, roll=R,
              r_shabd=sb, l_shabd=sb)
    k2 = dict(c, head=hd, r_hip=-32 * s, r_knee=14, l_hip=55 * kn, l_knee=78, r_sh=A, l_sh=-A * .8, r_el=el + 8,
              l_el=el - op, twist=T * .8, roll=R * .3, r_shabd=sb - cr, l_shabd=sb + cr * .4)
    k3 = dict(c, head=hd - g["hb"] * .5, r_hip=-20 * s, r_knee=min(140, 78 * hk), l_hip=46 * kn, l_knee=42, r_sh=A * .95,
              l_sh=-A * .75, r_el=el + 5, l_el=el - op * .8, twist=T, air=g["air"], r_shabd=sb - cr * .8,
              l_shabd=sb + cr * .3)
    half = [(0, k0), (.11, k1), (.25, k2), (.37, k3)]
    full = half + [(t + .5, mirror(p)) for t, p in half]
    n = g["n"]
    keys = [(t * n, p) for t, p in full]
    if touch:      # the right foot nudges it on, just before it lands again
        keys[-1] = (keys[-1][0], add(keys[-1][1], **touch))
    return keys, n

def gait(v, touch=None):
    keys, n = gait_keys(v, touch)
    return sample(keys, n, loop=True)

TOUCH = {"outside": dict(r_hip=34, r_knee=22, r_abd=-14, air=0),
         "inside": dict(r_hip=30, r_knee=28, r_abd=30, air=0),
         "laces": dict(r_hip=40, r_knee=14, r_abd=0, air=0),
         "sole": dict(r_hip=22, r_knee=45, r_abd=5, air=0, lean=4),
         "toe": dict(r_hip=38, r_knee=8, air=0)}

RUN = [
 ("upright long strider", W(stride=1.25, lean=4, knee=1.0, heel=.95, arm=42, el=82, open=14, twist=10, air=.07, bob=.4),
  "running upright with long elegant strides, tall posture, chest up, relaxed rhythmic arm swing"),
 ("short choppy cadence", W(stride=.7, lean=10, knee=.85, heel=.7, arm=32, el=98, open=6, twist=7, air=.02, bob=.3, hb=2),
  "running with short quick choppy steps, rapid cadence, compact arm action, busy feet"),
 ("forward-leaning powerhouse", W(stride=1.1, lean=21, knee=1.2, heel=1.0, arm=58, el=86, open=18, twist=16, roll=3, air=.05, bob=.7),
  "powerful running, body leaning well forward, driving hard off each foot, strong arm drive, muscular"),
 ("high knee drive", W(stride=1.0, lean=8, knee=1.55, heel=1.1, arm=52, el=92, open=12, twist=12, air=.06),
  "running with very high knee lift, thighs driving up to horizontal, springy, arms pumping"),
 ("loose floppy arms", W(stride=1.0, lean=9, knee=1.0, heel=1.0, arm=48, el=38, open=25, sb=24, cross=16, twist=18, roll=5, hb=7),
  "running loosely with floppy relaxed arms swinging nearly straight, shoulders rolling, a bit untidy"),
 ("arms across the body", W(stride=1.0, lean=10, knee=1.05, heel=1.0, arm=40, el=105, open=8, sb=0, cross=30, twist=22, roll=3),
  "running with arms swinging across the chest, strong shoulder rotation, torso twisting with every stride"),
 ("bouncy springy", W(stride=1.0, lean=6, knee=1.15, heel=1.25, arm=44, el=88, twist=10, air=.11, bob=.9, hb=6),
  "bouncy springy running, big vertical bounce on every stride, floating between steps, light on his toes"),
 ("head-down charger", W(stride=1.1, lean=17, head=14, knee=1.1, heel=1.0, arm=55, el=80, open=20, twist=14, roll=4, bob=.6),
  "charging forward with his head down and shoulders hunched, determined, arms thrashing"),
 ("relaxed low-arm glide", W(stride=1.12, lean=5, knee=.9, heel=.8, arm=24, el=70, open=8, sb=16, cross=4, twist=7, air=.05, bob=.25, hb=2),
  "gliding easy run, arms carried low and relaxed, smooth efficient stride, unhurried"),
 ("heavy-footed", W(stride=.9, lean=12, head=6, knee=.85, heel=.7, arm=40, el=96, open=10, twist=14, roll=6, air=.015, bob=1.0, hb=8),
  "heavy-footed running, landing hard on each step, shoulders rocking side to side, sinking into every stride"),
]
SPRINT = [
 ("upright track sprinter", W(stride=1.4, lean=12, knee=1.6, heel=1.25, arm=82, el=90, open=20, twist=14, air=.09, bob=.4),
  "sprinting like a track athlete: tall hips, huge knee lift, arms driving from hip to cheek, flying strides"),
 ("low drive phase", W(stride=1.2, lean=28, head=4, knee=1.35, heel=1.0, arm=72, el=88, open=22, twist=16, air=.04, bob=.8),
  "sprinting very low and leaning far forward, driving the ground back powerfully, arms hammering"),
 ("long-legged winger", W(stride=1.55, lean=14, knee=1.4, heel=1.3, arm=64, el=84, open=16, twist=12, air=.1, bob=.4),
  "a winger flying down the line: enormous strides, legs stretched out, floating, arms pumping"),
 ("short powerful turnover", W(stride=1.0, lean=18, knee=1.3, heel=1.0, arm=70, el=96, open=10, twist=10, air=.04, bob=.6, hb=3),
  "sprinting with short, very fast powerful steps, stocky and explosive, fists pumping quickly"),
 ("arms flailing wide", W(stride=1.3, lean=16, knee=1.35, heel=1.2, arm=75, el=60, open=30, sb=32, cross=-6, twist=18, roll=6, hb=6),
  "sprinting with arms flailing out wide, elbows out, raw and desperate"),
 ("chest out head back", W(stride=1.35, lean=7, head=-12, knee=1.5, heel=1.25, arm=78, el=88, open=18, twist=12, air=.08),
  "sprinting with chest pushed out and head tilted back, upright, legs reaching out in front"),
 ("arms across sprint", W(stride=1.3, lean=16, knee=1.4, heel=1.2, arm=66, el=100, open=10, sb=0, cross=32, twist=26, roll=4),
  "sprinting with arms whipping across the body, big shoulder rotation, hips and shoulders twisting hard"),
 ("bounding flight", W(stride=1.45, lean=13, knee=1.5, heel=1.35, arm=80, el=88, open=18, twist=12, air=.14, bob=.9, hb=5),
  "bounding sprint, long airborne phase on every stride, legs scissoring through the air"),
 ("quick heel-flick turnover", W(stride=1.15, lean=17, knee=1.25, heel=1.5, arm=68, el=92, open=14, twist=13, air=.06, bob=.5),
  "sprinting with heels flicking right up to his backside, very quick leg turnover, arms pumping"),
 ("all-out lunging", W(stride=1.55, lean=24, head=10, knee=1.45, heel=1.15, arm=88, el=80, open=26, twist=20, roll=6, air=.07, bob=.7, hb=6),
  "an all-out desperate sprint, lunging forward with every stride, arms pumping wildly, straining"),
]
JOG = [
 ("easy relaxed", W(stride=.7, lean=4, knee=.7, heel=.75, arm=26, el=92, open=8, twist=7, air=.02, bob=.5),
  "easy relaxed jog, light steps, loose arms"),
 ("bouncy on the toes", W(stride=.65, lean=5, knee=.8, heel=.95, arm=28, el=95, twist=6, air=.05, bob=.8, hb=5),
  "bouncy jog up on his toes, springing lightly"),
 ("low shuffle", W(stride=.5, lean=6, knee=.55, heel=.5, arm=20, el=100, open=4, twist=5, air=.005, bob=.4, hb=2),
  "low shuffling jog, feet barely leaving the grass, small steps"),
 ("loose low arms", W(stride=.72, lean=5, knee=.7, heel=.8, arm=30, el=45, open=18, sb=20, twist=10, roll=4, air=.02),
  "jogging with arms hanging low and swinging loosely, shoulders relaxed"),
 ("upright proud", W(stride=.78, lean=1, head=-6, knee=.85, heel=.8, arm=30, el=88, twist=8, air=.03, bob=.4),
  "upright proud jog, chest out, head high"),
 ("tired hunch", W(stride=.6, lean=12, head=12, knee=.6, heel=.6, arm=18, el=80, open=6, sb=14, twist=6, roll=5, air=.0, bob=1.0, hb=7),
  "tired jog, hunched over, heavy legs, arms low, plodding"),
 ("brisk tempo", W(stride=.85, lean=7, knee=.9, heel=.9, arm=36, el=90, twist=9, air=.03, bob=.5),
  "brisk tempo jog, purposeful rhythm, arms swinging"),
 ("wide-arm lumber", W(stride=.7, lean=6, knee=.7, heel=.7, arm=28, el=70, open=10, sb=30, twist=9, roll=7, air=.01, bob=.8, hb=4),
  "lumbering jog with arms held out wide from the body, rolling side to side"),
 ("springy long", W(stride=.9, lean=5, knee=.95, heel=.95, arm=32, el=86, twist=8, air=.06, bob=.6),
  "springy jog with long loping steps"),
 ("recovery trot", W(stride=.6, lean=8, head=4, knee=.65, heel=.65, arm=22, el=100, open=4, cross=14, twist=10, air=.01, bob=.7),
  "jogging back into position, compact trot, arms tucked in across the body"),
]
BACK = [
 ("quick short steps", W(stride=-.45, lean=-4, knee=.6, heel=.5, arm=18, el=80, sb=25, twist=5, air=.02, bob=.6, n=10),
  "back-pedalling with short quick steps, on his toes, arms out for balance"),
 ("long reaching steps", W(stride=-.75, lean=-6, knee=.7, heel=.6, arm=22, el=70, sb=22, twist=8, air=.03, n=10),
  "back-pedalling with long reaching steps backwards, chest up"),
 ("low crouched", W(stride=-.45, lean=14, knee=.6, heel=.5, arm=16, el=95, sb=35, twist=5, bob=1.2, air=.01, n=10),
  "back-pedalling crouched low like a defender, knees well bent, arms wide"),
 ("upright jog back", W(stride=-.55, lean=-2, head=-4, knee=.7, heel=.8, arm=26, el=90, sb=10, twist=6, air=.03, n=10),
  "jogging backwards upright, arms swinging naturally"),
 ("arms wide", W(stride=-.5, lean=0, knee=.6, heel=.6, arm=12, el=40, sb=55, twist=4, air=.02, n=10),
  "back-pedalling with both arms spread wide out to the sides"),
 ("arms pumping", W(stride=-.6, lean=-2, knee=.75, heel=.7, arm=40, el=95, sb=8, twist=10, air=.04, n=10),
  "fast back-pedal with arms pumping hard"),
 ("hop shuffle", W(stride=-.35, lean=4, knee=.5, heel=.5, arm=14, el=85, sb=30, twist=4, air=.06, bob=.9, n=10),
  "little hopping shuffle backwards, staying balanced"),
 ("heavy retreat", W(stride=-.5, lean=-6, head=6, knee=.6, heel=.5, arm=20, el=100, sb=15, twist=8, roll=5, bob=1.0, air=.0, n=10),
  "heavy retreating back-pedal, rocking side to side"),
 ("bouncing on toes", W(stride=-.4, lean=2, knee=.65, heel=.8, arm=20, el=90, sb=20, twist=5, air=.07, bob=.7, n=10),
  "bouncing on his toes moving backwards, light and alert"),
 ("leaning back hurry", W(stride=-.7, lean=-12, head=10, knee=.8, heel=.7, arm=34, el=75, sb=20, twist=9, air=.03, n=10),
  "hurrying backwards leaning back, arms flapping for balance"),
]
DRIBBLE = [
 ("samba", W(stride=.55, lean=14, knee=.7, heel=.6, arm=22, el=60, sb=48, cross=-10, twist=14, roll=9, bob=1.2, air=.02, hb=6), "outside",
  "flair dribbling: low centre of gravity, quick dancing feet, hips swaying, arms out wide and loose, touches with the outside of the right boot"),
 ("upright head-up", W(stride=.7, lean=5, head=-6, knee=.8, heel=.7, arm=26, el=80, sb=22, twist=8, air=.03), "laces",
  "dribbling upright with his head up scanning, easy strides, little pushes with the laces of the right boot"),
 ("crouched close control", W(stride=.35, lean=20, head=10, knee=.55, heel=.45, arm=14, el=70, sb=40, twist=6, bob=1.6, air=.0, hb=3), "inside",
  "close control dribbling, crouched very low over his feet, tiny quick steps, arms out wide, head down"),
 ("stutter hops", W(stride=.4, lean=12, knee=.7, heel=.6, arm=20, el=75, sb=38, twist=10, roll=6, air=.07, bob=1.0, hb=5), "sole",
  "stutter-step dribbling, quick little hops and shuffles, rolling it with the sole of the right boot, ready to burst"),
 ("big shoulder swerves", W(stride=.6, lean=13, knee=.75, heel=.6, arm=24, el=60, sb=42, twist=22, roll=16, bob=1.0, air=.02, hb=4), "outside",
  "dribbling with big body swerves, dipping one shoulder then the other, hips swinging side to side"),
 ("arms flapping rhythm", W(stride=.5, lean=12, knee=.7, heel=.7, arm=40, el=40, sb=55, cross=-14, twist=12, roll=8, bob=1.0, air=.03, hb=6), "toe",
  "rhythmic dribbling with arms flapping out wide like wings, light quick steps, little prods with the right toe"),
 ("sole roll", W(stride=.4, lean=8, knee=.6, heel=.5, arm=18, el=80, sb=35, twist=16, roll=10, bob=.8, air=.01), "sole",
  "slow teasing dribble, rolling it across with the sole of the right boot, body leaning, arms out"),
 ("inside-outside chop", W(stride=.5, lean=12, knee=.7, heel=.6, arm=22, el=70, sb=40, twist=18, roll=12, bob=1.1, air=.02, hb=4), "inside",
  "dribbling with quick inside-outside chops of the right foot, body twisting, hips loose"),
 ("hunched shield", W(stride=.45, lean=18, head=6, knee=.6, heel=.5, arm=18, el=40, sb=60, cross=-20, twist=8, roll=5, bob=1.2, air=.0), "outside",
  "hunched shielding dribble, back bent, left arm held out to fend off, short careful touches with the right foot"),
 ("casual stroll", W(stride=.6, lean=4, head=-2, knee=.6, heel=.6, arm=16, el=60, sb=14, twist=6, roll=3, bob=.5, air=.01, n=14), "laces",
  "casual relaxed dribble at walking pace, upright, confident, little nudges with the right foot"),
]
DRIBBLE_SPEED = [(nm, add(v, n=12), t, w) for nm, v, t, w in [
 ("winger knock-on", RUN[2][1], "laces", "running fast with it, knocking it ahead with the laces of the right boot every few strides, arms pumping"),
 ("long-stride push", RUN[0][1], "laces", "long elegant strides at speed, long pushes ahead with the right foot, head up"),
 ("quick-feet speed", RUN[1][1], "outside", "fast short steps with constant little touches with the outside of the right boot"),
 ("high-knee carry", RUN[3][1], "toe", "carrying it at speed with high knees, prodding it on with the right toe"),
 ("swerving run", add(RUN[4][1], roll=10, twist=20), "outside", "a swerving run at speed, shoulders dipping, steering it with the outside of the right boot"),
 ("arms-across burst", RUN[5][1], "inside", "dribbling at pace with arms across the body, guiding it with the inside of the right foot"),
 ("bounding carry", RUN[6][1], "laces", "bounding along at speed, long airborne strides, pushing it ahead with the right foot"),
 ("head-down charge", RUN[7][1], "laces", "charging forward head down at speed, bulldozing ahead, big right-foot pushes"),
 ("gliding carry", RUN[8][1], "outside", "gliding with it at speed, smooth and relaxed, caressing it with the outside of the right boot"),
 ("powerful barrel", RUN[9][1], "laces", "a powerful barrelling run at speed, heavy strides, shoulders rocking, shoving it on with the right foot"),
]]

# ---------------------------------------------------------------- burst
def burst(v):
    L, a, s, prep = v["lean"], v["arm"], v["s"], v["prep"]
    st = dict(r_el=12, l_el=12, r_shabd=8, l_shabd=8)
    p = [(0, st)]
    if prep == "fall": p += [(2, dict(lean=14, r_hip=4, l_hip=4, r_knee=10, l_knee=10, r_sh=10, l_sh=10, r_el=30, l_el=30))]
    if prep == "drop": p += [(2, dict(lean=10, r_hip=-25, r_knee=30, l_hip=20, l_knee=40, r_sh=20, l_sh=-20, r_el=70, l_el=70))]
    if prep == "hop": p += [(1, dict(lean=6, r_hip=20, l_hip=20, r_knee=35, l_knee=35, air=.06, r_shabd=30, l_shabd=30)),
                            (2, dict(lean=14, r_hip=35, l_hip=35, r_knee=60, l_knee=60, r_shabd=25, l_shabd=25, r_sh=-15, l_sh=-15))]
    if prep == "crouch": p += [(2, dict(lean=30, r_hip=60, l_hip=60, r_knee=95, l_knee=95, r_sh=-40, l_sh=-40, r_el=60, l_el=60, head=-20))]
    if prep == "jab": p += [(1, dict(lean=12, r_hip=20, r_knee=20, l_hip=-5, l_knee=25, r_sh=-20, l_sh=25, r_el=80, l_el=80))]
    if prep == "false": p += [(2, dict(lean=4, l_hip=-25, l_knee=30, r_hip=15, r_knee=30, r_sh=-20, l_sh=20, r_el=70, l_el=70))]
    if prep == "sideways": p += [(2, dict(yaw=60, lean=12, r_hip=10, r_knee=40, l_hip=10, l_knee=40, r_shabd=30, l_shabd=30))]
    yaw0 = 60 if prep == "sideways" else 0
    d = dict(r_el=88, l_el=88)
    for i in range(4):
        f = 1 - i / 4; leg = i % 2 == 0
        q = dict(d, lean=L * (1 - i * .13), head=-L * .6, yaw=yaw0 * f * .5, air=.02 * i + v.get("air", 0) * i,
                 r_hip=(-30 * s if leg else 70 + v["knee"]), r_knee=(10 if leg else 95 + v["knee"]),
                 l_hip=(70 + v["knee"] if leg else -30 * s), l_knee=(95 + v["knee"] if leg else 10),
                 r_sh=(60 * a if leg else -50 * a), l_sh=(-50 * a if leg else 60 * a), twist=(12 if leg else -12) * a,
                 r_shabd=v.get("sb", 10), l_shabd=v.get("sb", 10))
        p.append((2 if i else 2, q))
    return seq(p, v.get("n", 12))

BURST = [
 ("forward fall", W(prep="fall", lean=38, arm=1.4, s=.8, knee=0), "falling forward from standing into a sprint, low drive, short pushing steps, arms pumping"),
 ("drop step", W(prep="drop", lean=32, arm=1.5, s=.8, knee=5), "a drop step back with the right foot then exploding forward into a sprint"),
 ("split-step hop", W(prep="hop", lean=34, arm=1.4, s=.85, knee=0, air=.01), "a little split-step hop then bursting into a sprint"),
 ("crouch and explode", W(prep="crouch", lean=40, arm=1.6, s=.9, knee=10), "sinks into a deep crouch then explodes forward like a sprinter off the blocks"),
 ("jab step", W(prep="jab", lean=30, arm=1.3, s=.75, knee=0), "a short jab step with the right foot then accelerating hard"),
 ("false step", W(prep="false", lean=30, arm=1.3, s=.8, knee=0), "a false step backwards with the left foot then driving forward into a sprint"),
 ("side-on turn and go", W(prep="sideways", lean=30, arm=1.4, s=.8, knee=0), "standing side-on, pivots and bursts forward into a sprint"),
 ("wide-arm scramble", W(prep="fall", lean=34, arm=1.2, s=.7, knee=-5, sb=40), "scrambling acceleration, arms flung out wide, short quick steps"),
 ("upright quick start", W(prep="jab", lean=18, arm=1.5, s=.9, knee=10, air=.01), "a quick upright start, high knees, fast arms, getting up to speed"),
 ("big bounding start", W(prep="drop", lean=26, arm=1.7, s=1.15, knee=15, air=.03), "bursting away with big bounding first strides, huge arm drive"),
]

# ---------------------------------------------------------------- skills (building blocks, right foot leads)
def D(low=26, lean=16, ab=55): return dict(lean=lean, head=10, r_knee=low, l_knee=low, r_hip=8, l_hip=8, r_shabd=ab * .7,
                                          l_shabd=ab * .7, r_el=55, l_el=55)
def run_step(yaw, leg, lean=16):
    p = dict(lean=lean, head=-6, l_hip=-25, l_knee=40, r_hip=45, r_knee=70, r_sh=-40, l_sh=40, r_el=85, l_el=85, yaw=yaw, twist=-8)
    return p if leg == "r" else add(mirror(p), yaw=yaw, air=.04)
def jog_step(leg):
    p = dict(lean=10, l_hip=-15, l_knee=40, r_hip=25, r_knee=30, r_sh=-20, l_sh=20, r_el=80, l_el=80, r_shabd=25, l_shabd=25)
    return p if leg == "r" else mirror(p)

def B(name, b, k=1.0, yaw=0):
    """skill blocks: list of (frames, pose). b = base stance pose."""
    sw, rl = .08 * k, 14 * k
    if name == "so_r":   # step-over with the right: leg circles over from inside to outside, body lurches right
        return [(1, add(b, r_hip=45, r_knee=85, r_abd=-22 * k)), (1, add(b, r_hip=40, r_knee=70, r_abd=35 * k, side=sw * .5, roll=rl * .5)),
                (1, add(b, r_hip=6, r_knee=b["r_knee"] + 20, r_abd=28 * k, side=sw, roll=rl, lean=b["lean"] + 4, l_shabd=75, r_shabd=25))]
    if name == "so_l": return [(f, add(mirror(p), yaw=p.get("yaw", 0))) for f, p in B("so_r", b, k)]
    if name == "scissor_r":   # outside to inside
        return [(1, add(b, r_hip=45, r_knee=85, r_abd=30 * k, side=sw * .3)), (1, add(b, r_hip=38, r_knee=70, r_abd=-25 * k, side=-sw * .5, roll=-rl * .5)),
                (1, add(b, r_hip=6, r_knee=b["r_knee"] + 20, r_abd=-20 * k, side=-sw, roll=-rl, lean=b["lean"] + 4, r_shabd=75, l_shabd=25))]
    if name == "feint_r":
        return [(2, add(b, side=sw * 1.1, roll=rl * 1.3, r_knee=b["r_knee"] + 30, l_hip=-5, r_shabd=20, l_shabd=85, lean=b["lean"] + 8, twist=-18 * k)),
                (1, add(b, side=sw * 1.2, roll=rl * 1.4, r_knee=b["r_knee"] + 35, r_shabd=20, l_shabd=85, lean=b["lean"] + 9, twist=-20 * k))]
    if name == "feint_l": return [(f, mirror(p)) for f, p in B("feint_r", b, k)]
    if name == "push_l":    # pushes off the right foot to go left
        return [(2, add(b, side=-sw * .5, roll=-rl, l_hip=30, l_abd=30, l_knee=45, r_knee=b["r_knee"] + 20, lean=b["lean"] + 10, twist=15, r_shabd=80, l_shabd=25))]
    if name == "flip_r":     # elastico: out with the outside, snap back with the inside
        return [(1, add(b, r_hip=22, r_abd=32 * k, twist=12, side=.03, roll=6, l_shabd=75)), (1, add(b, r_hip=26, r_knee=b["r_knee"] - 5, r_abd=40 * k, twist=18, side=.05, roll=10, l_shabd=85)),
                (1, add(b, r_hip=30, r_abd=-22 * k, twist=-12, side=-.02, roll=-6, r_shabd=70)), (1, add(b, r_hip=24, r_knee=b["r_knee"] + 5, r_abd=-32 * k, twist=-20, side=-.05, roll=-10, r_shabd=85))]
    if name == "rflip_r":    # reverse: in with the inside, out with the outside
        return [(1, add(b, r_hip=24, r_abd=-24 * k, twist=-14, side=-.03, roll=-7, r_shabd=75)), (1, add(b, r_hip=28, r_abd=-30 * k, twist=-18, side=-.05, roll=-10)),
                (1, add(b, r_hip=30, r_abd=34 * k, twist=14, side=.03, roll=8, l_shabd=80)), (1, add(b, r_hip=24, r_abd=40 * k, twist=20, side=.05, roll=11, l_shabd=85))]
    if name == "drag_r":     # sole on top, roll it back
        return [(1, add(b, r_hip=32, r_knee=30, lean=b["lean"] - 4)), (1, add(b, r_hip=26, r_knee=32, lean=b["lean"] - 7)),
                (1, add(b, r_hip=-20 * k, r_knee=48, lean=-2, l_knee=b["l_knee"] + 15, twist=-18))]
    if name == "turn":       # turn round by `yaw`
        return [(2, add(b, yaw=yaw * .5, lean=8, r_hip=-10, r_knee=40, l_hip=20, l_knee=40, twist=-20 if yaw < 0 else 20)), (1, add(b, yaw=yaw, lean=12))]
    if name == "chop_r":     # inside of the right boot cuts it behind the standing leg
        return [(1, add(b, l_hip=15, l_knee=25, r_hip=-45 * k, r_knee=95, l_shabd=60, r_shabd=40, twist=-15, lean=6)),
                (1, add(b, l_hip=10, l_knee=35, r_hip=10, r_knee=60, r_abd=-30 * k, twist=20, l_shabd=55, lean=8)),
                (1, add(b, l_knee=40, r_hip=0, r_knee=70, r_abd=-35 * k, twist=35, yaw=yaw, l_shabd=50, lean=10))]
    if name == "fakekick":   # big right-leg wind-up
        return [(2, add(b, lean=4, l_hip=12, l_knee=25, r_hip=-55 * k, r_knee=100, l_shabd=70, r_shabd=40, twist=-20, head=12))]
    if name == "hook_out":   # outside of the right boot hooks it away to the right
        return [(1, add(b, r_hip=30, r_knee=25, r_abd=-25 * k, twist=20, roll=8)), (1, add(b, r_hip=12, r_knee=40, r_abd=-35 * k, twist=30, yaw=yaw, roll=12))]
    if name == "hop": return [(1, add(b, air=.07, r_knee=b["r_knee"] + 15, l_knee=b["l_knee"] + 15)), (1, b)]
    if name == "stop": return [(2, add(b, lean=b["lean"] - 6, r_hip=20, r_knee=30, l_hip=-5, l_knee=b["l_knee"] + 10, r_shabd=40, l_shabd=40)), (2, add(b, lean=6))]
    if name == "roulette":   # Marseille turn: drag with the right, spin, drag with the left
        return [(1, add(b, r_hip=30, r_knee=30)), (1, add(b, yaw=yaw * .25, r_hip=-15, r_knee=45, twist=-25)), (1, add(b, yaw=yaw * .5, lean=4, l_hip=20, l_knee=30)),
                (1, add(b, yaw=yaw * .75, l_hip=-15, l_knee=45, twist=25)), (1, add(b, yaw=yaw, lean=10))]
    if name == "shift":      # La Croqueta: inside of the right to inside of the left
        return [(1, add(b, r_abd=30, r_hip=15, side=.04, roll=6)), (1, add(b, l_abd=30, l_hip=15, side=-.08, roll=-10, twist=10)), (1, add(b, side=-.1, roll=-6))]
    raise KeyError(name)

def go(yaw, lean=16, n=3):
    out = []
    for i in range(n): out.append((2, run_step(yaw, "r" if i % 2 == 0 else "l", lean)))
    return out

def skill_take(spec, n):
    """spec: dict(start='stand'|'jog'|'run', low, lean, ab, k, moves=[...], exit=yaw or None)"""
    b = D(spec.get("low", 26), spec.get("lean", 16), spec.get("ab", 55))
    st = spec.get("start", "jog")
    parts = [(0, dict(r_el=12, l_el=12) if st == "stand" else jog_step("l") if st == "jog" else run_step(0, "l"))]
    if st != "stand": parts.append((2, jog_step("r") if st == "jog" else run_step(0, "r")))
    parts.append((2, b))
    for mv in spec["moves"]:
        nm, yaw = (mv if isinstance(mv, tuple) else (mv, 0))
        parts += B(nm, b, spec.get("k", 1.0), yaw)
    if spec.get("exit") is not None:
        y = spec["exit"]; parts += go(y + spec.get("turned", 0), spec.get("lean", 16) + 2, spec.get("steps", 2))
    return seq(parts, n)

L, R_ = -35, 35   # exit to his left / right (yaw)
STEPOVER = [
 ("single, go left", W(moves=["so_r", "push_l"], exit=L), "a step-over: right leg circles over the top, body lurches right, then he pushes off and bursts away left"),
 ("double", W(moves=["so_r", "so_l"], exit=R_), "a double step-over: right leg circles over, then the left, body lurching low one way then the other, then bursts away"),
 ("triple", W(moves=["so_r", "so_l", "so_r"], exit=L, k=.8, steps=1), "three quick step-overs in a row, legs whirling over the top, then a burst away"),
 ("fast chops", W(moves=["so_r", "so_l", "so_r", "so_l"], exit=0, k=.55, low=30, steps=1), "rapid little step-overs, feet whirring, body bobbing low, then darts forward"),
 ("from standstill", W(start="stand", moves=["so_r", "push_l"], exit=L, low=22), "standing still facing the defender, a sudden step-over with the right leg then explodes away left"),
 ("step-over and cut", W(moves=["so_r", ("chop_r", -50)], exit=-90), "a step-over with the right leg then cuts it back inside with the inside of the right boot and goes"),
 ("scissors", W(moves=["scissor_r"], exit=R_), "a scissors: the right leg swings round from outside to inside over the top, body swaying, then accelerates away right"),
 ("deep lunge", W(moves=["so_r", "push_l"], exit=L, k=1.4, low=36, lean=22), "a huge lunging step-over, dropping very low and leaning far right, then exploding away left"),
 ("at speed", W(start="run", moves=["so_r"], exit=0, k=.8, lean=14, low=20, steps=3), "running at speed, a step-over in full stride without breaking pace, then keeps sprinting"),
 ("step-over and stop", W(moves=["so_r", "so_l", "stop"], exit=None), "a double step-over then stops dead, upright, poised, arms out"),
]
FEINT = [
 ("shoulder drop right, go left", W(moves=["feint_r", "push_l"], exit=L), "a body feint: dips his shoulder and drops hard right, then explodes away left"),
 ("double feint", W(moves=["feint_r", "feint_l", "push_l"], exit=L, k=.8), "feints one way, then the other, then the first way again and bursts away"),
 ("from standstill", W(start="stand", moves=["feint_r", "push_l"], exit=L, low=22), "standing, a sudden sharp body feint to the right, then goes left"),
 ("hip swivel", W(moves=["feint_r", "feint_l"], exit=R_, k=.6, ab=40), "a quick hip swivel, hips snapping one way then the other, then away"),
 ("head and shoulders", W(moves=["feint_r"], exit=L, k=.7, lean=10, low=16), "a subtle head-and-shoulders dummy to the right, then glides away left"),
 ("feint and stop", W(moves=["feint_r", "stop"], exit=None), "a body feint to the right then stops dead and stands tall, balanced"),
 ("at speed", W(start="run", moves=["feint_r"], exit=L, k=.8, lean=14, steps=3), "running at speed, a sharp shoulder dip without slowing, then veers left"),
 ("big lunge", W(moves=["feint_r", "push_l"], exit=L, k=1.5, low=38, lean=24), "a huge exaggerated lunge right, almost falling, then springs away left"),
 ("feint left, go right", W(moves=["feint_l", ("hook_out", 30)], exit=R_), "dips left, then takes it away right with the outside of the right boot"),
 ("stutter feint", W(moves=["hop", "feint_r", "hop", "push_l"], exit=L, k=.8), "little stutter hops, a body feint, another hop, then he goes"),
]
FLIP = [
 ("classic", W(moves=["flip_r"], exit=L), "a flip-flap: the right foot pushes out with the outside of the boot then snaps back across with the inside in one whip, then he darts away"),
 ("slow wind-up", W(moves=["flip_r"], exit=L, k=1.3, low=32, steps=2), "a slow teasing flip-flap, swaying first, then the right foot flicks out and snaps back"),
 ("reverse", W(moves=["rflip_r"], exit=R_), "a reverse flip-flap: inside of the right boot first, then flicks out with the outside and goes"),
 ("double", W(moves=["flip_r", "flip_r"], exit=L, k=.8, steps=1), "two flip-flaps in a row, the right foot whipping out and back twice"),
 ("from standstill", W(start="stand", moves=["flip_r"], exit=L, low=22), "standing still, a sudden flip-flap with the right foot, then explodes away"),
 ("at speed", W(start="run", moves=["flip_r"], exit=L, k=.8, lean=14, steps=2), "running at pace, a quick flip-flap in stride, then on"),
 ("flip then cut", W(moves=["flip_r", ("chop_r", -50)], exit=-90, k=.8, steps=1), "a flip-flap, then a cut back with the inside of the right foot and away"),
 ("small and subtle", W(moves=["flip_r"], exit=L, k=.55, low=22, lean=12), "a tiny subtle flip-flap, barely moving the body, very quick"),
 ("big exaggerated lean", W(moves=["flip_r"], exit=L, k=1.5, low=34, lean=22, ab=75), "a huge flip-flap with a big lean, arms flung out wide"),
 ("hop flip", W(moves=["hop", "flip_r", "hop"], exit=L), "a little hop, flip-flap with the right foot, a hop, then away"),
]
DRAG = [
 ("drag and turn", W(moves=["drag_r", ("turn", -180)], exit=0, turned=-180), "a drag-back: sole of the right boot on top, rolls it back, spins round and goes the other way"),
 ("drag and stop", W(moves=["drag_r", "stop"], exit=None), "a drag-back with the sole of the right boot, then stops and stands poised"),
 ("drag and go sideways", W(moves=["drag_r", ("turn", -90)], exit=0, turned=-90), "drags it back with the right sole then turns sideways and accelerates"),
 ("Marseille roulette", W(moves=[("roulette", -360)], exit=0, steps=2), "a full spinning roulette: drags it with the right sole, spins all the way round, drags with the left, and carries on forward"),
 ("double drag", W(moves=["drag_r", "drag_r"], exit=0, k=.7), "two quick drag-backs with the sole of the right boot, then pushes forward again"),
 ("shift across", W(moves=["shift"], exit=L), "shifts it quickly from the inside of the right boot to the inside of the left, sidestepping, then goes"),
 ("V-move", W(moves=["drag_r", ("hook_out", 40)], exit=40), "a V-move: drags it back with the right sole then pushes it forward and wide, and accelerates"),
 ("shielding drag", W(moves=["drag_r", ("turn", -120)], exit=0, turned=-120, lean=22, low=34, ab=80), "a crouched shielding drag-back, arm out to hold off, then turns away"),
 ("sole roll across", W(moves=[("roulette", -40), "drag_r"], exit=L, k=.7), "rolls it sideways across his body with the right sole, then drags it back and darts off"),
 ("drag at speed", W(start="run", moves=["drag_r", ("turn", -180)], exit=0, turned=-180, steps=1), "running in, plants and drags it back with the right sole, spins and sprints the other way"),
]
CUT = [
 ("Cruyff turn", W(moves=["fakekick", ("chop_r", -150)], exit=0, turned=-170), "a Cruyff turn: shapes to kick with the right, instead drags it behind his standing leg with the inside of the boot, turns and goes"),
 ("fake kick inside cut", W(moves=["fakekick", ("chop_r", -60)], exit=-70), "a big fake kick with the right, then cuts it inside with the inside of the boot and accelerates"),
 ("outside hook", W(moves=["fakekick", ("hook_out", 60)], exit=60), "fakes to kick, then hooks it away with the outside of the right boot and goes"),
 ("chop at speed", W(start="run", moves=[("chop_r", -90)], exit=-90, k=1.2), "running at speed, a sharp chop with the inside of the right boot, cutting across, and away"),
 ("double fake", W(moves=["fakekick", "stop", "fakekick", ("chop_r", -60)], exit=-70, k=.8, steps=1), "two fake kicks with the right foot, then a cut inside"),
 ("fake cross chop", W(moves=["fakekick", ("chop_r", -120)], exit=-130, k=1.3, lean=10), "a huge wind-up as if to whip it in, then chops it back with the inside of the right boot"),
 ("quick hook", W(moves=[("chop_r", -45)], exit=-45, k=.7, steps=2), "a quick little hook with the inside of the right boot, changing direction sharply"),
 ("fake and stop", W(moves=["fakekick", "stop"], exit=None), "a big fake kick with the right, then stops dead with his arms out"),
 ("cut and spin", W(moves=[("chop_r", -90), ("turn", -270)], exit=0, turned=-270, steps=1), "cuts it with the inside of the right foot and spins right round, then goes"),
 ("standing fake", W(start="stand", moves=["fakekick", ("chop_r", -80)], exit=-80), "standing, a sudden fake kick with the right then a cut inside"),
]

# ---------------------------------------------------------------- inside-of-the-right-foot passes
def stand(**kw): return dict(dict(r_el=12, l_el=12), **kw)
ARMS = {"wide": lambda a: dict(l_shabd=a, r_shabd=a * .8, l_sh=15),
        "left_up": lambda a: dict(l_shabd=a * .8, l_sh=a * .9, l_el=30, r_shabd=a * .4),
        "low": lambda a: dict(l_shabd=a * .45, r_shabd=a * .35, l_el=30, r_el=30),
        "both_up": lambda a: dict(l_shabd=a, r_shabd=a, l_sh=40, r_sh=-10, l_el=60, r_el=60)}

def side_foot(v):
    bs, ft, op, a, lo, tw = v["bs"], v["ft"], v["op"], v["arm"], v["lean"], v["tw"]
    arms = ARMS[v["arms"]](a)
    yaw = v.get("yaw", 0)
    apps = {"stand": [(0, stand())],
            "walk": [(0, dict(lean=3, l_hip=15, l_knee=10, r_hip=-12, r_knee=20, r_sh=12, l_sh=-12, r_el=25, l_el=25, yaw=yaw)),
                     (3, dict(lean=3, r_hip=15, r_knee=10, l_hip=-12, l_knee=20, r_sh=-12, l_sh=12, r_el=25, l_el=25, yaw=yaw))],
            "jog": [(0, dict(lean=6, l_hip=25, l_knee=18, r_hip=-20, r_knee=50, r_sh=25, l_sh=-25, r_el=80, l_el=80, yaw=yaw))],
            "run": [(0, dict(lean=10, r_hip=30, r_knee=15, l_hip=-25, l_knee=70, r_sh=-35, l_sh=35, r_el=85, l_el=85, yaw=yaw)),
                    (2, dict(lean=10, l_hip=30, l_knee=15, r_hip=-25, r_knee=70, l_sh=-35, r_sh=35, r_el=85, l_el=85, yaw=yaw, air=.03))]}
    p = list(apps[v["app"]])
    sp = v.get("speed", 1)
    long = v.get("lunge", 0)
    p += [(2 * sp, dict(arms, lean=lo * .4, l_hip=12 + long, l_knee=22 + long, r_hip=-bs * .55, r_knee=55, r_abd=op * .5, twist=-tw * .6, yaw=yaw * .6)),
          (2 * sp, dict(arms, lean=lo * .3, l_hip=8 + long * .5, l_knee=26 + long, r_hip=-bs, r_knee=72, r_abd=op * .85, twist=-tw, yaw=yaw * .4)),
          (2 * sp, dict(arms, lean=lo * .8, l_hip=3, l_knee=28 + long, r_hip=2, r_knee=34, r_abd=op, twist=-tw * .2, head=8, yaw=yaw * .2)),
          (1, dict(arms, lean=lo, l_hip=2, l_knee=26 + long, r_hip=26, r_knee=12, r_abd=op, twist=tw * .5, head=10)),
          (2 * sp, dict(arms, lean=lo * .9, l_hip=0, l_knee=22 + long * .5, r_hip=ft, r_knee=8, r_abd=op * .9, twist=tw, head=8,
                        air=.05 if v.get("finish") == "hop" else 0))]
    fin = v.get("finish", "step")
    if fin == "hold": p += [(3, dict(arms, lean=lo * .8, l_knee=20, r_hip=ft * .92, r_knee=10, r_abd=op * .85, twist=tw, head=6))]
    if fin == "hop": p += [(2, dict(arms, lean=lo * .6, l_hip=10, l_knee=40, r_hip=ft * .7, r_knee=20, r_abd=op * .6, twist=tw * .8, air=.02)),
                           (2, stand(l_hip=5, l_knee=10, r_hip=10, r_knee=15))]
    if fin == "step": p += [(2, dict(lean=5, l_hip=-5, l_knee=20, r_hip=18, r_knee=22, r_abd=10, l_shabd=25, r_shabd=20)),
                            (2, dict(lean=6, l_hip=-20, l_knee=45, r_hip=12, r_knee=15, r_sh=20, l_sh=-20, r_el=60, l_el=60))]
    if fin == "jog": p += [(2, dict(lean=8, l_hip=-25, l_knee=60, r_hip=20, r_knee=20, r_sh=-25, l_sh=25, r_el=80, l_el=80)),
                           (2, dict(lean=8, r_hip=-25, r_knee=60, l_hip=25, l_knee=20, l_sh=-25, r_sh=25, r_el=80, l_el=80, air=.03))]
    if fin == "settle": p += [(3, stand())]
    return seq(p, v.get("n", 12))

PASS = [
 ("jog-in classic", W(app="jog", bs=36, ft=42, op=38, arm=40, arms="wide", lean=8, tw=14, finish="step"),
  "a side-foot kicking swing on the move: plants the left foot, right foot turned out so the inside of the boot faces forward, ankle locked, sweeps through, arms out"),
 ("quick one-touch jab", W(app="jog", bs=18, ft=24, op=34, arm=25, arms="low", lean=6, tw=8, finish="jog", speed=.6, n=10),
  "a quick one-touch side-foot prod on the move, tiny backswing, right foot turned out, straight back into stride"),
 ("running sweep", W(app="run", bs=42, ft=50, op=36, arm=45, arms="wide", lean=14, tw=16, finish="jog", n=13),
  "running in, a long sweeping side-foot swing with the inside of the right foot, body leaning over, carries on running"),
 ("walking pace", W(app="walk", bs=34, ft=40, op=40, arm=30, arms="low", lean=4, tw=10, finish="hold", n=13),
  "walking up, an unhurried upright side-foot swing with the inside of the right foot, holds the follow-through"),
 ("arched over, arm up", W(app="jog", bs=40, ft=44, op=38, arm=70, arms="left_up", lean=18, tw=14, finish="step"),
  "a side-foot sweep with the body arched forward over the right foot, left arm raised high for balance"),
 ("swivel across body", W(app="jog", bs=38, ft=46, op=42, arm=50, arms="wide", lean=10, tw=30, finish="hop"),
  "swivels the hips and sweeps the inside of the right foot across his body, hops on through"),
 ("firm driven", W(app="jog", bs=48, ft=60, op=34, arm=55, arms="both_up", lean=12, tw=18, finish="hop", n=13),
  "a firm driven side-foot strike with the inside of the right foot, big swing, follows through high, hops forward"),
 ("soft cushioned", W(app="walk", bs=22, ft=28, op=40, arm=20, arms="low", lean=6, tw=6, finish="settle", speed=1.3, n=12),
  "a soft, gentle side-foot touch with the inside of the right foot, minimal swing, calm and balanced"),
 ("angled approach", W(app="jog", bs=40, ft=46, op=38, arm=45, arms="wide", lean=10, tw=16, finish="step", yaw=-25),
  "approaching at an angle, opens the body and sweeps the inside of the right foot through, arms out wide"),
 ("lunging stretch", W(app="run", bs=34, ft=38, op=40, arm=60, arms="wide", lean=16, tw=12, finish="settle", lunge=25, n=13),
  "a long lunging last stride, stretching to sweep the inside of the right foot through, sinking low"),
]
PASS_STANDING = [
 ("big exaggerated sweep", W(app="stand", bs=60, ft=70, op=40, arm=80, arms="wide", lean=14, tw=24, finish="hold", n=14),
  "a big exaggerated standing side-foot swing: right leg swings far back with the foot turned out, sweeps the inside of the foot through, body over it, both arms wide"),
 ("arm-up pendulum", W(app="stand", bs=55, ft=62, op=42, arm=80, arms="left_up", lean=10, tw=20, finish="hold", n=14),
  "a standing pendulum swing of the right leg, left arm up high, the inside of the right foot sweeping through, held follow-through"),
 ("step-in sweep", W(app="walk", bs=56, ft=66, op=40, arm=70, arms="wide", lean=16, tw=22, finish="step", n=15),
  "one step in, plants the left foot hard, big side-foot swing of the right, exaggerated follow-through"),
 ("hop follow-through", W(app="stand", bs=58, ft=72, op=38, arm=75, arms="both_up", lean=14, tw=26, finish="hop", n=14),
  "a big standing side-foot strike with the inside of the right foot, hopping forward on the follow-through"),
 ("crouched over", W(app="stand", bs=50, ft=56, op=44, arm=60, arms="wide", lean=26, tw=18, finish="hold", n=13),
  "crouched right over it, a deliberate side-foot sweep with the inside of the right foot, head down, arms wide"),
 ("upright pendulum", W(app="stand", bs=62, ft=64, op=38, arm=40, arms="low", lean=4, tw=16, finish="settle", n=14),
  "upright, a long clean pendulum swing with the inside of the right foot, arms low and calm"),
 ("twisting wide sweep", W(app="stand", bs=55, ft=68, op=46, arm=85, arms="wide", lean=12, tw=36, finish="hold", n=14),
  "a big twisting side-foot sweep across the body, hips and shoulders rotating hard, arms flung wide"),
 ("slow deliberate", W(app="stand", bs=50, ft=58, op=40, arm=55, arms="wide", lean=12, tw=18, finish="settle", speed=1.4, n=15),
  "a slow, deliberate, exaggerated side-foot swing of the right leg, clear wind-up and follow-through"),
 ("lunge sweep", W(app="stand", bs=52, ft=60, op=42, arm=75, arms="wide", lean=18, tw=20, finish="hold", lunge=25, n=14),
  "steps into a deep lunge and sweeps the inside of the right foot through, body low, arms out"),
 ("pointing follow-through", W(app="stand", bs=58, ft=70, op=40, arm=85, arms="both_up", lean=10, tw=22, finish="hold", n=14),
  "a big standing side-foot swing, follow-through held high, both arms raised out for balance"),
]

# ---------------------------------------------------------------- cross / long (right foot, angled approach, Beckham-style shape)
def kick_long(v):
    ya, lb, rl, arm, bs, hi, wrap = v["yaw"], v["lb"], v["roll"], v["arm"], v["bs"], v["hi"], v["wrap"]
    rs = dict(lean=8, r_hip=30, r_knee=15, l_hip=-25, l_knee=70, r_sh=-35, l_sh=35, r_el=85, l_el=85, yaw=-ya)
    app = v.get("app", 2)
    p = [(0, stand(yaw=-ya))] if app == 0 else []
    for i in range(app):
        p.append((2 if p else 0, rs if i % 2 == (app % 2) else add(mirror(rs), yaw=-ya, air=.04)))
    if v.get("skip"): p.append((2, dict(lean=6, air=.06, l_hip=30, l_knee=40, r_hip=-15, r_knee=50, l_sh=-20, r_sh=20, yaw=-ya)))
    p += [(2, dict(lean=4, air=v.get("bound", .09), r_hip=-30, r_knee=65, l_hip=45, l_knee=30, l_sh=30, l_shabd=60, r_sh=-30, r_shabd=30, yaw=-ya * .8)),
          (1, dict(lean=-lb * .5, roll=-rl * .7, l_hip=18, l_knee=28, r_hip=-bs * .8, r_knee=110, l_sh=v.get("asl", 25), l_shabd=arm * .9, l_el=20, r_sh=-25, r_shabd=35, twist=-20, yaw=-ya * .5)),
          (1, dict(lean=-lb * .6, roll=-rl, l_hip=12, l_knee=30, r_hip=-bs, r_knee=125, l_sh=v.get("asl", 30), l_shabd=arm, l_el=15, r_sh=-30, r_shabd=40, twist=-26, yaw=-ya * .3)),
          (1, dict(lean=-lb * .7, roll=-rl, l_hip=8, l_knee=28, r_hip=-8, r_knee=80, l_shabd=arm, l_sh=30, l_el=15, r_shabd=40, twist=-6)),
          (1, dict(lean=-lb * .8, roll=-rl * 1.1, l_hip=5, l_knee=24, r_hip=32, r_knee=22, r_abd=8, l_shabd=arm, l_sh=35, l_el=15, r_shabd=40, twist=14, head=12)),
          (1, dict(lean=-lb, roll=-rl, air=.04 * v.get("lift", 1), l_hip=0, l_knee=20, r_hip=hi * .8, r_knee=10, r_abd=-wrap * .7, l_shabd=arm * 1.05, l_sh=40, r_shabd=35, r_sh=-10, twist=28)),
          (1, dict(lean=-lb * 1.1, roll=-rl * .8, air=.06 * v.get("lift", 1), l_hip=-5, l_knee=25, r_hip=hi, r_knee=14, r_abd=-wrap, l_shabd=arm, l_sh=45, twist=38))]
    land = v.get("land", "right")
    if land == "right":     # lands on the kicking foot
        p += [(2, dict(lean=-2, roll=-rl * .3, air=.03, l_hip=-25, l_knee=60, r_hip=25, r_knee=25, r_abd=-wrap * .5, l_shabd=55, twist=28)),
              (1, dict(lean=4, l_hip=-22, l_knee=60, r_hip=2, r_knee=28, l_shabd=40, twist=20)),
              (2, stand(l_hip=10, l_knee=20, twist=8))]
    elif land == "run":
        p += [(2, dict(lean=4, air=.03, l_hip=-25, l_knee=60, r_hip=20, r_knee=25, twist=20, l_shabd=40)),
              (2, dict(lean=8, r_hip=-25, r_knee=70, l_hip=30, l_knee=15, r_sh=35, l_sh=-35, r_el=85, l_el=85)),
              (2, dict(lean=8, l_hip=-25, l_knee=70, r_hip=30, r_knee=15, r_sh=-35, l_sh=35, r_el=85, l_el=85, air=.04))]
    elif land == "fall":    # falls away, sits on the grass
        p += [(2, dict(lean=-25, roll=-rl * 1.2, l_hip=30, l_knee=70, r_hip=60, r_knee=40, l_shabd=60, free=1)),
              (2, dict(lean=-50, l_hip=80, l_knee=60, r_hip=70, r_knee=30, l_sh=-30, l_shabd=40, r_sh=-30, free=1))]
    else:                   # stays planted, holds the follow-through
        p += [(3, dict(lean=-lb * .6, roll=-rl * .5, l_hip=-5, l_knee=25, r_hip=hi * .75, r_knee=18, r_abd=-wrap * .8, l_shabd=arm * .9, l_sh=35, twist=34)),
              (2, stand(l_hip=5, l_knee=15, r_hip=15, r_knee=20, twist=10))]
    return seq(p, 15)

CROSS = [
 ("dead-ball whip", W(app=0, yaw=30, lb=14, roll=16, arm=110, bs=58, hi=92, wrap=36, land="right"),
  "from a standstill, two angled steps, a long last stride, leans back and away with the left arm flung high and wide, full backswing of the right leg, whips across his body, lands on the right foot"),
 ("whipped at pace", W(app=2, yaw=24, lb=12, roll=14, arm=100, bs=55, hi=88, wrap=32, land="run"),
  "running at pace, whips the right leg across his body in one fluid swing, left arm out wide, and runs on"),
 ("early low drive", W(app=2, yaw=18, lb=4, roll=8, arm=80, bs=50, hi=60, wrap=18, land="right", lift=.4),
  "an early low driven swing of the right leg, body over it, short sharp follow-through across the body"),
 ("high floated", W(app=2, yaw=26, lb=20, roll=18, arm=115, bs=60, hi=100, wrap=28, land="right", asl=55),
  "leans right back, left arm thrown up high, scoops the right leg up and through high and across, floating it"),
 ("big curling approach", W(app=3, yaw=40, lb=14, roll=20, arm=110, bs=60, hi=95, wrap=40, land="right", bound=.11),
  "a wide curved approach from far round, long bounding last stride, body wrapped round, the right leg whips across hard"),
 ("short snap", W(app=1, yaw=22, lb=8, roll=10, arm=90, bs=38, hi=75, wrap=30, land="plant"),
  "a short backlift, a snapping whip of the right leg across the body, holds the follow-through"),
 ("skip-step hanging", W(app=1, yaw=26, lb=16, roll=16, arm=105, bs=56, hi=95, wrap=30, land="right", skip=1),
  "a little skip step to adjust, then leans back, left arm wide, and lifts the right leg high across the body"),
 ("byline cut-back swing", W(app=2, yaw=60, lb=6, roll=10, arm=85, bs=48, hi=70, wrap=26, land="plant"),
  "running along the line, turns his body and swings the right leg across, side-on to us, arm out"),
 ("driven with skip", W(app=2, yaw=20, lb=10, roll=12, arm=95, bs=55, hi=82, wrap=24, land="run", skip=1),
  "a stutter skip, then a powerful driven whip of the right leg, follows through and keeps running"),
 ("stretching fall-away", W(app=2, yaw=30, lb=22, roll=24, arm=120, bs=58, hi=90, wrap=34, land="fall"),
  "stretching, leaning way back and falling away as the right leg whips across, ends sitting on the grass"),
]
LONG = [
 ("driven diagonal", W(app=2, yaw=24, lb=10, roll=12, arm=100, bs=58, hi=78, wrap=6, land="right"),
  "a long raking swing: angled approach, plants the left foot, leans back, left arm wide, strikes through with the laces and follows through straight, landing on the right foot"),
 ("lofted high", W(app=2, yaw=20, lb=20, roll=10, arm=110, bs=60, hi=100, wrap=4, land="right", asl=50),
  "leans well back and swings the right leg up and through very high, lofting it, left arm raised"),
 ("chipped stab", W(app=1, yaw=14, lb=16, roll=6, arm=80, bs=42, hi=55, wrap=0, land="plant"),
  "a short stabbing chip with the right foot, leaning back, short follow-through"),
 ("dead-ball long", W(app=0, yaw=20, lb=14, roll=10, arm=105, bs=62, hi=92, wrap=8, land="right"),
  "a long kick from a standstill: steps up, big backswing of the right leg, leans back, follows through high"),
 ("switch at pace", W(app=3, yaw=26, lb=12, roll=14, arm=100, bs=56, hi=88, wrap=10, land="run"),
  "running at pace, opens up and sweeps the right leg through in a long switching swing, keeps running"),
 ("drilled low", W(app=2, yaw=16, lb=2, roll=6, arm=85, bs=55, hi=58, wrap=4, land="plant", lift=.3),
  "a low drilled long strike with the right foot, knee over it, body forward, punchy follow-through"),
 ("long-legged swing", W(app=2, yaw=22, lb=12, roll=8, arm=95, bs=64, hi=98, wrap=2, land="right", bound=.12),
  "a long loose leg swing, very long last bound, right leg swinging through in a huge arc"),
 ("side-on lofted", W(app=2, yaw=45, lb=18, roll=16, arm=115, bs=58, hi=95, wrap=8, land="right", asl=60),
  "side-on, left arm high in the air, leans back and lofts it with a big right-leg swing"),
 ("short-run punt", W(app=1, yaw=10, lb=14, roll=6, arm=90, bs=60, hi=100, wrap=0, land="right", lift=1.5),
  "a short run and a big booming straight swing of the right leg, hopping off the ground with the follow-through"),
 ("measured long", W(app=2, yaw=22, lb=10, roll=10, arm=95, bs=52, hi=80, wrap=6, land="plant"),
  "a calm measured long swing of the right leg, balanced, holds the follow-through towards the target"),
]

# ---------------------------------------------------------------- goalkeeper
RK = REST["K"]
def gk_high(v):
    two, h, side, up = v["two"], v["h"], v.get("side", 0), v.get("up", 175)
    sa = dict(r_shabd=8 + side * 25, l_shabd=8 - side * 25)
    p = [(0, RK)]
    app = v.get("app", "step")
    if app == "run": p += [(2, dict(lean=12, r_hip=30, r_knee=20, l_hip=-25, l_knee=60, r_sh=-30, l_sh=30, r_el=80, l_el=80)),
                           (2, dict(lean=12, l_hip=30, l_knee=20, r_hip=-25, r_knee=60, l_sh=-30, r_sh=30, r_el=80, l_el=80, air=.03))]
    if app == "back": p += [(2, dict(lean=-4, r_hip=-15, r_knee=30, l_hip=15, l_knee=35, r_sh=20, l_sh=20, r_el=60, l_el=60)),
                            (2, dict(lean=-6, l_hip=-15, l_knee=30, r_hip=15, r_knee=35, r_sh=20, l_sh=20, r_el=60, l_el=60))]
    if app == "step": p += [(2, dict(lean=10, r_hip=22, r_knee=30, l_hip=-8, l_knee=35, r_sh=-15, l_sh=-15, r_el=25, l_el=25))]
    p += [(2, dict(lean=14, r_hip=30, r_knee=55, l_hip=10, l_knee=45, r_sh=-40, l_sh=-40, r_el=15, l_el=15) if not two else
              dict(lean=22, r_hip=45, r_knee=85, l_hip=45, l_knee=85, r_sh=-45, l_sh=-45, r_el=15, l_el=15))]
    top = (dict(r_hip=5, r_knee=22, l_hip=88, l_knee=105) if not two else dict(r_hip=45, r_knee=80, l_hip=45, l_knee=80))
    p += [(1, dict(top, lean=4, air=h * .45, r_sh=110, l_sh=110, r_el=20, l_el=20, head=-15)),
          (2, dict(top, lean=v.get("lb", 0), air=h, r_sh=up, l_sh=up, r_el=6, l_el=6, head=-30, roll=side * 10, **sa)),
          (1, dict(top, lean=v.get("lb", 0), air=h * .9, r_sh=up - 8, l_sh=up - 8, r_el=30, l_el=30, head=-25, roll=side * 8, **sa)),
          (2, dict(lean=6, air=h * .4, r_hip=10, r_knee=20, l_hip=50, l_knee=60, r_sh=70, l_sh=70, r_el=105, l_el=105, head=-5))]
    end = v.get("end", "crouch")
    if end == "crouch": p += [(2, dict(lean=22, r_hip=48, r_knee=70, l_hip=42, l_knee=68, r_sh=30, l_sh=30, r_el=135, l_el=135)),
                              (2, dict(lean=8, r_hip=12, r_knee=18, l_hip=12, l_knee=18, r_sh=30, l_sh=30, r_el=130, l_el=130))]
    if end == "knee": p += [(2, dict(lean=18, r_hip=60, r_knee=90, l_hip=-10, l_knee=110, r_sh=30, l_sh=30, r_el=135, l_el=135, free=1)),
                            (2, dict(lean=14, r_hip=70, r_knee=95, l_hip=-15, l_knee=115, r_sh=25, l_sh=25, r_el=140, l_el=140, free=1))]
    if end == "back": p += [(2, dict(lean=-20, r_hip=40, r_knee=60, l_hip=40, l_knee=60, r_sh=30, l_sh=30, r_el=135, l_el=135, free=1)),
                            (2, dict(lean=-70, pitch=-10, r_hip=70, r_knee=60, l_hip=70, l_knee=60, r_sh=20, l_sh=20, r_el=140, l_el=140, free=1))]
    if end == "stand": p += [(3, dict(lean=4, r_sh=30, l_sh=30, r_el=130, l_el=130))]
    out = seq(p, 15)
    return [mirror(q) for q in out] if v.get("mir") else out

GK_HIGH = [
 ("step and knee up", W(two=0, h=.3, app="step"), "goalkeeper high catch: steps in, takes off from one foot and drives the other knee up high, both arms straight up overhead, gloves together, pulls it into his chest, lands and crouches"),
 ("two-foot vertical", W(two=1, h=.28, app="none"), "goalkeeper high catch off two feet: dips, springs straight up, arms at full stretch overhead, brings his gloves down to his chest, lands softly"),
 ("back-pedal and leap", W(two=0, h=.32, app="back", lb=-8), "goalkeeper back-pedals two steps, leaps backwards off one foot with the knee up, catches at full stretch overhead"),
 ("attacking run and leap", W(two=0, h=.36, app="run", lb=6, mir=1), "goalkeeper charges off his line, leaps high off one foot through a crowd, knee up, arms stretched up, clutches it"),
 ("stretch to his right", W(two=0, h=.3, side=1, app="step"), "goalkeeper leaps and stretches up and to the side, arms reaching high, gloves clasping at the top"),
 ("stretch to his left", W(two=1, h=.26, side=-1, app="step", mir=1), "goalkeeper springs off both feet and stretches high to the other side, arms reaching up, gloves together"),
 ("catch and land on a knee", W(two=0, h=.3, app="step", end="knee", mir=1), "goalkeeper high catch, knee up, then lands and drops onto one knee, clutching it to his chest"),
 ("catch and fall back", W(two=1, h=.3, app="back", end="back", lb=-10), "goalkeeper leaps backwards for a high catch, clutches it, and lands falling back onto the grass"),
 ("low leap chest-high", W(two=0, h=.16, app="step", up=140), "goalkeeper small leap, catching at head height with arms forward and up, cradles it into his chest"),
 ("big upright pluck", W(two=1, h=.34, app="none", up=180, end="stand"), "goalkeeper jumps straight up tall and plucks it out of the air at full stretch, lands standing tall, gloves to chest"),
]

def gk_set(v):
    w, dl, arms, hops = v["wide"], v["low"], v["arms"], v.get("hops", 1)
    ad = {"open": dict(r_sh=35, l_sh=35, r_shabd=38, l_shabd=38, r_el=40, l_el=40),
          "high": dict(r_sh=70, l_sh=70, r_shabd=30, l_shabd=30, r_el=60, l_el=60),
          "low": dict(r_sh=10, l_sh=10, r_shabd=30, l_shabd=30, r_el=20, l_el=20),
          "forward": dict(r_sh=55, l_sh=55, r_shabd=15, l_shabd=15, r_el=50, l_el=50)}[arms]
    sp = dict(r_abd=w, l_abd=w)
    p = [(0, RK)]
    st = v.get("move")
    if st == "shuffle": p += [(2, dict(RK, side=.08, r_abd=15)), (2, dict(RK, side=.12, l_abd=5)), (2, dict(RK, side=.16, r_abd=12))]
    if st == "step": p += [(2, dict(RK, l_hip=50, l_knee=60, r_hip=20, r_knee=50, lean=20)), (2, dict(RK, fwd=.25))]
    if st == "back": p += [(2, dict(RK, l_hip=10, r_hip=-10, r_knee=50, lean=10)), (2, dict(RK, fwd=-.25))]
    f = .25 if st == "step" else -.25 if st == "back" else 0
    sd = .16 if st == "shuffle" else 0
    for i in range(hops):
        p += [(2, dict(RK, air=v.get("h", .04), r_knee=40, l_knee=40, r_hip=25, l_hip=25, fwd=f, side=sd)),
              (2, {**RK, **ad, **sp, **dict(r_knee=60 + dl, l_knee=60 + dl, r_hip=40 + dl * .6, l_hip=40 + dl * .6, lean=v.get("lean", 18), fwd=f, side=sd)})]
    p += [(2, {**RK, **ad, **sp, **dict( r_knee=64 + dl, l_knee=64 + dl, r_hip=42 + dl * .6, l_hip=42 + dl * .6, lean=v.get("lean", 18) + 2, fwd=f, side=sd)})]
    return seq(p, v.get("n", 10))

GK_SET = [
 ("split-step wide", W(wide=12, low=10, arms="open", h=.05), "goalkeeper setting himself: a small hop, lands wide and low, knees bent, gloves open at his sides, ready to spring"),
 ("low crouch", W(wide=8, low=25, arms="low", lean=26), "goalkeeper sinks into a very low crouch, gloves low by his knees, weight on his toes"),
 ("arms high", W(wide=8, low=5, arms="high", lean=10), "goalkeeper sets with his gloves held up high in front of his face, upright, alert"),
 ("double bounce", W(wide=10, low=10, arms="open", hops=2, h=.04, n=12), "goalkeeper bounces twice on his toes and settles into a wide ready stance"),
 ("step forward and set", W(wide=10, low=12, arms="forward", move="step", n=12), "goalkeeper steps forward off his line and sets himself, gloves out in front"),
 ("side shuffle and set", W(wide=8, low=12, arms="open", move="shuffle", n=12), "goalkeeper shuffles sideways across his goal and sets low and wide"),
 ("step back and set", W(wide=8, low=8, arms="open", move="back", n=12), "goalkeeper steps back towards his line and sets, knees bent, gloves open"),
 ("narrow forward lean", W(wide=2, low=15, arms="forward", lean=30), "goalkeeper sets narrow with a strong forward lean, gloves out in front, pouncing"),
 ("big wide star", W(wide=22, low=8, arms="open", lean=14, h=.06), "goalkeeper hops into a very wide stance, arms spread wide, making himself big"),
 ("relaxed set", W(wide=6, low=0, arms="low", lean=10, h=.02), "goalkeeper a relaxed small set, light on his feet, gloves loose at his sides"),
]

def gk_dive(v):
    """sideways dive to his right (mirrored for the other side); always ends lying on the grass"""
    L, h, arms = v["roll"], v["h"], v.get("arms", "full")
    pre = dict(lean=10, r_hip=20, r_knee=60, l_hip=40, l_knee=60, side=.08, r_sh=40, l_sh=40, r_el=30, l_el=30)
    if v.get("low"): pre = add(pre, r_knee=80, l_knee=80, r_hip=45, l_hip=50, lean=20)
    p = [(0, RK)]
    if v.get("step"): p += [(2, dict(RK, side=.15, r_abd=15))]
    p += [(2, pre)]
    reach = {"full": dict(r_sh=165, l_sh=150, r_shabd=35, l_shabd=15, r_el=10, l_el=15),
             "low": dict(r_sh=100, l_sh=95, r_shabd=60, l_shabd=30, r_el=10, l_el=15),
             "chest": dict(r_sh=80, l_sh=80, r_el=90, l_el=90, r_shabd=30, l_shabd=10)}[arms]
    p += [(2, dict(reach, roll=L * .6, air=h, free=1, r_hip=10, r_knee=20, l_hip=20, l_knee=40)),
          (2, dict(reach, roll=L, air=h * .8 if h > .05 else 0, free=1, r_hip=15, r_knee=20, l_hip=25, l_knee=35)),
          (2, dict(roll=88, air=0, free=1, r_hip=30, r_knee=40, l_hip=40, l_knee=60, r_sh=70, l_sh=70, r_el=115, l_el=115))]
    end = v.get("end", "side")
    if end == "side": p += [(3, dict(roll=90, free=1, r_hip=55, r_knee=85, l_hip=50, l_knee=80, r_sh=40, l_sh=40, r_el=135, l_el=135, lean=25)),
                            (3, dict(roll=90, free=1, r_hip=60, r_knee=95, l_hip=55, l_knee=90, r_sh=35, l_sh=35, r_el=140, l_el=140, lean=30))]
    if end == "front": p += [(3, dict(roll=90, pitch=30, free=1, r_hip=20, r_knee=40, l_hip=20, l_knee=40, r_sh=60, l_sh=60, r_el=130, l_el=130)),
                             (3, dict(roll=90, pitch=55, free=1, r_hip=15, r_knee=30, l_hip=15, l_knee=35, r_sh=55, l_sh=55, r_el=140, l_el=140))]
    if end == "stretched": p += [(3, dict(roll=90, free=1, r_hip=15, r_knee=20, l_hip=20, l_knee=30, r_sh=150, l_sh=140, r_el=40, l_el=50)),
                                 (3, dict(roll=90, free=1, r_hip=18, r_knee=25, l_hip=22, l_knee=35, r_sh=120, l_sh=110, r_el=70, l_el=80))]
    out = seq(p, 14)
    return [mirror(q) for q in out] if v.get("mir") else out

GK_DIVE = [
 ("full-stretch flying", W(roll=75, h=.3), "goalkeeper diving catch: pushes off sideways, flies horizontally at full stretch, clasps it, lands on his side and curls up on the grass clutching it"),
 ("low dive", W(roll=80, h=.06, arms="low", low=1, mir=1), "goalkeeper low diving catch along the grass, gloves reaching low, gathers it and lies curled on his side"),
 ("mid-height dive", W(roll=70, h=.18), "goalkeeper diving catch at waist height, gloves together, lands on his side hugging it on the grass"),
 ("collapsing dive", W(roll=85, h=.02, arms="chest", low=1), "goalkeeper collapses sideways onto it, smothering it into his chest, lying curled on the grass"),
 ("step and fly", W(roll=75, h=.34, step=1, mir=1), "goalkeeper side-steps then launches into a big flying dive, clasps it at full stretch, lands and stays down on his side"),
 ("dive and roll onto front", W(roll=72, h=.22, end="front"), "goalkeeper dives, catches, and rolls over onto his front, lying on top of it on the grass"),
 ("stretched landing", W(roll=78, h=.26, end="stretched", mir=1), "goalkeeper flying dive, lands still stretched out with the gloves clamped on it, lying on the grass"),
 ("low scoop", W(roll=82, h=.04, arms="low", low=1, end="front"), "goalkeeper drops low and scoops it up, ending face down on the grass on top of it"),
 ("high arching", W(roll=65, h=.38, mir=1), "goalkeeper spectacular high arching dive, lands on his side and stays down clutching it"),
 ("quick reflex", W(roll=80, h=.12, arms="chest"), "goalkeeper quick reflex dive, snatches it into his chest and lies on his side on the grass"),
]

def gk_tip(v):
    h, back, arm = v["h"], v["back"], v.get("arm", "one")
    p = [(0, RK)]
    for i in range(v.get("steps", 1)):
        p += [(2, dict(lean=-4, r_hip=-10, r_knee=30, l_hip=20, l_knee=35, r_sh=20, l_sh=20, r_el=40, l_el=40, fwd=-.15 * (i + 1))),]
    f = -.15 * v.get("steps", 1)
    p += [(2, dict(lean=-6, r_hip=10, r_knee=50, l_hip=30, l_knee=60, r_sh=-20, l_sh=10, fwd=f))]
    a = dict(r_sh=180 + back * .3, r_el=8, l_sh=60, l_el=50) if arm == "one" else dict(r_sh=178 + back * .3, l_sh=172 + back * .3, r_el=8, l_el=8)
    if arm == "palm": a = dict(r_sh=165, r_el=30, l_sh=40, l_el=60, r_shabd=20)
    p += [(2, dict(a, lean=-back * .7, air=h * .8, r_hip=5, r_knee=15, l_hip=60, l_knee=80, head=-30, fwd=f)),
          (1, dict(a, lean=-back, air=h, r_hip=0, r_knee=15, l_hip=60, l_knee=85, head=-35, fwd=f, r_sh=a["r_sh"] + 12))]
    end = v.get("end", "land")
    if end == "land": p += [(2, dict(lean=-back * .6, air=h * .4, r_hip=10, r_knee=30, l_hip=40, l_knee=60, r_sh=140, r_el=30, l_sh=50, head=-20, fwd=f)),
                            (2, dict(lean=-6, r_hip=-15, r_knee=40, l_hip=25, l_knee=50, r_sh=40, l_sh=30, fwd=f)), (2, add(RK, fwd=f))]
    if end == "fall": p += [(2, dict(lean=-40, air=h * .3, r_hip=30, r_knee=40, l_hip=60, l_knee=70, r_sh=120, l_sh=60, free=1, fwd=f)),
                            (3, dict(lean=-80, r_hip=60, r_knee=50, l_hip=70, l_knee=70, r_sh=150, l_sh=90, r_el=30, free=1, fwd=f))]
    out = seq(p, 13)
    return [mirror(q) for q in out] if v.get("mir") else out

GK_TIP = [
 ("one-hand tip, land", W(h=.26, back=24), "goalkeeper tipping it over the bar: back-pedals, leaps backwards off one foot with the knee up, flicks upwards with the fingertips of one glove, lands and steadies himself"),
 ("two-hand push", W(h=.24, back=20, arm="two", mir=1), "goalkeeper leaps backwards and pushes it up and over with both palms, lands"),
 ("falling backwards", W(h=.3, back=34, end="fall"), "goalkeeper back-pedals, leaps and arches backwards to tip it over with one hand, falling onto his back on the grass"),
 ("long back-pedal", W(h=.26, back=24, steps=3, mir=1), "goalkeeper back-pedals three quick steps then springs backwards and tips it over"),
 ("palm flick", W(h=.2, back=14, arm="palm"), "goalkeeper a quick upward palm flick over the bar, short leap, lands"),
 ("big arching leap", W(h=.38, back=40, end="fall", mir=1), "goalkeeper a huge arching backwards leap, fingertips flicking it over, crashes down on his back"),
 ("standing tip", W(h=.12, back=10, steps=0), "goalkeeper barely leaves the ground, reaches straight up and fingertips it over"),
 ("two-hand fall", W(h=.28, back=32, arm="two", end="fall"), "goalkeeper leaps back, both hands pushing it over, falls backwards onto the grass"),
 ("quick reaction", W(h=.22, back=18, steps=0, mir=1), "goalkeeper a sharp reaction leap backwards, one-handed tip over, lands balanced"),
 ("stretching sideways tip", W(h=.3, back=22, steps=2, arm="one"), "goalkeeper back-pedals, stretches up and back with one arm to flick it over, twisting in the air, lands"),
]

# ---------------------------------------------------------------- actions
# action: (who, archetypes, fn(variant) -> poses, loop, dt, canvas)
def _gait(v): return gait(v)
def _drib(t): return lambda v: gait(v, TOUCH[t])
def _skill(n): return lambda v: skill_take(v, n)
def AS(lst): return [(nm, v, w) for nm, v, w in lst]
ACTIONS = {
 "run": ("P", AS(RUN), _gait, True, .065),
 "sprint": ("P", [(nm, add(v, n=12), w) for nm, v, w in SPRINT], _gait, True, .055),
 "jog": ("P", AS(JOG), _gait, True, .085),
 "burst": ("P", AS(BURST), burst, False, .065),
 "backpedal": ("P", AS(BACK), _gait, True, .085),
 "dribble": ("P", [(nm, dict(v, _t=t), w) for nm, v, t, w in DRIBBLE], None, True, .08),
 "dribble_speed": ("P", [(nm, dict(v, _t=t), w) for nm, v, t, w in DRIBBLE_SPEED], None, True, .065),
 "skill_stepover": ("P", AS(STEPOVER), _skill(15), False, .075),
 "skill_feint": ("P", AS(FEINT), _skill(14), False, .075),
 "skill_flipflap": ("P", AS(FLIP), _skill(14), False, .07),
 "skill_dragback": ("P", AS(DRAG), _skill(15), False, .075),
 "skill_cut": ("P", AS(CUT), _skill(15), False, .075),
 "pass": ("P", AS(PASS), side_foot, False, .07),
 "pass_standing": ("P", AS(PASS_STANDING), side_foot, False, .075),
 "cross": ("P", AS(CROSS), kick_long, False, .07),
 "long_pass": ("P", AS(LONG), kick_long, False, .07),
 "gk_high": ("K", AS(GK_HIGH), gk_high, False, .075),
 "gk_set": ("K", AS(GK_SET), gk_set, False, .07),
 "gk_dive_catch": ("K", AS(GK_DIVE), gk_dive, False, .075),
 "gk_tip_over": ("K", AS(GK_TIP), gk_tip, False, .08),
}

def take_poses(action, i):
    who, arch, fn, loop, dt = ACTIONS[action]
    name, v, words = arch[i]
    if fn is None: fn = lambda q: gait({k: x for k, x in q.items() if k != "_t"}, TOUCH[q["_t"]])
    return fn(v), name, words

# ---------------------------------------------------------------- keypoints, placement
def to_kps(rest, rest_pose, frames, direction):
    R = {p["label"]: p for p in rest}
    J0 = world(rest_pose)
    P0 = {k: project(v, direction) for k, v in J0.items()}
    def mid(Dd, a): return ((Dd["LEFT " + a][0] + Dd["RIGHT " + a][0]) / 2, (Dd["LEFT " + a][1] + Dd["RIGHT " + a][1]) / 2)
    hpx = (R["LEFT LEG"]["y"] + R["RIGHT LEG"]["y"] - R["LEFT HIP"]["y"] - R["RIGHT HIP"]["y"]) / 2
    s = hpx / (mid(P0, "LEG")[1] - mid(P0, "HIP")[1])
    swap = False
    if direction in ("east", "west"):
        # the near leg is the one whose drawn boot is lower on screen; match it to the model's near leg
        near_draw = R["LEFT LEG"]["y"] - R["RIGHT LEG"]["y"]
        near_mod = cam_depth(J0["LEFT LEG"], direction) - cam_depth(J0["RIGHT LEG"], direction)
        swap = near_draw * near_mod < 0
    sw = (lambda l: l.replace("LEFT", "#").replace("RIGHT", "LEFT").replace("#", "RIGHT")) if swap else (lambda l: l)
    first = []
    for k in rest:
        nk = dict(k); lab = sw(k["label"])
        nk["z_index"] = int(round(cam_depth(J0[lab], direction) * 20)) if lab in J0 else int(round(k.get("z_index", 0)))
        first.append(nk)
    out = []
    for p in frames:
        J1 = world(p); fr = []
        for k in rest:
            lab = sw(k["label"]); nk = dict(k)
            if lab in J1:
                a, b = P0[lab], project(J1[lab], direction)
                nk["x"] = k["x"] + (b[0] - a[0]) * s; nk["y"] = k["y"] + (b[1] - a[1]) * s
                nk["z_index"] = int(round(cam_depth(J1[lab], direction) * 20))
            else: nk["z_index"] = int(round(k.get("z_index", 0)))
            fr.append(nk)
        out.append(fr)
    return first, out, swap

def extent(frames, canvas):
    """bbox (fractions) of the figure incl. head/boot/glove allowance (PixelLab draws limbs a little past the joints)"""
    x0 = y0 = 9; x1 = y1 = -9
    for fr in frames:
        for k in fr:
            lb = k["label"]
            ex = (9 if "ARM" in lb or "LEG" in lb else 10) / canvas
            top = (15 if lb in ("NOSE", "LEFT EYE", "RIGHT EYE", "LEFT EAR", "RIGHT EAR") else 11 if "ARM" in lb else 6) / canvas
            bot = (9 if "LEG" in lb or "ARM" in lb else 7) / canvas
            x0 = min(x0, k["x"] - ex); x1 = max(x1, k["x"] + ex); y0 = min(y0, k["y"] - top); y1 = max(y1, k["y"] + bot)
    return x0, y0, x1, y1

KC3 = os.path.join(OUT, "_kps")
def start_img(who, canvas, x, up):
    im = key_pose(START[who][0], canvas, x)
    if not up: return im
    cv = Image.new("RGBA", im.size, (0, 0, 0, 0)); cv.paste(im, (0, -up), im); return cv

def rest3(who, canvas, x, up):
    if not up: return rest_kps(who, canvas, x)
    os.makedirs(KC3, exist_ok=True)
    f = os.path.join(KC3, f"{who}_{canvas}_{x}_{up}.json")
    if os.path.exists(f): return json.load(open(f))
    k = pl.estimate_skeleton(start_img(who, canvas, x, up))["keypoints"]
    json.dump(k, open(f, "w")); return k

def place(who, frames):
    """pick canvas, x and how far the start figure is raised (up, px) so every frame fits; if a jump is too tall even
    for 160 px, lower it a little. Returns (canvas, x, up, rest, first, kps, frames)"""
    d = START[who][1]
    best = None
    for shrink in range(5):
        for canvas in (128, 160):
            for up in (0, 12, 24):
                x = .5
                for _ in range(3):
                    rest = rest3(who, canvas, x, up)
                    first, kps, _ = to_kps(rest, REST[who], frames, d)
                    x0, y0, x1, y1 = extent(kps, canvas)
                    over = max(0, -x0) + max(0, x1 - 1) + max(0, -y0) + max(0, y1 - 1)
                    if best is None or over < best[0]: best = (over, canvas, x, up, rest, first, kps, frames)
                    if over == 0: return canvas, x, up, rest, first, kps, frames
                    nx = min(.75, max(.25, round((x - (x0 + x1) / 2 + .5) * 20) / 20))
                    if nx == x or (x1 - x0) > 1: break
                    x = nx
                if y0 < 0 and up: break          # raising it more only makes the top worse
        frames = [dict(p, air=p.get("air", 0) * .82) for p in frames]
    return best[1:]

# ---------------------------------------------------------------- PixelLab
def clean(im, keeper):
    if not keeper:
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                r, g, b, a = px[x, y]
                if a and g > r + 25 and g > b + 15: px[x, y] = (0, 0, 0, 0)
    return pl.lone(im, max_px=25)

def touches_edge(im):
    a = im.getchannel("A"); W_, H_ = im.size
    return any(a.getpixel((x, 0)) > 100 or a.getpixel((x, H_ - 1)) > 100 for x in range(W_)) or \
           any(a.getpixel((0, y)) > 100 or a.getpixel((W_ - 1, y)) > 100 for y in range(H_))

def one(action, i, dry=False):
    who, arch, fn, loop, dt = ACTIONS[action]
    d = os.path.join(OUT, action, "%02d" % i)
    if os.path.exists(os.path.join(d, "meta.json")) and not dry: return action, i, "kept"
    frames, name, words = take_poses(action, i)
    canvas, x, up, rest, first, kps, frames = place(who, frames)
    if dry: return kps, frames, canvas, x
    for w in NOWORDS: assert w not in (" " + words.lower()), (action, i, w)
    st = start_img(who, canvas, x, up)
    seed = 3300 + i * 17 + int(os.environ.get("PF_SEED_OFF", "0"))
    for attempt in range(2):
        ims, _ = pl.pose_frames(st, first, kps[:15], DESC[who], words[:900], START[who][1], seed=seed + attempt * 101,
                                tag=f"c1r3_{action}_{i:02d}")
        ims = [clean(im, who == "K") for im in ims][:len(kps)]
        edge = sum(touches_edge(im) for im in ims)
        if not edge: break
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
    json.dump({"action": action, "who": who, "loop": loop, "frames": len(ims), "dt": dt, "name": name, "prompt": words,
               "seed": seed, "canvas": canvas, "x": x, "up": up, "edge_frames": edge, "attempts": attempt + 1},
              open(os.path.join(d, "meta.json"), "w"), indent=1)
    return action, i, len(ims), canvas, x, up, "edge=%d" % edge

if __name__ == "__main__":
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(ACTIONS)
    only = next(([int(x) for x in a[7:].split(",")] for a in sys.argv if a.startswith("--only=")), None)
    idx = only if only is not None else list(range(10))
    jobs = [(a, i) for i in idx for a in acts]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "12"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
