"""v0.11 round 5: character-1 casting after the owner's round 4 notes.
 - gk_punch rebuilt: both arms come out straight in front of him first, then he leaps off the LEFT foot and drives his
   dominant RIGHT knee up to protect himself while the fists punch through (round 4 had the left knee up)
 - gk_one_hand_dive (new): dramatic full-flight dives where only one hand reaches (near right hand or the top left
   hand), the other arm tucked or trailing; 27 frames like the round 4 diving catch, ending on the grass
 - gk_one_hand_save (new): short, sharp one-hand reflex stops (15 frames): spring, one arm shoots out, down on the grass
 - gk_getup redone: round 4 started each take from a lying drawing and the art broke down. Now every take is generated
   BACKWARDS from the clean standing keeper (set stance -> knees -> hands and knees -> lying where a dive leaves him) and
   the frames are reversed afterwards, so the drawing is anchored on the good standing art and plays as getting up.
Generation, placement, seeds and checks are round 4's (c1_motion4.one); only the poses and the output folder differ.
  python Tools/pixellab/c1_motion5.py [action ...] [--only=0,1] [--seeds=0,1]
Output: ArtWork/c1_round5/<action>/<NN>_s<k>/f00.png... + meta.json"""
import os, sys, json, shutil, concurrent.futures as cf
sys.path.insert(0, os.path.dirname(__file__))
import c1_motion4 as m4
from c1_motion3 import seq, add, W, RK, ROOT

OUT = os.path.join(ROOT, "ArtWork", "c1_round5")
SETK = RK

# ---------------------------------------------------------------- punch: arms out in front, then the right knee up
def gk_punch(v):
    fists, h, app, end = v.get("fists", "two"), v["h"], v.get("app", "step"), v.get("end", "crouch")
    ang = v.get("ang", 125)              # 90 = straight out in front, 180 = straight up
    f = 0; p = [(0, SETK)]
    if app == "step": f = .1; p += [(2, dict(lean=10, r_hip=26, r_knee=28, l_hip=-8, l_knee=34, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=f))]
    if app == "run":
        f = .14; p += [(2, dict(lean=12, r_hip=32, r_knee=20, l_hip=-25, l_knee=60, l_sh=30, r_sh=-30, r_el=80, l_el=80, fwd=f))]
        f = .28; p += [(2, dict(lean=12, l_hip=32, l_knee=20, r_hip=-25, r_knee=60, r_sh=30, l_sh=-30, r_el=80, l_el=80, air=.03, fwd=f))]
    if app == "back": f = -.12; p += [(2, dict(lean=-4, r_hip=-15, r_knee=30, l_hip=15, l_knee=35, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=f))]
    # 1) both arms come out straight in front of him at chest height, fists closed
    arms_out = dict(r_sh=92, l_sh=92, r_el=12, l_el=12, r_shabd=6, l_shabd=6)
    p += [(2, dict(arms_out, lean=12, r_hip=20, r_knee=30, l_hip=10, l_knee=32, fwd=f + .04))]
    # 2) left foot plants, hips drop, arms stay out in front (elbows give a little to load the punch)
    p += [(2, dict(lean=18, l_hip=42, l_knee=62, r_hip=-6, r_knee=48, r_sh=88, l_sh=88, r_el=45, l_el=45, r_shabd=8, l_shabd=8, fwd=f + .06))]
    # 3) take-off off the left foot, the RIGHT knee drives up high in front of his body, fists punch through
    if fists == "two": hit = dict(r_sh=ang, l_sh=ang, r_el=3, l_el=3, r_shabd=6, l_shabd=6)
    elif fists == "right": hit = dict(r_sh=ang, r_el=3, r_shabd=8, l_sh=80, l_el=80, l_shabd=10)
    else: hit = dict(l_sh=ang, l_el=3, l_shabd=-12, r_sh=80, r_el=80, r_shabd=10, twist=-18)
    knee = dict(l_hip=4, l_knee=16, r_hip=98, r_knee=105)
    p += [(1, dict(knee, lean=8, air=h * .5, r_sh=100, l_sh=100, r_el=30, l_el=30, head=-8, fwd=f + .08)),
          (2, dict(knee, **hit, lean=4, air=h, head=-15, fwd=f + .1)),
          (1, dict(knee, **hit, lean=4, air=h * .92, head=-12, fwd=f + .11)),
          (2, dict(lean=8, air=h * .4, l_hip=12, l_knee=25, r_hip=55, r_knee=70, r_sh=60, l_sh=60, r_el=100, l_el=100, fwd=f + .12))]
    f += .12
    if end == "crouch": p += [(2, dict(lean=24, r_hip=50, r_knee=75, l_hip=40, l_knee=68, r_sh=40, l_sh=40, r_el=110, l_el=110, fwd=f)),
                              (2, dict(lean=12, r_hip=16, r_knee=22, l_hip=14, l_knee=20, r_sh=35, l_sh=35, r_el=110, l_el=110, fwd=f))]
    if end == "knee": p += [(2, dict(lean=18, r_hip=60, r_knee=90, l_hip=-10, l_knee=110, r_sh=30, l_sh=30, r_el=120, l_el=120, free=1, fwd=f)),
                            (2, dict(lean=12, r_hip=70, r_knee=95, l_hip=-15, l_knee=115, r_sh=25, l_sh=25, r_el=125, l_el=125, free=1, fwd=f))]
    if end == "step": p += [(2, dict(lean=10, l_hip=20, l_knee=20, r_hip=-10, r_knee=25, r_sh=30, l_sh=30, r_el=110, l_el=110, fwd=f + .1)),
                            (2, dict(lean=8, r_hip=20, r_knee=20, l_hip=-10, l_knee=25, r_sh=28, l_sh=28, r_el=112, l_el=112, fwd=f + .2))]
    if end == "back": p += [(2, dict(lean=-25, r_hip=40, r_knee=60, l_hip=40, l_knee=60, r_sh=30, l_sh=30, r_el=120, l_el=120, free=1, fwd=f)),
                            (2, dict(lean=-75, pitch=-10, r_hip=70, r_knee=60, l_hip=70, l_knee=60, r_sh=20, l_sh=20, r_el=130, l_el=130, free=1, fwd=f))]
    return seq(p, 15)

