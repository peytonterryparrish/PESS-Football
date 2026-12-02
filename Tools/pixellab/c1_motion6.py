"""v0.11 round 6: the cut and the high catch again (no Best in rounds 3 and 4).
 - skill_cut: round 4 spent half of every clip running and the cut was small. Now one stride in, a long braking plant on
   the left foot with the hips low, a clear swipe of the right boot, a hard push-off and two strides away
 - gk_high: round 4 leaned back with the hands behind his head and finished with the gloves at his shoulders. Now he takes
   off from the LEFT foot with the dominant RIGHT knee up (the owner's punch note), reaches up in FRONT of his face,
   then folds both arms in (one glove high, one low, so they are not drawn like a football) and lands
Generation and placement are round 4's (c1_motion4.one).
  python Tools/pixellab/c1_motion6.py [action ...] [--only=0,1] [--seeds=0,1]
Output: ArtWork/c1_round6/<action>/<NN>_s<k>/"""
import os, sys, concurrent.futures as cf
sys.path.insert(0, os.path.dirname(__file__))
import c1_motion4 as m4
from c1_motion4 import run, jog
from c1_motion3 import seq, add, W, RK, ROOT
OUT = os.path.join(ROOT, "ArtWork", "c1_round6")

# ---------------------------------------------------------------- cut
def cut(v):
    kind, y, k, lo = v["kind"], v["yaw"], v.get("k", 1.0), v.get("low", 62)
    app = v.get("app", "run")
    p = [(0, {"run": run("r"), "jog": jog("r"), "stand": dict(r_el=12, l_el=12)}[app])]
    if v.get("fake"): p += [(2, dict(lean=0, head=10, l_hip=20, l_knee=34, r_hip=-50 * v["fake"], r_knee=100, l_shabd=75, r_shabd=40, twist=-20))]
    s = 1 if kind in ("outside", "hook") else -1          # +1 = goes to his right
    # braking plant: long left step, then everything sinks over it, shoulders dipped the wrong way first
    p += [(1.5, dict(lean=-2, head=8, l_hip=32 * k, l_knee=22, r_hip=-10, r_knee=48, l_shabd=55, r_shabd=45, r_el=45, l_el=40, roll=-5 * s)),
          (1.5, dict(lean=14, head=12, l_hip=34, l_knee=lo, r_hip=14, r_knee=88, r_abd=14 if s < 0 else -6, l_shabd=65, r_shabd=50, r_el=45, l_el=35, roll=-9 * s, twist=-12 * s))]
    if kind == "inside":     # the inside of the right boot swipes low across his body
        p += [(2, dict(lean=14, head=14, l_hip=24, l_knee=lo - 8, r_hip=48, r_knee=26, r_abd=-28 * k, twist=-18, yaw=y * .25, l_shabd=65, r_shabd=45, roll=-4)),
              (1.5, dict(lean=20, l_hip=-8, l_knee=34, r_hip=42, r_knee=48, r_abd=-14, yaw=y * .65, roll=-14, l_shabd=45, r_shabd=40, r_el=70, l_el=70))]
    if kind == "outside":    # the outside of the right boot shoves away to his right, big first step
        p += [(2, dict(lean=12, head=14, l_hip=20, l_knee=lo - 8, r_hip=46, r_knee=24, r_abd=30 * k, twist=12, yaw=y * .25, l_shabd=65, r_shabd=40, roll=6)),
              (1.5, dict(lean=20, l_hip=-16, l_knee=26, r_hip=42, r_knee=48, r_abd=20, yaw=y * .65, roll=14, l_shabd=45, r_shabd=35, r_el=70, l_el=70))]
    if kind == "chop":       # right foot lunges in front of the left and slices back across
        p += [(1.5, dict(lean=22, head=14, l_hip=36, l_knee=lo + 8, r_hip=62, r_knee=34, r_abd=-34 * k, twist=-24, yaw=y * .2, l_shabd=75, r_shabd=55, roll=-6)),
              (1.5, dict(lean=22, l_hip=-4, l_knee=44, r_hip=30, r_knee=56, r_abd=-16, yaw=y * .65, roll=-14, l_shabd=50, r_shabd=45, r_el=70, l_el=70))]
    if kind == "cruyff":     # the inside of the right boot drags back behind the standing leg
        p += [(1.5, dict(lean=14, head=14, l_hip=24, l_knee=lo - 10, r_hip=46, r_knee=28, r_abd=-10, twist=-22, yaw=y * .12, l_shabd=70, r_shabd=45)),
              (1.5, dict(lean=12, l_hip=16, l_knee=lo - 10, r_hip=-24, r_knee=66, r_abd=-28, twist=-22, yaw=y * .35, l_shabd=65, r_shabd=45)),
              (1.5, dict(lean=16, l_hip=0, l_knee=44, r_hip=24, r_knee=50, yaw=y * .7, l_shabd=45, r_shabd=40, r_el=60, l_el=60))]
    if kind == "hook":       # the outside of the right boot hooks round, he spins off to his right
        p += [(1.5, dict(lean=14, head=14, l_hip=20, l_knee=lo - 8, r_hip=48, r_knee=26, r_abd=24 * k, twist=16, yaw=y * .15, l_shabd=70, r_shabd=45, roll=6)),
              (1.5, dict(lean=14, l_hip=6, l_knee=lo - 14, r_hip=6, r_knee=62, r_abd=26, twist=14, yaw=y * .42, l_shabd=60, r_shabd=45, roll=10)),
              (1.5, dict(lean=18, l_hip=-12, l_knee=36, r_hip=34, r_knee=48, r_abd=8, yaw=y * .75, roll=8, l_shabd=45, r_shabd=40))]
    # explodes away: two driving strides in the new direction (the right leg swung through, so the left drives next)
    p += [(1.7, run("l", 22, y)), (2, run("r", 20, y))]
    return seq(p, 15)