PW = ("goalkeeper punching clear: both arms come out straight in front of him at chest height with fists closed, then "
      "he springs off his left foot and drives his right knee up high in front of his body to protect himself, ")
GK_PUNCH = [
 ("two fists, step in", W(h=.28, app="step"), PW + "both fists together punch up and out with locked arms, lands and crouches"),
 ("two fists, run off the line", W(h=.34, app="run"), PW + "after two strides off his line, both fists drive up and forward together, lands"),
 ("right fist", W(h=.28, app="step", fists="right"), PW + "the right fist punches up and through with a straight arm, the left arm stays up guarding, lands"),
 ("left fist across", W(h=.28, app="step", fists="left"), PW + "the left fist punches across and up with a straight arm, lands"),
 ("two fists straight out", W(h=.2, app="step", ang=100), PW + "both fists jab straight out in front at head height, lands and crouches"),
 ("two fists high", W(h=.32, app="step", ang=158), PW + "both fists punch straight up over his head, lands"),
 ("two fists, land on a knee", W(h=.28, app="step", end="knee"), PW + "both fists punch up and out, lands and drops onto one knee"),
 ("two fists, fall back", W(h=.28, app="back", end="back", ang=140), PW + "after a step back, both fists punch up, then he lands falling back onto the grass"),
 ("right fist, run off the line", W(h=.34, app="run", fists="right", ang=135), PW + "attacking off his line, the right fist punches through with a straight arm, lands"),
 ("two fists, land and step", W(h=.32, app="run", end="step"), PW + "both fists punch up and out, lands and steps forward"),
 ("standing two fists", W(h=.16, app="none", ang=115), PW + "a short spring, both fists punch forward and up, lands balanced"),
 ("two fists, back step", W(h=.26, app="back", ang=145), PW + "after a step back, both fists punch up and out, lands and crouches"),
 ("right fist high", W(h=.32, app="step", fists="right", ang=160), PW + "the right fist punches straight up high, left arm guarding, lands"),
 ("big leap, two fists", W(h=.38, app="run", ang=135), PW + "a big leap after a run off his line, both fists drive through, lands and crouches"),
]