CW = "a sharp change of direction: one stride in, a long braking step on the left foot, hips sink low, arms out wide, then "
CUT = [
 ("inside cut", W(kind="inside", yaw=-70), CW + "the inside of the right boot swipes low across his body and he drives away to his left"),
 ("outside cut", W(kind="outside", yaw=60), CW + "the outside of the right boot shoves away to his right and he bursts off that way with a big first step"),
 ("low inside cut", W(kind="inside", yaw=-85, low=78, k=1.15), CW + "very low, the inside of the right boot sweeps across and he explodes away to his left"),
 ("low outside cut", W(kind="outside", yaw=75, low=76, k=1.15), CW + "very low, the outside of the right boot pushes out wide and he explodes away to his right"),
 ("deep chop", W(kind="chop", yaw=-80, low=66), CW + "the right foot lunges across in front of the left and slices back, and he springs off to his left"),
 ("Cruyff turn", W(kind="cruyff", yaw=-165), CW + "the inside of the right boot drags back behind his left leg, he swivels and races back the other way"),
 ("fake strike, inside cut", W(kind="inside", yaw=-70, fake=.9), "a big fake strike with the right leg drawn back, then a low braking step and the inside of the right boot swipes across and he drives away to his left"),
 ("outside hook turn", W(kind="hook", yaw=150), CW + "the outside of the right boot hooks round and he spins away to his right"),
 ("jogging inside cut", W(kind="inside", yaw=-55, app="jog", low=52), "jogging, " + CW + "a quick touch across with the inside of the right boot and away to his left"),
 ("jogging outside cut", W(kind="outside", yaw=50, app="jog", low=52), "jogging, " + CW + "a quick flick with the outside of the right boot and away to his right"),
 ("standing inside cut", W(kind="inside", yaw=-70, app="stand"), "from standing, drops low onto the left foot, the inside of the right boot snaps across and he sprints away to his left"),
 ("fake strike, outside cut", W(kind="outside", yaw=60, fake=.9), "a big fake strike with the right leg drawn back, then a low braking step and the outside of the right boot pushes out and he bursts away to his right"),
 ("fake strike, Cruyff", W(kind="cruyff", yaw=-165, fake=1), "a big fake strike with the right leg drawn back, then the inside of the right boot drags back behind his left leg and he races back the other way"),
 ("chop at a jog", W(kind="chop", yaw=-60, app="jog", low=56, k=.9), "jogging, " + CW + "the right foot slices across in front of the left and he goes to his left"),
]