# ---------------------------------------------------------------- one-hand dives: the reach is one arm only
ONE = {"near": dict(r_sh=165, r_shabd=32, r_el=3, l_sh=35, l_el=110, l_shabd=12),        # right hand leads, left tucked
       "near_low": dict(r_sh=112, r_shabd=55, r_el=4, l_sh=30, l_el=105, l_shabd=10),
       "near_high": dict(r_sh=178, r_shabd=20, r_el=3, l_sh=20, l_el=95, l_shabd=8),
       "top": dict(l_sh=188, l_shabd=-6, l_el=3, r_sh=40, r_el=100, r_shabd=20),            # top (left) hand over the head
       "trail": dict(r_sh=168, r_shabd=30, r_el=3, l_sh=-35, l_el=30, l_shabd=6),          # left arm sweeps back behind
       "wrist": dict(r_sh=150, r_shabd=50, r_el=2, l_sh=0, l_el=70, l_shabd=6)}            # stiff arm, strong wrist out

def gk_dive1(v):
    """round 4's diving shape (power step with the right foot, drive, flight, hip then side lands) but one hand only,
    a bigger arch in the air and the legs split like scissors for the dramatic ones"""
    h, L = v["h"], v.get("roll", 76); st = v.get("step", 1.0); reach = ONE[v["hand"]]
    arch = v.get("arch", 0); sc = v.get("scissor", 0)
    p = [(0, SETK)]
    pre = v.get("pre")
    if pre == "shuffle": p += [(2, dict(SETK, side=.08, r_abd=14)), (2, dict(SETK, side=.12, l_abd=6))]
    if pre == "cross": p += [(2, dict(SETK, side=.1, l_abd=-18, l_hip=50, r_abd=8))]
    s0 = {"shuffle": .12, "cross": .1}.get(pre, 0)
    p += [(3 if v.get("n", 27) > 15 else 2, dict(lean=12, side=s0 + .12 * st, r_abd=28 * st, r_hip=30, r_knee=45, l_hip=30, l_knee=55, r_sh=40, l_sh=40, r_el=55, l_el=55, roll=4))]
    p += [(2, dict(lean=18, side=s0 + .2 * st, r_abd=26 * st, r_hip=55, r_knee=88, l_hip=40, l_knee=60, l_abd=-6,
                   r_sh=10, l_sh=20, r_el=40, l_el=40, roll=12, head=-4))]
    p += [(2, dict(lean=12, side=s0 + .24 * st, r_hip=-5, r_knee=10, r_abd=20, l_hip=70, l_knee=80, r_sh=120, l_sh=60,
                   r_el=20, l_el=70, roll=L * .35, air=h * .3, free=1, head=-10))]
    legs = dict(r_hip=-8 - sc * 18, r_knee=8, l_hip=30 + sc * 30, l_knee=30 + sc * 25)
    p += [(3, dict(reach, **legs, roll=L * .8, air=h, free=1, lean=-arch * .6, side=s0 + .5, head=-10)),
          (2, dict(reach, **legs, roll=L, air=h * .9, free=1, lean=-arch, side=s0 + .7, head=-14)),
          (2, dict(reach, roll=L + 4, air=h * .35, free=1, r_hip=10, r_knee=20, l_hip=30, l_knee=45, lean=-arch * .4, side=s0 + .8)),
          (2, dict(roll=90, air=0, free=1, r_hip=25, r_knee=35, l_hip=35, l_knee=55, r_sh=110, l_sh=60, r_el=40, l_el=80, side=s0 + .85))]
    end = v.get("end", "stretched")
    if end == "stretched": p += [(3, dict(roll=90, free=1, r_hip=15, r_knee=22, l_hip=22, l_knee=32, r_sh=140, l_sh=50, r_el=40, l_el=90, side=s0 + .85)),
                                 (3, dict(roll=90, free=1, r_hip=18, r_knee=25, l_hip=24, l_knee=36, r_sh=120, l_sh=45, r_el=60, l_el=95, side=s0 + .85))]
    if end == "curl": p += [(3, dict(roll=90, free=1, r_hip=55, r_knee=85, l_hip=50, l_knee=80, r_sh=45, l_sh=45, r_el=135, l_el=135, lean=25, side=s0 + .85)),
                            (3, dict(roll=90, free=1, r_hip=62, r_knee=95, l_hip=58, l_knee=92, r_sh=38, l_sh=38, r_el=140, l_el=140, lean=30, side=s0 + .85))]
    if end == "front": p += [(3, dict(roll=90, pitch=30, free=1, r_hip=25, r_knee=45, l_hip=20, l_knee=40, r_sh=90, l_sh=60, r_el=100, l_el=130, side=s0 + .9)),
                             (3, dict(roll=90, pitch=58, free=1, r_hip=15, r_knee=30, l_hip=15, l_knee=35, r_sh=70, l_sh=55, r_el=120, l_el=140, side=s0 + .95))]
    if end == "back": p += [(3, dict(roll=70, lean=-30, free=1, r_hip=30, r_knee=40, l_hip=40, l_knee=60, r_sh=150, l_sh=60, r_el=30, l_el=80, side=s0 + .85)),
                            (3, dict(roll=60, lean=-40, free=1, r_hip=35, r_knee=50, l_hip=45, l_knee=65, r_sh=130, l_sh=55, r_el=50, l_el=85, side=s0 + .85))]
    return seq(p, v.get("n", 27))

DW = ("goalkeeper diving to his right: from a set stance one big step out to the right with his right foot, sinks onto "
      "that leg and drives off that foot, then flies through the air ")
NH = "with only his right hand reaching out at full stretch, the left arm tucked in against his body, "
TH = "with only his top left hand reaching up and over his head at full stretch, the right arm tucked under him, "
GK_ONE = [
 ("near hand, full flight", W(h=.3, hand="near"), DW + NH + "lands on his hip and side and stays stretched out on the grass"),
 ("near hand, huge arch", W(h=.38, hand="near_high", arch=18, step=1.3, roll=70), DW + "in a huge arching leap, back bent like a bow, " + NH + "crashes down on his side and stays down"),
 ("top hand, top corner", W(h=.42, hand="top", roll=66), DW + "high towards the top corner " + TH + "lands on his side on the grass"),
 ("near hand, low skim", W(h=.05, hand="near_low", roll=84), DW + "low along the grass " + NH + "lands on his side, arm still out"),
 ("scissor legs, near hand", W(h=.34, hand="near", scissor=1, arch=10), DW + "legs split apart like scissors, " + NH + "lands on his side and stays stretched out"),
 ("trailing arm, full stretch", W(h=.3, hand="trail", arch=8), DW + "with the right hand stretched far ahead and the left arm sweeping back behind him, lands on his side"),
 ("strong wrist, mid-height", W(h=.2, hand="wrist"), DW + "at waist height with a stiff right arm and firm wrist, the left arm tucked in, lands on his side"),
 ("shuffle, near hand, curl", W(h=.3, hand="near", pre="shuffle", end="curl"), "goalkeeper shuffles right, one big step with the right foot, drives off that foot and flies " + NH + "lands on his side and curls up"),
 ("crossover, top hand", W(h=.4, hand="top", pre="cross", roll=68, arch=10), "goalkeeper a crossover step, a big right-foot step and a high flying dive " + TH + "lands on his side"),
 ("near hand, roll to front", W(h=.26, hand="near", end="front"), DW + NH + "lands on his side and rolls over onto his front"),
 ("top hand, huge arch, scissor", W(h=.44, hand="top", arch=20, scissor=1, step=1.3, roll=62), DW + "in a spectacular arching leap, legs split, " + TH + "crashes down onto his side"),
 ("near hand, lands on his back", W(h=.36, hand="near_high", end="back", arch=14, roll=66), DW + "high and arching, " + NH + "and lands twisted onto his back and side"),
 ("low near hand, shuffle", W(h=.06, hand="near_low", roll=84, pre="shuffle"), "goalkeeper shuffles right, a right-foot step, dives low along the grass " + NH + "lands on his side and stays stretched out"),
 ("wrist, high, stretched", W(h=.36, hand="wrist", roll=70, arch=8), DW + "high with a stiff right arm and firm wrist pushing out, the left arm tucked in, lands stretched out on his side"),
]
SW = "goalkeeper reflex stop: a split-second sharp spring to his right off the right foot, "
GK_ONES = [(nm, add(v, n=15, step=v.get("step", .6)), w) for nm, v, w in [
 ("reflex near hand, waist", W(h=.16, hand="near"), SW + NH + "drops onto his side on the grass"),
 ("reflex hand up high", W(h=.3, hand="near_high", roll=64), SW + "the right hand shoots straight up high, left arm tucked in, falls onto his side"),
 ("reflex low hand", W(h=.04, hand="near_low", roll=86), SW + "the right hand snaps down low along the grass, left arm tucked, lands on his side"),
 ("reflex top hand", W(h=.34, hand="top", roll=66), SW + "the top left hand flies up over his head at full stretch, right arm tucked, lands on his side"),
 ("reflex wrist, stiff arm", W(h=.18, hand="wrist"), SW + "stiff right arm and firm wrist pushing out, left arm tucked in, lands on his side"),
 ("reflex arch, near hand", W(h=.3, hand="near", arch=16, roll=70), SW + "back arching, " + NH + "crashes down on his side"),
 ("reflex scissor", W(h=.26, hand="near", scissor=1), SW + "legs split like scissors, " + NH + "lands on his side"),
 ("reflex trailing arm", W(h=.22, hand="trail"), SW + "right hand stretching ahead, left arm swept back behind him, lands on his side"),
 ("reflex, roll to front", W(h=.2, hand="near", end="front"), SW + NH + "lands and rolls onto his front"),
 ("reflex top hand, back", W(h=.32, hand="top", end="back", roll=64), SW + "the top left hand reaches over his head, lands twisted onto his back"),
 ("reflex, curl", W(h=.14, hand="near", end="curl"), SW + NH + "lands on his side and curls up"),
 ("reflex big step, near hand", W(h=.28, hand="near", step=1.0, arch=8), SW + "a longer step, " + NH + "lands stretched out on his side"),
 ("reflex low, stretched", W(h=.06, hand="near_low", step=.8), SW + "low to the grass " + NH + "stays stretched out"),
 ("reflex high wrist", W(h=.32, hand="wrist", roll=66), SW + "high, stiff right arm and firm wrist, left arm tucked, lands on his side"),
]]