# ---------------------------------------------------------------- high catch
# one glove high on the chest, the other low on the belly: overlapping gloves were drawn like a football
HUG = dict(r_sh=8, r_el=118, r_shabd=-6, l_sh=-6, l_el=72, l_shabd=-14)
def high(v):
    h, app, up, end, two = v["h"], v.get("app", "step"), v.get("up", 152), v.get("end", "crouch"), v.get("two")
    ln = v.get("ln", 6); sd = v.get("side", 0); f = 0; p = [(0, RK)]
    if app == "step": f = .08; p += [(1.5, dict(lean=10, r_hip=26, r_knee=28, l_hip=-8, l_knee=34, r_sh=15, l_sh=15, r_el=60, l_el=60, fwd=f))]
    if app == "run":
        f = .1; p += [(1.5, dict(lean=12, l_hip=32, l_knee=24, r_hip=-24, r_knee=55, r_sh=30, l_sh=-30, r_el=80, l_el=80, fwd=f))]
        f = .22; p += [(1.5, dict(lean=12, r_hip=32, r_knee=24, l_hip=-24, l_knee=55, l_sh=30, r_sh=-30, r_el=80, l_el=80, fwd=f))]
    if app == "back":
        f = -.1; p += [(1.5, dict(lean=0, r_hip=-15, r_knee=30, l_hip=15, l_knee=30, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=f))]
        f = -.2; p += [(1.5, dict(lean=0, l_hip=-15, l_knee=30, r_hip=15, r_knee=30, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=f))]
    # left foot plants, hips sink, both arms start up in front
    p += [(1.5, dict(lean=20, r_hip=55, r_knee=88, l_hip=55, l_knee=88, r_sh=25, l_sh=25, r_el=45, l_el=45, head=-10, fwd=f) if two else
                dict(lean=16, l_hip=38, l_knee=58, r_hip=-10, r_knee=50, r_sh=30, l_sh=30, r_el=45, l_el=45, head=-10, fwd=f + .04))]
    leg = dict(l_hip=10, l_knee=28, r_hip=16, r_knee=34) if two else dict(l_hip=2, l_knee=14, r_hip=90, r_knee=98)
    t = dict(leg, r_shabd=-4, l_shabd=-4, r_el=10, l_el=10, r_sh=up, l_sh=up, roll=sd * 10, side=sd * .06, lean=ln)
    p += [(1, dict(leg, lean=ln + 2, air=h * .55, r_sh=105, l_sh=105, r_el=25, l_el=25, head=-14, fwd=f + .05)),
          (1.5, add(t, air=h, head=-22, fwd=f + .07)),
          (1, add(t, r_el=22, l_el=22, air=h * .95, head=-20, fwd=f + .08)),
          (1.2, dict(leg, lean=ln + 4, air=h * .6, r_sh=75, l_sh=75, r_el=80, l_el=80, r_shabd=-10, l_shabd=-10, head=-6, fwd=f + .09)),
          (1.2, dict(HUG, lean=12, air=h * .2, l_hip=12, l_knee=26, r_hip=50, r_knee=66, head=4, fwd=f + .1))]
    f += .1
    if end == "crouch": p += [(1.5, dict(HUG, lean=30, head=8, r_hip=52, r_knee=72, l_hip=44, l_knee=68, fwd=f)), (2, dict(HUG, lean=16, head=4, r_hip=20, r_knee=28, l_hip=14, l_knee=24, fwd=f))]
    if end == "stand": p += [(1.5, dict(HUG, lean=16, r_hip=30, r_knee=44, l_hip=26, l_knee=42, fwd=f)), (2, dict(HUG, lean=5, r_hip=6, r_knee=10, l_hip=2, l_knee=8, fwd=f))]
    if end == "step": p += [(1.5, dict(HUG, lean=14, r_hip=32, r_knee=34, l_hip=-8, l_knee=30, fwd=f + .05)), (1.8, dict(HUG, lean=10, l_hip=28, l_knee=26, r_hip=-12, r_knee=30, fwd=f + .14))]
    if end == "knee": p += [(1.5, dict(HUG, lean=24, r_hip=66, r_knee=92, l_hip=-4, l_knee=100, free=1, fwd=f)), (1.8, dict(HUG, lean=26, head=8, r_hip=72, r_knee=95, l_hip=-10, l_knee=108, free=1, fwd=f))]
    if end == "front": p += [(1.5, dict(HUG, lean=40, r_hip=60, r_knee=95, l_hip=50, l_knee=100, free=1, fwd=f)), (2, dict(HUG, lean=60, head=6, r_hip=66, r_knee=105, l_hip=62, l_knee=105, free=1, fwd=f + .04))]
    return seq(p, 15)