# ---------------------------------------------------------------- get-up, generated backwards from the set stance
def lying(end, low=False):
    """last frame of a round 4 dive with that end (the place he gets up from)"""
    return m4.gk_dive(dict(h=.05 if low else .2, end=end, n=27))[-1]

def gk_getup(v):
    """forward motion: lying -> (sit up) -> hands and knees -> right foot plants -> up -> set stance; returned REVERSED
    (set stance first) for generation, then the drawn frames are reversed back by run()"""
    sp = v.get("speed", 1)
    p = [(0, lying(v["from"], v.get("low")))]
    if v.get("sit"):
        p += [(2, dict(roll=60, lean=10, free=1, r_hip=60, r_knee=90, l_hip=55, l_knee=85, r_sh=-20, r_el=90, l_sh=40, l_el=120, side=.85))]
    p += [(2 * sp, dict(roll=45, pitch=25, free=1, lean=40, r_hip=70, r_knee=95, l_hip=65, l_knee=95, r_sh=60, l_sh=60, r_el=60, l_el=60, side=.8)),
          (2 * sp, dict(roll=10, lean=75, free=1, r_hip=90, r_knee=95, l_hip=90, l_knee=95, r_sh=75, l_sh=75, r_el=10, l_el=10, side=.7))]
    if v.get("spring"):
        p += [(1, dict(lean=40, free=1, r_hip=95, r_knee=120, l_hip=95, l_knee=120, r_sh=40, l_sh=40, r_el=40, l_el=40, side=.6)),
              (2, dict(lean=14, air=.04, r_hip=35, r_knee=45, l_hip=35, l_knee=45, r_sh=40, l_sh=40, r_el=50, l_el=50, side=.55))]
    else:
        p += [(2 * sp, dict(lean=35, free=1, r_hip=95, r_knee=95, l_hip=-5, l_knee=100, r_sh=30, l_sh=30, r_el=40, l_el=40, side=.6)),
              (2 * sp, dict(lean=25, r_hip=60, r_knee=70, l_hip=20, l_knee=60, r_sh=35, l_sh=35, r_el=50, l_el=50, side=.55))]
    if v.get("shuffle"): p += [(2, dict(RK, side=.4)), (2, dict(RK, side=.25, r_abd=10)), (2, dict(RK, side=.15))]
    else: p += [(2, dict(RK, side=.5)), (2, dict(RK, side=.5))]
    return seq(p, 15)[::-1]