REACH = "reaches both arms up in front of his face, gloves side by side, then folds both arms in, right glove flat high on his chest, left glove flat low on his belly, hands apart and empty, "
UPK = "springs off his left foot with his right knee driven up high in front, "
HW = "goalkeeper rising for a high claim: "
HIGH = [
 ("step in, knee up", W(h=.28), HW + "steps in, " + UPK + REACH + "lands in a crouch"),
 ("run off the line", W(h=.34, app="run"), HW + "two strides off his line, " + UPK + REACH + "lands in a crouch"),
 ("back-pedal and rise", W(h=.3, app="back"), HW + "back-pedals two steps, " + UPK + REACH + "lands in a crouch"),
 ("two-foot spring", W(h=.24, app="none", two=1), HW + "dips and springs up off both feet, " + REACH + "lands in a crouch"),
 ("step in, land tall", W(h=.28, end="stand"), HW + "steps in, " + UPK + REACH + "lands and stands tall"),
 ("run, land and step out", W(h=.34, app="run", end="step"), HW + "two strides off his line, " + UPK + REACH + "lands and walks forward"),
 ("land on one knee", W(h=.28, end="knee"), HW + "steps in, " + UPK + REACH + "lands and drops onto one knee, chest over his arms"),
 ("drop to his knees after", W(h=.3, app="run", end="front"), HW + "two strides off his line, " + UPK + REACH + "lands and goes down onto his knees, folded over his arms"),
 ("out in front", W(h=.2, up=122, ln=10), HW + "steps in, " + UPK + "reaches both arms forward and up at head height, then folds both arms in, right glove flat high on his chest, left glove flat low on his belly, hands apart and empty, lands in a crouch"),
 ("big leap", W(h=.4, app="run", up=158), HW + "two strides off his line, a huge leap off the left foot with the right knee up, " + REACH + "lands in a crouch"),
 ("stretch to his right", W(h=.3, side=1), HW + "steps in, " + UPK + "stretching slightly to his right, " + REACH + "lands in a crouch"),
 ("stretch to his left", W(h=.3, side=-1), HW + "steps in, " + UPK + "stretching slightly to his left, " + REACH + "lands in a crouch"),
 ("two-foot, land tall", W(h=.28, app="none", two=1, end="stand", up=158), HW + "dips and springs straight up off both feet, " + REACH + "lands and stands tall"),
 ("back-pedal, one knee", W(h=.3, app="back", end="knee"), HW + "back-pedals two steps, " + UPK + REACH + "lands and drops onto one knee"),
]

ACTIONS = {"skill_cut": ("P", CUT, cut, .07), "gk_high": ("K", HIGH, high, .07)}
m4.OUT, m4.ACTIONS = OUT, ACTIONS

def check_prompts():
    for a in ACTIONS:
        for i, (_n, _v, words) in enumerate(ACTIONS[a][1]):
            for w in tuple(m4.NOWORDS) + (" it ", " it,", " it.", "catch", "save"):
                assert w not in " " + words.lower() + " ", (a, i, w)

if __name__ == "__main__":
    check_prompts()      # every prompt, before anything is sent
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(ACTIONS)
    only = next(([int(x) for x in a[7:].split(",")] for a in sys.argv if a.startswith("--only=")), None)
    seeds = next(([int(x) for x in a[8:].split(",")] for a in sys.argv if a.startswith("--seeds=")), [0, 1])
    jobs = [(a, i, s) for s in seeds for a in acts for i in (only if only is not None else range(len(ACTIONS[a][1])))]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for f in cf.as_completed([ex.submit(m4.one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