GUW = "goalkeeper lowering himself to the grass: from his set stance "
GK_GETUP = [
 ("from curled, up to set", W(**{"from": "curl"}), GUW + "his right foot steps back, knees and hands to the grass, then he lies on his side curled up"),
 ("from front, push-up", W(**{"from": "front"}), GUW + "right foot back, hands and knees down, then lies face down on his front"),
 ("from stretched, quick spring", W(spring=1, **{"from": "stretched"}), GUW + "drops quickly onto hands and knees, then lies stretched out on his side"),
 ("from knees tucked, sit up", W(sit=1, **{"from": "knees"}), GUW + "onto his knees, then sits down on his elbow and lies on his side with knees tucked up"),
 ("from curled, slow", W(speed=1.5, **{"from": "curl"}), GUW + "slowly and tiredly onto hands and knees, then lies curled up on his side"),
 ("from front, spring, shuffle", W(spring=1, shuffle=1, **{"from": "front"}), GUW + "shuffles across, drops onto hands and knees and lies face down on his front"),
 ("from low curl", W(low=1, **{"from": "curl"}), GUW + "right foot back, onto hands and knees, then lies on his side curled up"),
 ("from arm out, sit up", W(sit=1, **{"from": "push"}), GUW + "onto his knees, sits down on his elbow and lies on his side with one arm out"),
 ("from stretched, push up", W(**{"from": "stretched"}), GUW + "right foot back, hands and knees down, then lies stretched out on his side"),
 ("from low front, quick", W(spring=1, low=1, **{"from": "front"}), GUW + "drops quickly onto hands and knees and lies face down"),
 ("from curled, shuffle", W(shuffle=1, **{"from": "curl"}), GUW + "shuffles across, right foot back, onto hands and knees, lies curled on his side"),
 ("from arm out, up", W(**{"from": "push"}), GUW + "right foot back, onto hands and knees, lies on his side with one arm out"),
 ("from knees tucked, spring", W(spring=1, **{"from": "knees"}), GUW + "drops quickly onto hands and knees and lies on his side, knees tucked up"),
 ("from stretched, slow", W(speed=1.4, **{"from": "stretched"}), GUW + "slowly onto hands and knees, then lies stretched out on his side"),
]

ACTIONS = {
 "gk_punch": ("K", GK_PUNCH, gk_punch, .075),
 "gk_one_hand_dive": ("K", GK_ONE, gk_dive1, .065),
 "gk_one_hand_save": ("K", GK_ONES, gk_dive1, .07),
 "gk_getup": ("K", GK_GETUP, gk_getup, .075),
}
REVERSED = {"gk_getup"}

def run(action, i, s, dry=False):
    r = m4.one(action, i, s, dry)
    if dry or action not in REVERSED: return r
    d = os.path.join(OUT, action, "%02d_s%d" % (i, s)); mf = os.path.join(d, "meta.json")
    m = json.load(open(mf))
    if not m.get("reversed"):
        n = m["frames"]
        for k in range(n): os.replace(os.path.join(d, "f%02d.png" % k), os.path.join(d, "r%02d.png" % k))
        for k in range(n): os.replace(os.path.join(d, "r%02d.png" % k), os.path.join(d, "f%02d.png" % (n - 1 - k)))
        m["reversed"] = True; json.dump(m, open(mf, "w"), indent=1)
    return r

m4.OUT, m4.ACTIONS = OUT, ACTIONS

if __name__ == "__main__":
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(ACTIONS)
    only = next(([int(x) for x in a[7:].split(",")] for a in sys.argv if a.startswith("--only=")), None)
    seeds = next(([int(x) for x in a[8:].split(",")] for a in sys.argv if a.startswith("--seeds=")), [0, 1])
    if "--dry" in sys.argv:
        for a in acts:
            for i in range(len(ACTIONS[a][1])):
                kps, frames, canvas, x = run(a, i, 0, dry=True)
                xs = [k["x"] for f in kps for k in f]; ys = [k["y"] for f in kps for k in f]
                ok = min(xs) >= 0 and max(xs) <= 1 and min(ys) >= 0 and max(ys) <= 1
                print(a, i, len(kps), canvas, "x %.2f-%.2f y %.2f-%.2f" % (min(xs), max(xs), min(ys), max(ys)), "" if ok else "OUT OF RANGE")
        sys.exit()
    jobs = [(a, i, s) for s in seeds for a in acts for i in (only if only is not None else range(len(ACTIONS[a][1])))]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for f in cf.as_completed([ex.submit(run, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
