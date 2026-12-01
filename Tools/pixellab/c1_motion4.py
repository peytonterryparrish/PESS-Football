"""v0.11 round 4: character-1 casting for the five actions round 3 got no Best for:
skill_dragback, skill_cut, gk_high, gk_dive_catch, gk_tip_over.
What changed from round 3 (c1_motion3.py), after the owner's notes:
 - motion rebuilt from coaching references: power step then side landing for dives, take-off off one foot with the
   other knee driven up and the catch at the top of the jump for high catches, drop step and crossover then an
   arched leap for tip-overs, plant foot beside, sole on top and a real pull back for drag-backs, a braking plant
   then a cross-body (inside) or outward (outside) cut for cuts
 - diving catch: one big step with the right foot first, and longer: 27 frames, made as two chained 15-frame jobs
   (the second starts from the first one's take-off frame), still ending on the grass
 - no football anywhere: prompts describe only the body (no "it", nothing held), the keeper is drawn empty-handed,
   and every take is checked for a drawn football (ball_detect.py for the keeper's gloves, ball_low.py for the
   outfielder's boots) and rejected if one shows
 - A/B: 14-16 archetypes per action, two seeds each; select4.py scores them and the gallery shows the best 10
 - right-footed: the right foot does every touch, the keeper's power step and take-off are the right foot; no mirrors
  python Tools/pixellab/c1_motion4.py [action ...] [--only=0,1] [--seeds=0,1]
Output: ArtWork/c1_round4/<action>/<NN>_s<k>/f00.png... + meta.json"""
import os, sys, json, math, concurrent.futures as cf
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
from PIL import Image
import c1_motion3 as m3
from c1_motion3 import seq, add, W, mirror, place, start_img, clean, touches_edge, START, ROOT, NOWORDS, RK, D

OUT = os.path.join(ROOT, "ArtWork", "c1_round4")
DESC = dict(m3.DESC)
DESC["K"] = DESC["K"] + ", empty gloves, nothing in his hands"

# ---------------------------------------------------------------- outfielder pieces
def jog(leg, lean=10, yaw=0):
    p = dict(lean=lean, l_hip=-18, l_knee=45, r_hip=30, r_knee=30, r_sh=-25, l_sh=25, r_el=85, l_el=85, r_shabd=20, l_shabd=20, yaw=yaw)
    return p if leg == "r" else add(mirror(p), yaw=yaw)
def run(leg, lean=16, yaw=0):
    p = dict(lean=lean, head=-6, l_hip=-28, l_knee=50, r_hip=48, r_knee=60, r_sh=-45, l_sh=45, r_el=88, l_el=88, yaw=yaw, twist=-8)
    return p if leg == "r" else add(mirror(p), yaw=yaw, air=.04)
def away(yaw, lean=18, n=2, start="r"):
    out = []
    for i in range(n): out.append((2, run(start if i % 2 == 0 else ("l" if start == "r" else "r"), lean + i * 2, yaw)))
    return out
def approach(kind):
    if kind == "stand": return [(0, dict(r_el=12, l_el=12))]
    if kind == "walk": return [(0, dict(lean=4, l_hip=14, l_knee=8, r_hip=-12, r_knee=22, r_sh=12, l_sh=-12, r_el=25, l_el=25)),
                               (3, dict(lean=4, r_hip=14, r_knee=8, l_hip=-12, l_knee=22, r_sh=-12, l_sh=12, r_el=25, l_el=25))]
    if kind == "jog": return [(0, jog("l")), (2, jog("r"))]
    if kind == "run": return [(0, run("l")), (2, run("r"))]
    raise KeyError(kind)

# the braking plant: long left step, heel first, hips sink, weight back, arms out
def plant(lean=6, low=40, ab=55, yaw=0, k=1.0):
    return dict(lean=lean, head=6, l_hip=28 * k, l_knee=low, r_hip=-22 * k, r_knee=45, r_sh=-15, l_sh=30, r_shabd=ab * .8,
                l_shabd=ab, r_el=55, l_el=45, yaw=yaw, twist=-6)

def drag_moves(v):
    """sole of the right boot reaches forward and up onto the top, pulls back along the grass, standing leg hops back"""
    k = v.get("k", 1.0); lo = v.get("low", 40); lean = v.get("lean", 6); y0 = v.get("yaw0", 0)
    reach = dict(lean=lean - 4, head=10, l_hip=14, l_knee=lo, r_hip=48 * k, r_knee=42, r_abd=4, r_sh=-20, l_sh=35,
                 r_shabd=45, l_shabd=60, r_el=50, l_el=40, yaw=y0, twist=-10)
    pull = dict(lean=lean - 10, head=12, l_hip=4, l_knee=lo + 12, r_hip=-26 * k, r_knee=68, r_abd=2, r_sh=25, l_sh=10,
                r_shabd=40, l_shabd=70, r_el=60, l_el=40, yaw=y0, twist=-16, fwd=-.12 * k, air=.02 * v.get("hop", 1))
    return reach, pull

def drag_take(v):
    p = approach(v.get("app", "jog"))
    if v.get("fake"):    # shapes to strike first
        p += [(2, dict(lean=4, l_hip=20, l_knee=30, r_hip=-50, r_knee=100, l_shabd=70, r_shabd=40, twist=-20, head=12))]
    p += [(2, plant(v.get("lean", 6), v.get("low", 40), yaw=v.get("yaw0", 0)))]
    reach, pull = drag_moves(v)
    for i in range(v.get("reps", 1)):
        p += [(2, reach), (2, pull)]
        if i + 1 < v.get("reps", 1): p += [(1, add(plant(v.get("lean", 6), v.get("low", 40)), fwd=-.12 * (i + 1)))]
    f0 = -.12 * v.get("k", 1.0) * v.get("reps", 1)
    ex = v["exit"]; y = ex.get("yaw", 0); sp = ex.get("spin", 0)
    if ex["kind"] == "turn":     # pivots on the left foot, right foot pushes off the other way
        p += [(2, dict(lean=8, l_hip=10, l_knee=45, r_hip=10, r_knee=60, r_abd=ex.get("abd", 0), r_shabd=55, l_shabd=55,
                       r_el=60, l_el=60, yaw=y * .5, twist=20 if y > 0 else -20, fwd=f0))]
        p += [(2, dict(lean=14, l_hip=-15, l_knee=35, r_hip=40, r_knee=55, r_sh=-35, l_sh=35, r_el=85, l_el=85, yaw=y, fwd=f0))]
        p += away(y + sp, 18, ex.get("steps", 1), "l")
    elif ex["kind"] == "behind":  # pulls back then knocks it behind the standing leg with the inside of the right boot
        p += [(2, dict(lean=6, l_hip=6, l_knee=40, r_hip=-6, r_knee=60, r_abd=-28, twist=-22, r_shabd=40, l_shabd=65, yaw=-20, fwd=f0)),
              (2, dict(lean=10, l_hip=-10, l_knee=40, r_hip=30, r_knee=40, r_abd=-20, twist=-10, yaw=-75, r_shabd=40, l_shabd=50, fwd=f0))]
        p += away(-90, 18, ex.get("steps", 1), "r")
    elif ex["kind"] == "v":       # V-move: back, then forward and wide with the inside/outside of the same foot
        p += [(2, dict(lean=12, l_hip=4, l_knee=42, r_hip=30, r_knee=30, r_abd=ex.get("abd", 22), twist=12, yaw=y * .5, r_shabd=40, l_shabd=60, fwd=f0))]
        p += away(y, 18, ex.get("steps", 2), "r")
    elif ex["kind"] == "stop":    # shields, upright, left arm out
        p += [(2, dict(lean=4, head=6, l_hip=6, l_knee=25, r_hip=4, r_knee=25, r_abd=8, l_shabd=80, l_sh=25, l_el=20,
                       r_shabd=35, r_el=50, yaw=ex.get("yaw", 0), fwd=f0)), (2, dict(lean=6, head=8, l_knee=22, r_knee=22,
                       r_abd=10, l_abd=6, l_shabd=78, l_sh=30, l_el=20, r_shabd=35, r_el=55, yaw=ex.get("yaw", 0), fwd=f0))]
    elif ex["kind"] == "roulette":
        for a in (.25, .5, .75, 1.0):
            leg = a in (.25, .75)
            p += [(1, dict(lean=6, l_knee=40, r_knee=40, r_hip=(-10 if leg else 25), l_hip=(25 if leg else -10),
                           r_shabd=55, l_shabd=55, r_el=60, l_el=60, yaw=y * a, fwd=f0))]
        p += away(0, 16, 1, "r")
    return seq(p, 15)

DRAG = [
 ("drag-back and turn away", W(app="jog", exit=dict(kind="turn", yaw=170, steps=1)),
  "a drag-back turn: plants his left foot, lifts his right foot forward with the sole down and the toes up, pulls the "
  "right sole back along the grass, hops back on the left foot, pivots all the way round and jogs off the other way"),
 ("pull back and stop", W(app="jog", exit=dict(kind="stop")),
  "jogging, plants the left foot, reaches the right foot forward with the sole down, drags the right sole back towards "
  "himself along the grass, then stands tall and side-on with his left arm held out wide"),
 ("drag-back behind the leg (L-turn)", W(app="jog", exit=dict(kind="behind", steps=1)),
  "an L-turn: plants the left foot, the right sole pulls back along the grass, then the inside of the right boot sweeps "
  "across behind his standing leg and he turns ninety degrees to his left and runs"),
 ("V-move forward and wide", W(app="jog", exit=dict(kind="v", yaw=45, abd=25, steps=2)),
  "a V-move: right sole reaches forward and drags back, then the right foot pushes forward and out wide and he "
  "accelerates away diagonally"),
 ("double drag-back", W(app="walk", reps=2, k=.8, exit=dict(kind="v", yaw=20, abd=10, steps=1)),
  "two quick drag-backs in a row: the right sole reaches forward and pulls back along the grass twice, small hops on the "
  "left foot, then pushes forward again"),
 ("fake strike then drag", W(app="jog", fake=1, exit=dict(kind="turn", yaw=170, steps=1)),
  "shapes to strike with a big backswing of the right leg, stops, puts the right sole down in front and drags back, "
  "pivots round and goes the other way"),
 ("standing drag and spin", W(app="stand", low=30, exit=dict(kind="turn", yaw=180, steps=1)),
  "standing still, lifts the right foot forward with the sole down, pulls the foot back sharply across the grass, spins on "
  "the left foot and jogs away the other way"),
 ("sprint, slam on, drag back", W(app="run", lean=4, low=50, k=1.2, hop=2, exit=dict(kind="turn", yaw=170, steps=1)),
  "sprinting, brakes hard with a long left plant, the right sole stamps down in front and rips back, he hops back, "
  "turns and sprints the other way"),
 ("crouched shielding drag", W(app="jog", low=58, lean=16, exit=dict(kind="turn", yaw=130, steps=1)),
  "crouched low with knees well bent and left arm out to hold off a defender, drags the right sole back, turns his back "
  "and moves away"),
 ("Marseille roulette", W(app="jog", exit=dict(kind="roulette", yaw=-360)),
  "a roulette spin: right sole drags back, he spins all the way round on the spot, the left sole drags across, and he "
  "carries on forward"),
 ("drag and cut inside", W(app="jog", exit=dict(kind="v", yaw=-80, abd=-25, steps=2)),
  "drags the right sole back along the grass, then sweeps the inside of the right boot across his body and darts off to "
  "his left"),
 ("drag and hop back", W(app="jog", hop=3, k=1.1, exit=dict(kind="stop", yaw=-20)),
  "pulls the right sole back with a big backward hop on the left foot, landing balanced side-on, arms out"),
 ("lazy drag at walking pace", W(app="walk", low=28, lean=2, k=.9, exit=dict(kind="turn", yaw=150, steps=1)),
  "strolling, casually rolls the right sole back towards himself, turns his hips and walks away the other way, relaxed"),
 ("drag-back and outside push", W(app="jog", exit=dict(kind="v", yaw=60, abd=35, steps=2)),
  "drags back with the right sole, then the outside of the right boot pushes away to his right and he accelerates"),
 ("high-knee stamp drag", W(app="jog", k=1.35, low=45, exit=dict(kind="turn", yaw=170, steps=1)),
  "lifts the right knee high and stamps the sole down in front, pulls the foot right back under himself, swivels and goes "
  "back the way he came"),
 ("drag-back at speed, quarter turn", W(app="run", lean=8, low=48, exit=dict(kind="turn", yaw=95, steps=2)),
  "running at speed, plants, drags back with the right sole, turns ninety degrees to his right and sprints off"),
]

def cut_take(v):
    p = approach(v.get("app", "run"))
    if v.get("app") == "run": p += [(2, run("l", 16))]
    fk_ = v.get("fake")
    if fk_: p += [(2, dict(lean=2, l_hip=22, l_knee=32, r_hip=-58 * fk_, r_knee=105, l_shabd=75, r_shabd=40, twist=-22, head=12))]
    p += [(2, plant(v.get("lean", 6), v.get("low", 45), k=v.get("k", 1.0)))]
    kind = v["kind"]; y = v["yaw"]; k = v.get("k", 1.0)
    if kind == "inside":       # inside of the right boot sweeps across the body, hips swing left
        p += [(2, dict(lean=10, head=10, l_hip=10, l_knee=48, r_hip=28, r_knee=40, r_abd=-30 * k, twist=-25, yaw=y * .3, r_shabd=35, l_shabd=70, r_el=60, l_el=40)),
              (2, dict(lean=16, l_hip=-5, l_knee=50, r_hip=20, r_knee=50, r_abd=-14, twist=-10, yaw=y * .8, roll=-8, r_shabd=40, l_shabd=55))]
    if kind == "outside":      # outside of the right boot pushes out to his right, body leans right
        p += [(2, dict(lean=10, head=10, l_hip=10, l_knee=45, r_hip=25, r_knee=35, r_abd=30 * k, twist=22, yaw=y * .3, roll=8, r_shabd=40, l_shabd=70)),
              (2, dict(lean=16, l_hip=-10, l_knee=45, r_hip=35, r_knee=50, r_abd=12, twist=8, yaw=y * .8, roll=12, r_shabd=35, l_shabd=60))]
    if kind == "cruyff":       # fake, then the inside of the right boot drags it behind the standing leg; turns back
        p += [(2, dict(lean=6, head=10, l_hip=14, l_knee=50, r_hip=-20, r_knee=70, r_abd=-35, twist=-30, yaw=-40, r_shabd=40, l_shabd=70)),
              (2, dict(lean=12, l_hip=-5, l_knee=45, r_hip=25, r_knee=45, r_abd=-10, twist=-15, yaw=-120, r_shabd=45, l_shabd=55)),
              (2, dict(lean=14, l_hip=30, l_knee=40, r_hip=-10, r_knee=50, yaw=-170, r_shabd=40, l_shabd=45))]
    if kind == "chop":         # right foot reaches in front of the left and slices across, a big lunge
        p += [(2, dict(lean=14, head=10, l_hip=30, l_knee=70, r_hip=35, r_knee=60, r_abd=-40 * k, twist=-30, yaw=y * .4, roll=-6, r_shabd=50, l_shabd=75)),
              (2, dict(lean=20, l_hip=0, l_knee=60, r_hip=10, r_knee=60, r_abd=-15, twist=-10, yaw=y * .85, roll=-10, r_shabd=40, l_shabd=60))]
    if kind == "hook":         # outside of the right boot hooks it back behind, pivot outward
        p += [(2, dict(lean=6, head=10, l_hip=14, l_knee=50, r_hip=-10, r_knee=75, r_abd=30, twist=25, yaw=y * .4, roll=8, r_shabd=40, l_shabd=75)),
              (2, dict(lean=12, l_hip=-5, l_knee=45, r_hip=25, r_knee=45, r_abd=15, twist=10, yaw=y * .85, roll=6, r_shabd=40, l_shabd=55))]
    if v.get("double"):        # shapes inside, then goes outside
        p += [(2, dict(lean=12, l_knee=45, r_hip=25, r_knee=35, r_abd=30, twist=22, yaw=-y * .2, roll=10, r_shabd=40, l_shabd=70))]
        y = -y
    p += away(y, 18, v.get("steps", 2), "r" if kind != "cruyff" else "r")
    return seq(p, 15)

CUT = [
 ("inside cut at pace", W(app="run", kind="inside", yaw=-75),
  "running, a long braking step with the left foot, hips sink, then the inside of the right boot sweeps across in front "
  "of his body and he swerves sharply away to his left"),
 ("outside cut at pace", W(app="run", kind="outside", yaw=70),
  "running, plants the left foot, then flicks the outside of the right boot out to the right, leans over and bursts away "
  "to his right"),
 ("Cruyff turn", W(app="jog", kind="cruyff", fake=1, yaw=-170),
  "a Cruyff turn: shapes to strike with a big right-leg backswing, instead the inside of the right boot drags back "
  "behind the standing left leg, he swivels round and goes back the way he came"),
 ("fake strike, inside cut", W(app="run", kind="inside", fake=1, yaw=-80, low=50),
  "a big fake strike with the right leg swinging back, holds back, then cuts across with the inside of the right boot and "
  "accelerates away to his left"),
 ("fake cross, outside hook", W(app="run", kind="hook", fake=1.1, yaw=110),
  "winds up the right leg as if to whip in a cross, instead hooks back with the outside of the right boot and turns away "
  "to his right"),
 ("deep chop", W(app="run", kind="chop", yaw=-110, low=62, k=1.2, lean=12),
  "a deep chop: drops very low, the right foot reaches across in front of the left and slices back, a big lunge, and "
  "he spins off to his left"),
 ("quick inside nudge", W(app="jog", kind="inside", yaw=-45, k=.7, low=35),
  "jogging, a small quick nudge across with the inside of the right foot, a sharp sidestep and away"),
 ("outside flick and go", W(app="jog", kind="outside", yaw=45, k=.8, low=35, steps=3),
  "a quick little flick with the outside of the right boot and he skips away diagonally to his right"),
 ("inside then outside", W(app="run", kind="inside", double=1, yaw=-60),
  "shapes to cut inside with the right boot, body swaying left, then snaps the outside of the right boot the other way "
  "and goes right"),
 ("standing cut", W(app="stand", kind="inside", yaw=-90, low=40),
  "standing still, a sudden sharp cut across with the inside of the right boot, pivots ninety degrees and runs"),
 ("walk-in Cruyff", W(app="walk", kind="cruyff", fake=.8, yaw=-170, low=38),
  "walking in, a slow, teasing fake strike, then the inside of the right boot drags behind the left leg and he turns "
  "back calmly"),
 ("hard outside hook back", W(app="run", kind="hook", yaw=150, low=55, lean=4),
  "sprinting, slams on the brakes, hooks back hard with the outside of the right boot and wheels away to his right"),
 ("chop at full sprint", W(app="run", kind="chop", yaw=-80, lean=10),
  "a chop at full sprint: right foot slices across in front of the planted left, body dips, and away to his left"),
 ("feint step inside cut", W(app="jog", kind="inside", yaw=-70, lean=12, low=48, k=1.2),
  "dips his shoulder right, then hips swing hard left as the inside of the right boot cuts across, arms out for balance"),
 ("big lean outside cut", W(app="run", kind="outside", yaw=85, k=1.3, lean=10, low=52),
  "a big leaning outside cut: plants, leans right over the right foot, outside of the boot pushes wide and he explodes "
  "away to his right"),
 ("fake strike, Cruyff at pace", W(app="run", kind="cruyff", fake=1.2, yaw=-170, low=48),
  "running in to strike, right leg swings back big, then drags back behind the standing leg in a Cruyff turn and races "
  "back the other way"),
]

# ---------------------------------------------------------------- goalkeeper
SETK = RK
def gk_high(v):
    """take-off off the right foot (power leg), left knee driven up, both arms to full stretch at the top of the jump
    with the gloves slightly in front of his head, then pulled down into his chest on the way down"""
    h, app, up, side = v["h"], v.get("app", "step"), v.get("up", 168), v.get("side", 0)
    two = v.get("two")
    p = [(0, SETK)]
    if app == "step": p += [(2, dict(lean=10, l_hip=24, l_knee=28, r_hip=-8, r_knee=34, r_sh=10, l_sh=-10, r_el=40, l_el=40))]
    if app == "run": p += [(2, dict(lean=12, l_hip=32, l_knee=20, r_hip=-25, r_knee=60, r_sh=30, l_sh=-30, r_el=80, l_el=80)),
                           (2, dict(lean=12, r_hip=32, r_knee=20, l_hip=-25, l_knee=60, l_sh=30, r_sh=-30, r_el=80, l_el=80, air=.03))]
    if app == "back": p += [(2, dict(lean=-4, r_hip=-15, r_knee=30, l_hip=15, l_knee=35, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=-.12)),
                            (2, dict(lean=-6, l_hip=-15, l_knee=30, r_hip=15, r_knee=35, r_sh=20, l_sh=20, r_el=60, l_el=60, fwd=-.24))]
    if app == "cross": p += [(2, dict(lean=6, side=.1, l_hip=20, l_abd=-15, l_knee=30, r_knee=30, r_sh=20, l_sh=20, r_el=50, l_el=50)),
                             (2, dict(lean=6, side=.22, r_abd=12, r_knee=30, l_knee=25, r_sh=20, l_sh=20, r_el=50, l_el=50))]
    f = -.24 if app == "back" else 0; sd = .22 if app == "cross" else 0
    # penultimate: right foot plants a little ahead, hips drop, arms swing down and back
    p += [(2, dict(lean=16, r_hip=40, r_knee=60, l_hip=-10, l_knee=45, r_sh=-35, l_sh=-35, r_el=20, l_el=20, fwd=f, side=sd) if not two else
              dict(lean=24, r_hip=55, r_knee=90, l_hip=55, l_knee=90, r_sh=-40, l_sh=-40, r_el=20, l_el=20, fwd=f, side=sd))]
    top = dict(r_hip=4, r_knee=18, l_hip=92, l_knee=100) if not two else dict(r_hip=40, r_knee=70, l_hip=40, l_knee=70)
    lb = v.get("lb", 0)
    p += [(1, dict(top, lean=6, air=h * .5, r_sh=120, l_sh=120, r_el=25, l_el=25, head=-15, fwd=f, side=sd)),
          (2, dict(top, lean=lb, air=h, r_sh=up, l_sh=up, r_el=12, l_el=12, r_shabd=6 + side * 25, l_shabd=6 - side * 25, head=-30, roll=side * 12, fwd=f, side=sd)),
          (1, dict(top, lean=lb, air=h * .92, r_sh=up - 15, l_sh=up - 15, r_el=40, l_el=40, head=-25, roll=side * 9, fwd=f, side=sd)),
          (2, dict(lean=8, air=h * .4, r_hip=12, r_knee=25, l_hip=45, l_knee=60, r_sh=60, l_sh=60, r_el=115, l_el=115, head=-5, fwd=f, side=sd))]
    end = v.get("end", "crouch")
    if end == "crouch": p += [(2, dict(lean=24, r_hip=50, r_knee=75, l_hip=40, l_knee=68, r_sh=35, l_sh=35, r_el=135, l_el=135, fwd=f, side=sd)),
                              (2, dict(lean=10, r_hip=14, r_knee=20, l_hip=12, l_knee=18, r_sh=30, l_sh=30, r_el=130, l_el=130, fwd=f, side=sd))]
    if end == "knee": p += [(2, dict(lean=18, l_hip=60, l_knee=90, r_hip=-10, r_knee=110, r_sh=30, l_sh=30, r_el=135, l_el=135, free=1, fwd=f, side=sd)),
                            (2, dict(lean=12, l_hip=70, l_knee=95, r_hip=-15, r_knee=115, r_sh=25, l_sh=25, r_el=140, l_el=140, free=1, fwd=f, side=sd))]
    if end == "back": p += [(2, dict(lean=-25, r_hip=40, r_knee=60, l_hip=40, l_knee=60, r_sh=30, l_sh=30, r_el=135, l_el=135, free=1, fwd=f)),
                            (2, dict(lean=-75, pitch=-10, r_hip=70, r_knee=60, l_hip=70, l_knee=60, r_sh=20, l_sh=20, r_el=140, l_el=140, free=1, fwd=f))]
    if end == "stand": p += [(3, dict(lean=4, r_sh=30, l_sh=30, r_el=130, l_el=130, fwd=f, side=sd))]
    if end == "step": p += [(2, dict(lean=10, r_hip=20, r_knee=20, l_hip=-10, l_knee=25, r_sh=30, l_sh=30, r_el=130, l_el=130, fwd=f + .1, side=sd)),
                            (2, dict(lean=8, l_hip=20, l_knee=20, r_hip=-10, r_knee=25, r_sh=28, l_sh=28, r_el=132, l_el=132, fwd=f + .2, side=sd))]
    return seq(p, 15)

ARMSUP = ("both arms stretched straight up at full reach, gloves together just in front of his head, palms forward, "
          "thumbs touching, then pulls both arms down and folds them into his chest")
GK_HIGH = [
 ("step in, knee up", W(h=.3, app="step"), "goalkeeper rising high: steps in, springs off his right foot and drives his left knee up high, " + ARMSUP + ", lands and crouches"),
 ("run off the line", W(h=.36, app="run", lb=6), "goalkeeper charges two strides off his line, leaps off the right foot with the left knee up, " + ARMSUP + ", lands and crouches"),
 ("back-pedal and rise", W(h=.3, app="back", lb=-8), "goalkeeper back-pedals two steps, springs up off the right foot with the left knee raised, leaning back slightly, " + ARMSUP + ", lands"),
 ("crossover and leap", W(h=.32, app="cross"), "goalkeeper side-steps across his goal, plants and leaps off the right foot, left knee up, " + ARMSUP + ", lands and crouches"),
 ("two-foot spring", W(h=.26, app="none", two=1), "goalkeeper dips and springs straight up off both feet, " + ARMSUP + ", lands softly on both feet"),
 ("stretch to his right", W(h=.3, app="step", side=1), "goalkeeper leaps off the right foot, left knee up, body stretching up and to his right, both arms reaching high to that side, then pulls them into his chest, lands"),
 ("land on one knee", W(h=.3, app="step", end="knee"), "goalkeeper leaps off the right foot with the left knee up, " + ARMSUP + ", lands and drops onto one knee, arms folded to his chest"),
 ("fall back after", W(h=.3, app="back", end="back", lb=-12), "goalkeeper back-pedals, leaps backwards high, " + ARMSUP + ", lands and falls back onto the grass, arms hugging his chest"),
 ("chest-high pluck", W(h=.16, app="step", up=135), "goalkeeper a small hop, arms forward and up at head height, gloves together, then pulls them into his chest"),
 ("tall vertical, land tall", W(h=.34, app="none", two=1, up=176, end="stand"), "goalkeeper jumps straight up tall off both feet, " + ARMSUP + ", lands standing tall"),
 ("run off the line, land and step", W(h=.34, app="run", end="step"), "goalkeeper attacks off his line, leaps off the right foot with the left knee up, " + ARMSUP + ", lands and takes two steps forward"),
 ("stretch slightly left", W(h=.28, app="step", side=-.7), "goalkeeper leaps off the right foot, left knee up, both arms reaching up and slightly to his left, then into his chest, lands"),
 ("big crossover, high leap", W(h=.38, app="cross", lb=4), "goalkeeper skips across, then a huge leap off the right foot, left knee driven high, " + ARMSUP + ", lands and crouches"),
 ("short step, two-foot", W(h=.24, app="step", two=1, end="stand"), "goalkeeper a short step forward, then up off both feet, " + ARMSUP + ", lands upright"),
]

def gk_tip(v):
    """drop step back with the right foot (hips open), crossover, take-off off the right foot, left knee up, arched back,
    the right hand flicks up and back over his head, then lands back on his feet or falls back onto the grass"""
    h, back, arm = v["h"], v["back"], v.get("arm", "one")
    p = [(0, SETK)]
    f = 0
    if v.get("drop", 1):
        f -= .14; p += [(2, dict(lean=0, yaw=25, r_hip=-20, r_knee=35, l_hip=20, l_knee=40, r_sh=25, l_sh=25, r_el=50, l_el=50, fwd=f))]
    for i in range(v.get("cross", 1)):
        f -= .16; p += [(2, dict(lean=-2, yaw=30, l_hip=-18, l_abd=-12, l_knee=40, r_hip=15, r_knee=40, r_sh=25, l_sh=25, r_el=50, l_el=50, fwd=f))]
    p += [(2, dict(lean=-8, yaw=20, r_hip=15, r_knee=55, l_hip=35, l_knee=60, r_sh=-25, l_sh=5, r_el=40, l_el=40, fwd=f))]
    a = {"one": dict(r_sh=190 + back * .35, r_el=10, l_sh=70, l_el=50, r_shabd=10),
         "two": dict(r_sh=185 + back * .3, l_sh=180 + back * .3, r_el=10, l_el=10),
         "palm": dict(r_sh=172, r_el=35, l_sh=50, l_el=60, r_shabd=18),
         "far": dict(r_sh=60, r_el=50, l_sh=192 + back * .35, l_el=10, l_shabd=10)}[arm]
    p += [(2, dict(a, lean=-back * .6, air=h * .75, r_hip=6, r_knee=15, l_hip=70, l_knee=85, head=-30, yaw=10, fwd=f)),
          (1, dict(a, lean=-back, air=h, r_hip=0, r_knee=15, l_hip=62, l_knee=90, head=-40, yaw=5, fwd=f - .04)),
          (1, dict(a, lean=-back * 1.05, air=h * .9, r_hip=-4, r_knee=20, l_hip=55, l_knee=80, head=-35, fwd=f - .06, r_el=a.get("r_el", 10) + 20))]
    end = v.get("end", "land"); f -= .06
    if end == "land": p += [(2, dict(lean=-back * .5, air=h * .35, r_hip=10, r_knee=35, l_hip=40, l_knee=60, r_sh=130, r_el=40, l_sh=60, l_el=50, head=-15, fwd=f)),
                            (2, dict(lean=-4, r_hip=-12, r_knee=40, l_hip=25, l_knee=50, r_sh=45, l_sh=35, r_el=50, l_el=50, fwd=f - .06)),
                            (2, add(SETK, fwd=f - .06))]
    if end == "fall": p += [(2, dict(lean=-45, air=h * .3, r_hip=35, r_knee=45, l_hip=60, l_knee=70, r_sh=130, l_sh=70, r_el=40, free=1, fwd=f)),
                            (3, dict(lean=-82, r_hip=60, r_knee=55, l_hip=70, l_knee=70, r_sh=150, l_sh=100, r_el=40, l_el=60, free=1, fwd=f - .1))]
    if end == "side": p += [(2, dict(lean=-30, roll=30, air=h * .3, r_hip=30, r_knee=40, l_hip=50, l_knee=60, r_sh=140, l_sh=70, free=1, fwd=f)),
                            (3, dict(lean=-40, roll=85, r_hip=45, r_knee=70, l_hip=50, l_knee=75, r_sh=110, l_sh=60, r_el=60, l_el=80, free=1, fwd=f - .08))]
    return seq(p, 15)

TIPW = "goalkeeper tipping over the bar: "
GK_TIP = [
 ("drop step, fingertips, land", W(h=.26, back=26), TIPW + "a drop step back with the right foot, a crossover step, springs backwards off the right foot with the left knee up, arches back and flicks the fingertips of his right glove up over his head, lands and steadies"),
 ("arch and fall back", W(h=.3, back=36, end="fall"), TIPW + "drop step, crossover, a big arching leap backwards, right arm reaching up and back over his head, falls back onto the grass"),
 ("two-hand push over", W(h=.24, back=22, arm="two"), TIPW + "steps back and leaps, both palms pushing up over his head, lands on his feet"),
 ("palm flick, short leap", W(h=.18, back=14, arm="palm", cross=0), TIPW + "a quick drop step and a short spring, the right palm flicks upwards above his head, lands"),
 ("long back-pedal", W(h=.26, back=26, cross=2), TIPW + "a drop step and two crossover steps back towards his goal, then springs up and back, right arm stretched over his head, lands"),
 ("standing reach", W(h=.12, back=12, drop=0, cross=0), TIPW + "barely leaves the ground, rises onto his toes and stretches his right arm straight up, fingertips flicking"),
 ("huge arch, crash down", W(h=.38, back=44, end="fall", cross=2), TIPW + "a huge arching backwards leap, right arm at full stretch above and behind his head, crashes down on his back"),
 ("twist and land on side", W(h=.3, back=30, end="side"), TIPW + "drop step, leaps back, right arm reaching up and back, twists in the air and lands on his side on the grass"),
 ("far-hand stretch", W(h=.28, back=26, arm="far"), TIPW + "drop step, crossover, leaps back off the right foot and reaches across with the far left arm at full stretch over his head, lands"),
 ("two hands, fall back", W(h=.3, back=34, arm="two", end="fall"), TIPW + "leaps backwards, both arms straight up pushing over his head, falls back onto the grass"),
 ("quick reaction spring", W(h=.22, back=20, cross=0), TIPW + "a sharp drop step and an instant spring backwards, right fingertips flicking up, lands balanced"),
 ("palm push, fall to side", W(h=.26, back=28, arm="palm", end="side"), TIPW + "steps back and leaps, the heel of the right palm pushing up, lands on his side"),
 ("two crossovers, big arch", W(h=.34, back=38, cross=2), TIPW + "two quick crossover steps back, then a big arching leap, right arm high over his head, lands on his feet"),
 ("short hop, two hands", W(h=.16, back=14, arm="two", cross=0), TIPW + "a short backwards hop, both hands pushing straight up, lands"),
]

def gk_dive(v):
    """set -> one big power step with the RIGHT foot to his right -> load on it -> drive off it, left knee up, arms swing up
    -> full flight -> hands to the target -> hip lands first, then side and shoulder -> arms pull into the chest -> stays
    down. 27 frames (two chained jobs); the split frame (12) is the take-off."""
    h, L = v["h"], v.get("roll", 80); arms = v.get("arms", "full"); st = v.get("step", 1.0)
    p = [(0, SETK)]
    pre = v.get("pre")
    if pre == "shuffle": p += [(2, dict(SETK, side=.08, r_abd=14)), (2, dict(SETK, side=.12, l_abd=6))]
    if pre == "hop": p += [(2, dict(SETK, air=.05, r_knee=40, l_knee=40)), (2, SETK)]
    if pre == "cross": p += [(2, dict(SETK, side=.1, l_abd=-18, l_hip=50, r_abd=8))]
    s0 = {"shuffle": .12, "cross": .1}.get(pre, 0)
    # the power step: right foot steps out wide to his right, toes turned out
    p += [(3, dict(lean=12, side=s0 + .12 * st, r_abd=28 * st, r_hip=30, r_knee=45, l_hip=30, l_knee=55, r_sh=40, l_sh=40, r_el=55, l_el=55, roll=4))]
    # load: drops onto the right leg, weight over it, arms down
    p += [(2, dict(lean=18, side=s0 + .2 * st, r_abd=26 * st, r_hip=55, r_knee=88, l_hip=40, l_knee=60, l_abd=-6,
                   r_sh=10, l_sh=20, r_el=40, l_el=40, roll=12, head=-4))]
    reach = {"full": dict(r_sh=165, l_sh=158, r_shabd=30, l_shabd=18, r_el=8, l_el=12),
             "low": dict(r_sh=110, l_sh=100, r_shabd=55, l_shabd=30, r_el=10, l_el=15),
             "top": dict(r_sh=170, l_sh=120, r_shabd=25, l_shabd=10, r_el=8, l_el=40),
             "chest": dict(r_sh=90, l_sh=85, r_el=80, l_el=80, r_shabd=30, l_shabd=12),
             "parry": dict(r_sh=150, l_sh=95, r_shabd=45, l_shabd=20, r_el=4, l_el=60),
             "parry2": dict(r_sh=150, l_sh=145, r_shabd=45, l_shabd=35, r_el=4, l_el=6),
             "tip": dict(r_sh=178, l_sh=110, r_shabd=22, l_shabd=10, r_el=4, l_el=50)}[arms]
    # drive: right leg extends, left knee up, arms swing up to the target (take-off = split frame)
    p += [(2, dict(lean=12, side=s0 + .24 * st, r_hip=-5, r_knee=10, r_abd=20, l_hip=70, l_knee=80, r_sh=120, l_sh=110,
                   r_el=20, l_el=25, roll=L * .35, air=h * .3, free=1, head=-10))]
    p += [(3, dict(reach, roll=L * .8, air=h, free=1, r_hip=0, r_knee=10, l_hip=25, l_knee=35, side=s0 + .5, head=-6)),
          (2, dict(reach, roll=L, air=h * .85, free=1, r_hip=5, r_knee=15, l_hip=25, l_knee=40, side=s0 + .7)),
          (2, dict(reach, roll=L + 4, air=h * .35, free=1, r_hip=10, r_knee=20, l_hip=30, l_knee=45, side=s0 + .8, r_sh=reach["r_sh"] - 30, l_sh=reach["l_sh"] - 30)),
          (2, dict(roll=90, air=0, free=1, r_hip=25, r_knee=35, l_hip=35, l_knee=55, r_sh=95, l_sh=90, r_el=60, l_el=60, side=s0 + .85))]
    end = v.get("end", "curl")
    if end == "curl": p += [(3, dict(roll=90, free=1, r_hip=55, r_knee=85, l_hip=50, l_knee=80, r_sh=45, l_sh=45, r_el=135, l_el=135, lean=25, side=s0 + .85)),
                            (3, dict(roll=90, free=1, r_hip=62, r_knee=95, l_hip=58, l_knee=92, r_sh=38, l_sh=38, r_el=140, l_el=140, lean=30, side=s0 + .85))]
    if end == "front": p += [(3, dict(roll=90, pitch=30, free=1, r_hip=25, r_knee=45, l_hip=20, l_knee=40, r_sh=60, l_sh=60, r_el=130, l_el=130, side=s0 + .9)),
                             (3, dict(roll=90, pitch=58, free=1, r_hip=15, r_knee=30, l_hip=15, l_knee=35, r_sh=55, l_sh=55, r_el=140, l_el=140, side=s0 + .95))]
    if end == "stretched": p += [(3, dict(roll=90, free=1, r_hip=15, r_knee=22, l_hip=22, l_knee=32, r_sh=140, l_sh=130, r_el=45, l_el=55, side=s0 + .85)),
                                 (3, dict(roll=90, free=1, r_hip=18, r_knee=25, l_hip=24, l_knee=36, r_sh=115, l_sh=105, r_el=75, l_el=85, side=s0 + .85))]
    if end == "push": p += [(3, dict(roll=90, free=1, r_hip=20, r_knee=30, l_hip=25, l_knee=40, r_sh=150, l_sh=100, r_shabd=50, r_el=10, l_el=70, side=s0 + .85)),
                            (3, dict(roll=90, free=1, r_hip=30, r_knee=50, l_hip=35, l_knee=55, r_sh=110, l_sh=80, r_el=40, l_el=90, side=s0 + .85))]
    if end == "knees": p += [(3, dict(roll=90, free=1, r_hip=80, r_knee=110, l_hip=75, l_knee=105, r_sh=40, l_sh=40, r_el=140, l_el=140, lean=40, side=s0 + .85)),
                             (3, dict(roll=88, free=1, r_hip=85, r_knee=115, l_hip=80, l_knee=110, r_sh=35, l_sh=35, r_el=145, l_el=145, lean=45, side=s0 + .85))]
    return seq(p, v.get("n", 27))

DIVEW = ("goalkeeper diving to his right: from a set stance he takes one big step out to the right with his right foot, "
         "sinks onto that leg, then drives off the right foot with the left knee lifting, ")
GK_DIVE = [
 ("power step, full flight, curl", W(h=.3), DIVEW + "flies sideways at full stretch with both arms reaching ahead and gloves together, lands on his hip and side, then curls up on the grass with his arms folded into his chest"),
 ("power step, low dive", W(h=.06, arms="low", roll=84), DIVEW + "drops low and dives along the grass, gloves reaching low ahead, lands on his side and curls up, arms into his chest"),
 ("power step, mid-height", W(h=.18), DIVEW + "dives at waist height with both arms stretched out, lands on his side and curls up on the grass, arms hugging his chest"),
 ("shuffle, step, big flight", W(h=.34, pre="shuffle"), "goalkeeper two quick shuffles to his right, then a big step with the right foot and drives off that foot into a long flying dive, arms at full stretch, lands on his side and curls up on the grass"),
 ("crossover, step, dive", W(h=.3, pre="cross", step=1.1), "goalkeeper a crossover step to his right, then a big right-foot step and a full-stretch dive, lands on his side and stays down curled up"),
 ("step, dive, roll onto front", W(h=.22, end="front"), DIVEW + "dives with both arms stretched out, lands on his side and rolls over onto his front, lying face down with arms tucked under his chest"),
 ("step, dive, stays stretched", W(h=.26, end="stretched"), DIVEW + "flies at full stretch, lands on his side and stays stretched out on the grass, arms still reaching ahead"),
 ("top-hand lead", W(h=.32, arms="top"), DIVEW + "leads with the top right arm at full stretch above his head, lands on his side and curls up, arms into his chest"),
 ("hop set, step, dive", W(h=.28, pre="hop"), "goalkeeper a little set hop, then one big step with the right foot to his right and a flying dive, both arms reaching, lands on his side and curls up on the grass"),
 ("short step, smother", W(h=.04, arms="chest", roll=86, step=.7), DIVEW + "collapses sideways low with his arms folding into his chest, lands on his side and curls up on the grass"),
 ("huge step, arching flight", W(h=.38, step=1.3, roll=74), DIVEW + "a huge launch, body arching through the air at full stretch, lands on his side and curls up, staying down"),
 ("step, dive, knees tucked", W(h=.2, end="knees"), DIVEW + "dives at waist height, lands on his side and pulls both knees up to his chest, arms wrapped in, lying on the grass"),
 ("low step, low reach, front", W(h=.05, arms="low", end="front", roll=84), DIVEW + "dives low along the grass with gloves reaching ahead, then rolls onto his front and lies on the grass"),
 ("shuffle, mid dive, stretched", W(h=.18, pre="shuffle", end="stretched"), "goalkeeper shuffles right, a big right-foot step, then dives at waist height and lands stretched out on his side on the grass"),
]

# ---------------------------------------------------------------- more keeper actions (round 4 addition)
# 15-frame single jobs: a step with the right foot, the dive, landing on the grass
STEPD = "goalkeeper diving to his right: one quick step out with the right foot, drives off that foot, "
GK_LOW = [(nm, add(v, n=15), w) for nm, v, w in [
 ("step, low dive, curl", W(h=.05, arms="low", roll=84), STEPD + "dives low along the grass with both gloves reaching ahead, lands on his side and curls up with his arms into his chest"),
 ("step, skim the grass, stretched", W(h=.03, arms="low", roll=86, end="stretched"), STEPD + "skims low along the grass at full stretch, lands on his side and stays stretched out"),
 ("shuffle, low dive", W(h=.06, arms="low", pre="shuffle", roll=84), "goalkeeper shuffles right, one step with the right foot and a low dive along the grass, gloves reaching low ahead, lands on his side and curls up"),
 ("short step, scoop to the chest", W(h=.04, arms="chest", roll=86, step=.7), STEPD + "drops low sideways with arms folding into his chest, lands on his side, knees up"),
 ("step, low dive, roll to front", W(h=.05, arms="low", end="front", roll=84), STEPD + "low dive with gloves reaching ahead along the grass, then rolls onto his front and lies face down"),
 ("big step, long low dive", W(h=.07, arms="low", step=1.3, roll=82), STEPD + "a long low dive close to the grass, arms at full stretch, lands on his side and curls up"),
 ("step, low dive, knees tucked", W(h=.05, arms="low", end="knees", roll=84), STEPD + "low dive along the grass, lands on his side and pulls both knees up, arms wrapped in"),
 ("hop set, low dive", W(h=.05, arms="low", pre="hop", roll=84), "goalkeeper a set hop, a step with the right foot, then a low dive along the grass, lands on his side and curls up"),
 ("crossover, low dive", W(h=.06, arms="low", pre="cross", roll=84), "goalkeeper a crossover step to his right, then the right foot and a low dive, gloves reaching along the grass, lands on his side"),
 ("step, low dive, top arm reaching", W(h=.05, arms="top", roll=84, end="stretched"), STEPD + "low dive with the top arm reaching far ahead along the grass, lands stretched out on his side"),
 ("quick step, low reflex dive", W(h=.04, arms="low", roll=86, step=.8), STEPD + "a sharp quick low dive, gloves reaching down, lands on his side and curls up"),
 ("step, low dive, push to the side", W(h=.05, arms="parry", roll=84, end="push"), STEPD + "low dive with the right palm reaching ahead pushing outwards, lands on his side, arm still out"),
]]
GK_TOPC = [(nm, add(v, n=15), w) for nm, v, w in [
 ("step, top-corner two hands", W(h=.42, roll=68), STEPD + "launches up high towards the top corner, both arms at full stretch above his head, gloves together, lands on his side and curls up"),
 ("step, top-corner fingertips", W(h=.44, arms="tip", roll=66, end="stretched"), STEPD + "flies up high towards the top corner, the right arm stretched to the fingertips, lands on his side and stays stretched out"),
 ("big step, arching top-corner", W(h=.46, step=1.3, roll=64), STEPD + "a huge arching leap high to his right, both arms at full stretch above his head, crashes down onto his side and curls up"),
 ("shuffle, high dive", W(h=.4, pre="shuffle", roll=70), "goalkeeper shuffles right, a right-foot step, then flies high to the top corner, both arms reaching up, lands on his side and curls up"),
 ("crossover, high dive", W(h=.42, pre="cross", roll=68), "goalkeeper a crossover step, a right-foot step, then a high flying dive, arms at full stretch above his head, lands on his side"),
 ("step, top hand, curl", W(h=.42, arms="top", roll=68), STEPD + "flies high leading with the top right arm, lands on his side and curls up, arms into his chest"),
 ("step, high dive, roll to front", W(h=.38, roll=70, end="front"), STEPD + "dives high with both arms reaching up, lands on his side and rolls onto his front"),
 ("step, high fingertip flick", W(h=.4, arms="tip", roll=70), STEPD + "flies high, right fingertips flicking up at the top, lands on his side and curls up"),
 ("hop set, high dive", W(h=.4, pre="hop", roll=68), "goalkeeper a set hop, a right-foot step, then a high flying dive to the top corner, arms at full stretch, lands on his side"),
 ("step, high two hands, stretched", W(h=.42, roll=68, end="stretched"), STEPD + "flies high with both arms at full stretch, lands on his side and stays stretched out"),
 ("step, high dive, knees tucked", W(h=.4, roll=70, end="knees"), STEPD + "a high flying dive, arms at full stretch, lands on his side and pulls his knees up"),
 ("short step, steep high leap", W(h=.48, step=.8, roll=58), STEPD + "a steep spring almost straight up and to his right, both arms reaching high, falls onto his side and curls up"),
]]
GK_PARRY = [(nm, add(v, n=15), w) for nm, v, w in [
 ("one strong hand, mid-height", W(h=.2, arms="parry", end="push"), STEPD + "dives at waist height with a stiff right arm and firm wrist, the palm pushing outwards and wide, lands on his side, arm still out"),
 ("two strong hands", W(h=.22, arms="parry2", end="push"), STEPD + "dives with both arms stiff and palms angled out, pushing hard outwards, lands on his side"),
 ("low firm-palm push", W(h=.05, arms="parry", roll=84, end="push"), STEPD + "low dive, stiff right arm and firm palm pushing outwards along the grass, lands on his side"),
 ("high one-hand push", W(h=.38, arms="parry", roll=70, end="push"), STEPD + "flies high, right arm locked straight, palm pushing up and out, lands on his side"),
 ("shuffle, palm push", W(h=.2, arms="parry", pre="shuffle", end="push"), "goalkeeper shuffles right, a right-foot step, dives with a stiff right arm pushing the palm outwards, lands on his side"),
 ("big step, full-stretch push", W(h=.26, arms="parry", step=1.3, end="push"), STEPD + "a big full-stretch dive, right palm shoving outwards at the end of a straight arm, lands on his side"),
 ("two hands, curl", W(h=.2, arms="parry2", end="curl"), STEPD + "dives with both stiff arms pushing outwards, lands on his side and curls up"),
 ("quick reflex push", W(h=.14, arms="parry", step=.7, end="push"), STEPD + "a sharp reflex dive, right palm snapping outwards, lands on his side"),
 ("crossover, strong hands", W(h=.24, arms="parry2", pre="cross", end="push"), "goalkeeper a crossover step, a right-foot step, dives with both palms pushing hard outwards, lands on his side"),
 ("push, roll to front", W(h=.2, arms="parry", end="front"), STEPD + "dives with a stiff right arm pushing outwards, lands on his side and rolls onto his front"),
 ("high two-hand push", W(h=.36, arms="parry2", roll=70, end="push"), STEPD + "flies high, both arms straight, palms pushing up and out, lands on his side"),
 ("low push, knees up", W(h=.06, arms="parry", roll=84, end="knees"), STEPD + "low dive with a firm right palm pushing outwards, lands on his side and pulls his knees up"),
]]

def gk_punch(v):
    """take-off off the right foot, left knee up (protection), fists drawn back to the chest, then punched up and out
    through the target with locked arms; two fists together or one (the right, or the far left across the body)"""
    fists = v.get("fists", "two")
    q = gk_high(dict(h=v["h"], app=v.get("app", "step"), end=v.get("end", "crouch"), two=v.get("two"), up=150))
    top = max(range(len(q)), key=lambda i: q[i].get("air", 0))
    for i, f in enumerate(q):
        if i < top - 2: continue
        if i < top: f.update(r_sh=55, l_sh=55, r_el=140, l_el=140, r_shabd=20, l_shabd=20)
        elif i <= top + 1:
            a = v.get("ang", 150 if fists == "two" else 155)
            if fists == "two": f.update(r_sh=a, l_sh=a, r_el=4, l_el=4, r_shabd=8, l_shabd=8)
            elif fists == "right": f.update(r_sh=a, r_el=4, r_shabd=10, l_sh=60, l_el=120, l_shabd=30)
            else: f.update(l_sh=a, l_el=4, l_shabd=-10, r_sh=60, r_el=120, r_shabd=30, twist=-20)
    return q

PUNCHW = "goalkeeper punching clear: "
GK_PUNCH = [
 ("two fists, step in", W(h=.3, app="step"), PUNCHW + "steps in, springs off the right foot with the left knee up, fists drawn back to his chest then both fists together punch up and out with locked arms, lands and crouches"),
 ("two fists, run off the line", W(h=.36, app="run"), PUNCHW + "charges off his line, leaps off the right foot, left knee up, both fists together drive up and forward, lands"),
 ("right fist, step in", W(h=.3, app="step", fists="right"), PUNCHW + "leaps off the right foot, left knee up, the right fist punches up and through with a straight arm, left arm guarding, lands"),
 ("far fist across", W(h=.3, app="cross", fists="left"), PUNCHW + "side-steps across, leaps, the far left fist punches across his body and up with a straight arm, lands"),
 ("two fists, two-foot spring", W(h=.26, app="none", two=1), PUNCHW + "springs up off both feet, both fists together punch straight up, lands on both feet"),
 ("two fists high and far", W(h=.34, app="step", ang=165), PUNCHW + "big leap off the right foot, left knee high, both fists punch straight up over his head, lands"),
 ("right fist, back-pedal", W(h=.3, app="back", fists="right", ang=165), PUNCHW + "back-pedals, leaps off the right foot, the right fist punches up and back over his head, lands"),
 ("two fists, land on a knee", W(h=.3, app="step", end="knee"), PUNCHW + "leaps off the right foot, both fists punch up and out, lands and drops onto one knee"),
 ("two fists, fall back", W(h=.3, app="back", end="back"), PUNCHW + "back-pedals, leaps, both fists punch up, lands falling back onto the grass"),
 ("right fist, run off the line", W(h=.36, app="run", fists="right"), PUNCHW + "attacks off his line, leaps off the right foot, right fist punches through with a straight arm, lands"),
 ("low two-fist jab", W(h=.16, app="step", ang=120), PUNCHW + "a short hop, both fists jab forward at head height with locked arms, lands"),
 ("two fists, land and step", W(h=.34, app="run", end="step"), PUNCHW + "leaps off the right foot with the left knee up, both fists punch up and out, lands and steps forward"),
]

def gk_smother(v):
    """1-v-1: closes down with quick steps, low and narrow, then spreads: down sideways at the feet (long barrier, hands
    leading, head behind them), a K-block (left knee down, right leg out wide), an X/star block, or headlong forward"""
    p = [(0, SETK)]; f = 0
    for i in range(v.get("steps", 2)):
        f += .1; p += [(2, dict(lean=18, fwd=f, r_hip=(35 if i % 2 == 0 else -10), r_knee=40, l_hip=(-10 if i % 2 == 0 else 35), l_knee=40,
                                 r_sh=30, l_sh=30, r_el=60, l_el=60, r_shabd=30, l_shabd=30))]
    p += [(2, dict(lean=24, fwd=f + .05, r_hip=55, r_knee=80, l_hip=55, l_knee=80, r_sh=40, l_sh=40, r_el=40, l_el=40, r_shabd=35, l_shabd=35))]
    k = v["kind"]
    if k == "side":
        ae = v.get("arm_end", 95)
        p += [(2, dict(lean=20, roll=40, fwd=f + .1, side=.1, r_abd=30, r_hip=40, r_knee=50, l_hip=40, l_knee=60, r_sh=95, l_sh=90, r_el=15, l_el=20, free=1, air=v.get("h", .02))),
              (2, dict(roll=88, fwd=f + .15, side=.3, r_hip=10, r_knee=15, l_hip=15, l_knee=20, r_sh=95, l_sh=95, r_el=10, l_el=15, r_shabd=35, l_shabd=20, free=1, head=-4)),
              (3, dict(roll=90, fwd=f + .15, side=.32, r_hip=12, r_knee=18, l_hip=18, l_knee=25, r_sh=ae, l_sh=ae - 5, r_el=20, l_el=25, r_shabd=40, l_shabd=20, free=1))]
        if v.get("curl"): p += [(3, dict(roll=90, free=1, fwd=f + .15, side=.32, r_hip=55, r_knee=85, l_hip=50, l_knee=80, r_sh=45, l_sh=45, r_el=135, l_el=135, lean=25))]
    if k == "kblock":
        p += [(2, dict(lean=16, fwd=f + .1, l_hip=-5, l_knee=95, r_hip=20, r_knee=20, r_abd=45, r_sh=30, l_sh=30, r_shabd=60, l_shabd=60, r_el=15, l_el=15, free=1)),
              (3, dict(lean=12, fwd=f + .1, l_hip=-8, l_knee=100, r_hip=15, r_knee=12, r_abd=55, r_sh=25, l_sh=25, r_shabd=70, l_shabd=70, r_el=10, l_el=10, free=1))]
    if k == "star":
        p += [(2, dict(lean=6, fwd=f + .1, r_abd=35, l_abd=35, r_hip=10, l_hip=10, r_knee=15, l_knee=15, r_sh=60, l_sh=60, r_shabd=80, l_shabd=80, r_el=10, l_el=10, air=.06)),
              (3, dict(lean=10, fwd=f + .1, r_abd=30, l_abd=30, r_hip=25, l_hip=25, r_knee=35, l_knee=35, r_sh=40, l_sh=40, r_shabd=75, l_shabd=75, r_el=10, l_el=10))]
    if k == "front":
        p += [(2, dict(lean=60, fwd=f + .2, r_hip=30, r_knee=40, l_hip=30, l_knee=40, r_sh=120, l_sh=120, r_el=10, l_el=10, free=1, air=.04)),
              (3, dict(roll=90, pitch=50, fwd=f + .3, free=1, r_hip=15, r_knee=25, l_hip=15, l_knee=30, r_sh=100, l_sh=100, r_el=40, l_el=40))]
    return seq(p, 15)

SMW = "goalkeeper rushing out one against one: quick short steps forward, low and narrow, then "
GK_SMOTHER = [
 ("long barrier at the feet", W(kind="side"), SMW + "goes down sideways to his right in a long barrier, both arms reaching out ahead low, head behind his hands, body spread on the grass"),
 ("long barrier, then curl", W(kind="side", curl=1), SMW + "spreads himself sideways on the grass, arms reaching out, then curls up with his arms folded into his chest"),
 ("K-block", W(kind="kblock"), SMW + "drops the left knee to the grass and spreads the right leg out wide, arms out low and wide, making himself big"),
 ("star block", W(kind="star"), SMW + "springs into a star shape, arms and legs spread wide, lands wide and big"),
 ("headlong at the feet", W(kind="front"), SMW + "throws himself forward hands first low to the grass and lands on his front with arms out"),
 ("long run, long barrier", W(kind="side", steps=3), SMW + "a longer charge, then down sideways, long body barrier, arms leading"),
 ("short rush, K-block", W(kind="kblock", steps=1), SMW + "one step, then the left knee drops and the right leg spreads wide, arms wide"),
 ("barrier, arms high", W(kind="side", arm_end=120), SMW + "goes down sideways, arms stretched out above his head, whole body spread across the grass"),
 ("sliding barrier", W(kind="side", h=0), SMW + "slides down sideways low on the grass, long body barrier, arms reaching"),
 ("long run, star block", W(kind="star", steps=3), SMW + "charges out, then jumps into a star shape, arms and legs wide"),
 ("long run, headlong", W(kind="front", steps=3), SMW + "charges out and dives forward hands first, landing on his front"),
 ("barrier, then curl tight", W(kind="side", curl=1, steps=1), SMW + "down sideways in a spread barrier, then pulls his knees and arms in tight"),
]

def gk_collapse(v):
    """collapse dive: the right foot kicks out sideways so the body drops straight down to his right; hands go to the
    grass, he lands on his side and tucks the arms into his chest"""
    p = [(0, SETK)]
    if v.get("hop"): p += [(2, dict(SETK, air=.04))]
    p += [(2, dict(lean=14, r_abd=40, r_hip=20, r_knee=8, l_hip=45, l_knee=70, roll=18, side=.04, r_sh=40, l_sh=45, r_el=40, l_el=40))]
    arms = {"low": dict(r_sh=80, l_sh=95, r_shabd=40, l_shabd=10, r_el=10, l_el=20),
            "chest": dict(r_sh=70, l_sh=70, r_el=110, l_el=110, r_shabd=25, l_shabd=10),
            "behind": dict(r_sh=60, l_sh=110, r_shabd=50, l_shabd=10, r_el=10, l_el=10)}[v.get("arms", "low")]
    e = v.get("end", "curl")
    if e == "kneel":
        p += [(2, dict(arms, lean=20, r_hip=40, r_knee=80, l_hip=30, l_knee=90, roll=25, free=1)),
              (2, dict(arms, lean=30, r_hip=60, r_knee=110, l_hip=10, l_knee=110, roll=15, free=1)),
              (3, dict(lean=35, r_hip=70, r_knee=115, l_hip=15, l_knee=115, roll=10, r_sh=45, l_sh=45, r_el=135, l_el=135, free=1))]
        return seq(p, v.get("n", 13))
    p += [(2, dict(arms, lean=16, roll=55, side=.08, r_abd=30, r_hip=15, r_knee=15, l_hip=50, l_knee=75, free=1)),
          (2, dict(arms, roll=88, side=.12, r_hip=20, r_knee=25, l_hip=40, l_knee=60, free=1))]
    if e == "curl": p += [(3, dict(roll=90, side=.12, free=1, r_hip=55, r_knee=85, l_hip=50, l_knee=80, r_sh=45, l_sh=45, r_el=135, l_el=135, lean=25)),
                          (3, dict(roll=90, side=.12, free=1, r_hip=62, r_knee=95, l_hip=58, l_knee=92, r_sh=38, l_sh=38, r_el=140, l_el=140, lean=30))]
    if e == "front": p += [(3, dict(roll=90, pitch=35, side=.14, free=1, r_hip=25, r_knee=40, l_hip=20, l_knee=40, r_sh=60, l_sh=60, r_el=130, l_el=130)),
                           (3, dict(roll=90, pitch=55, side=.16, free=1, r_hip=15, r_knee=30, l_hip=15, l_knee=35, r_sh=55, l_sh=55, r_el=140, l_el=140))]
    if e == "stretched": p += [(3, dict(roll=90, side=.12, free=1, r_hip=15, r_knee=22, l_hip=25, l_knee=40, r_sh=95, l_sh=100, r_el=30, l_el=40))]
    return seq(p, v.get("n", 13))

CLW = "goalkeeper collapse: from his set stance he kicks the right foot out sideways so his body drops straight down to his right, "
GK_COLLAPSE = [
 ("collapse, curl", W(), CLW + "gloves go down to the grass, lands on his side and curls up, arms folded into his chest"),
 ("collapse, roll onto front", W(end="front"), CLW + "lands on his side and rolls onto his front, arms tucked under his chest"),
 ("collapse, arms tucked fast", W(arms="chest"), CLW + "arms already folding into his chest as he drops, lands on his side, knees up"),
 ("collapse to knees", W(end="kneel"), "goalkeeper drops quickly straight down onto both knees, then folds forward over his arms held at his chest"),
 ("hop set, collapse", W(hop=1), "goalkeeper a small set hop, then kicks the right foot out and drops sideways to the grass, lands on his side and curls up"),
 ("collapse, stays stretched", W(end="stretched"), CLW + "lands on his side with both arms reaching down along the grass, staying there"),
 ("collapse, top arm across", W(arms="behind"), CLW + "the left arm reaches across and the right arm stays low, lands on his side and curls up"),
 ("slower collapse, curl", W(n=15), CLW + "a slightly slower drop, gloves down, lands on his side and curls up"),
 ("hop, collapse, front", W(hop=1, end="front"), "goalkeeper a set hop, the right foot kicks out, he drops to the grass and rolls onto his front"),
 ("quick drop to knees", W(end="kneel", n=11), "goalkeeper a very quick drop straight down onto both knees, folding over his arms at his chest"),
 ("collapse, chest, front", W(arms="chest", end="front"), CLW + "arms folded in as he drops, lands on his side and rolls onto his front"),
 ("hop, collapse, stretched", W(hop=1, end="stretched"), "goalkeeper a set hop, the right foot kicks out, he drops sideways and lands stretched out on the grass"),
]

# ---------------------------------------------------------------- getting up after a dive
# The first frame is the last drawing of a generated diving catch (gk_dive_catch/<src>), so the keeper gets up from
# exactly where that dive left him. Recovery from coaching: roll towards the front, hands and knees under the body,
# the right foot plants, drive up, straight back into the set stance.
def gk_getup(v):
    src = GK_DIVE[v["src"]][1]
    p = [(0, gk_dive(src)[-1])]
    sp = v.get("speed", 1)
    if v.get("sit"):    # sits up on the bottom elbow first
        p += [(2, dict(roll=60, lean=10, free=1, r_hip=60, r_knee=90, l_hip=55, l_knee=85, r_sh=-20, r_el=90, l_sh=40, l_el=120, side=.85))]
    p += [(2 * sp, dict(roll=45, pitch=25, free=1, lean=40, r_hip=70, r_knee=95, l_hip=65, l_knee=95, r_sh=60, l_sh=60, r_el=60, l_el=60, side=.8)),
          (2 * sp, dict(roll=10, lean=75, free=1, r_hip=90, r_knee=95, l_hip=90, l_knee=95, r_sh=75, l_sh=75, r_el=10, l_el=10, side=.7))]
    if v.get("spring"):  # springs straight up from hands and knees
        p += [(1, dict(lean=40, r_hip=95, r_knee=120, l_hip=95, l_knee=120, r_sh=40, l_sh=40, r_el=40, l_el=40, side=.6)),
              (2, dict(lean=14, air=.04, r_hip=35, r_knee=45, l_hip=35, l_knee=45, r_sh=40, l_sh=40, r_el=50, l_el=50, side=.55))]
    else:                # right foot plants, left knee still down, then drives up
        p += [(2 * sp, dict(lean=35, free=1, r_hip=95, r_knee=95, l_hip=-5, l_knee=100, r_sh=30, l_sh=30, r_el=40, l_el=40, side=.6)),
              (2 * sp, dict(lean=25, r_hip=60, r_knee=70, l_hip=20, l_knee=60, r_sh=35, l_sh=35, r_el=50, l_el=50, side=.55))]
    end = v.get("end", "set")
    if end == "set": p += [(2, dict(RK, side=.5)), (2, dict(RK, side=.5, lean=RK["lean"] + 2))]
    if end == "shuffle": p += [(2, dict(RK, side=.4)), (2, dict(RK, side=.25, r_abd=10)), (2, dict(RK, side=.15))]
    if end == "upright": p += [(2, dict(lean=4, side=.5, r_sh=20, l_sh=20, r_el=40, l_el=40)), (2, dict(lean=2, side=.5, r_el=20, l_el=20))]
    return seq(p, 15)

GUW = "goalkeeper getting back up off the grass after diving: "
GK_GETUP = [
 ("from curled, up to set", W(src=0), GUW + "rolls towards his front, gets his hands and knees under him, plants the right foot, drives up and settles into his set stance"),
 ("from front, push-up", W(src=5), GUW + "lying face down, pushes up with both hands, knees under him, right foot plants, stands up into his set stance"),
 ("from stretched, quick spring", W(src=6, spring=1), GUW + "from lying stretched out, snaps onto hands and knees and springs straight up, ready"),
 ("from knees tucked, sit up", W(src=11, sit=1), GUW + "sits up on his elbow, swings onto his knees, right foot plants, stands up into his set stance"),
 ("from curled, slow and tired", W(src=0, speed=1.5, end="upright"), GUW + "slowly and tiredly rolls onto hands and knees, pushes up off the right foot and stands upright"),
 ("from front, spring and shuffle", W(src=5, spring=1, end="shuffle"), GUW + "pushes up off his front, springs up and shuffles back across to his set position"),
 ("from mid-height curl, up", W(src=2), GUW + "rolls forward onto hands and knees, right foot plants, up into his set stance"),
 ("from big flight, sit and rise", W(src=10, sit=1), GUW + "sits up on his elbow, gets onto his knees, plants the right foot and rises into his set stance"),
 ("from stretched, push up", W(src=6), GUW + "from lying stretched out, pulls hands and knees under him, right foot plants, stands up"),
 ("from low front, quick", W(src=12, spring=1), GUW + "from face down, snaps up onto hands and knees and springs back up, ready"),
 ("from curled, up and shuffle", W(src=3, end="shuffle"), GUW + "rolls onto hands and knees, right foot plants, stands and shuffles back across into position"),
 ("from top-hand dive, up", W(src=7), GUW + "rolls towards his front, hands and knees under, right foot plants, up into his set stance"),
]

ACTIONS = {
 "skill_dragback": ("P", DRAG, drag_take, .075),
 "skill_cut": ("P", CUT, cut_take, .075),
 "gk_high": ("K", GK_HIGH, gk_high, .075),
 "gk_dive_catch": ("K", GK_DIVE, gk_dive, .065),
 "gk_tip_over": ("K", GK_TIP, gk_tip, .075),
 "gk_low_dive": ("K", GK_LOW, gk_dive, .07),
 "gk_high_dive": ("K", GK_TOPC, gk_dive, .07),
 "gk_parry": ("K", GK_PARRY, gk_dive, .07),
 "gk_punch": ("K", GK_PUNCH, gk_punch, .075),
 "gk_smother": ("K", GK_SMOTHER, gk_smother, .07),
 "gk_collapse": ("K", GK_COLLAPSE, gk_collapse, .07),
 "gk_getup": ("K", GK_GETUP, gk_getup, .075),
}
def src_dir(arch_i):
    """the best-scoring generated diving catch of that archetype (select4 scores), else seed 0"""
    sc = os.path.join(OUT, "scores.json"); pre = "%02d_s" % arch_i
    if os.path.exists(sc):
        rows = [r for r in json.load(open(sc)).get("gk_dive_catch", []) if r["dir"].startswith(pre)]
        def trimmed(r): return json.load(open(os.path.join(OUT, "gk_dive_catch", r["dir"], "meta.json"))).get("trimmed", 0)
        if rows: return os.path.join(OUT, "gk_dive_catch", min(rows, key=lambda r: (trimmed(r), r["bad"]))["dir"])
    return os.path.join(OUT, "gk_dive_catch", pre + "0")

SPLIT = 12      # chained jobs: frames 0..12, then 12..26 from frame 12's drawing

def one(action, i, s, dry=False):
    who, arch, fn, dt = ACTIONS[action]
    d = os.path.join(OUT, action, "%02d_s%d" % (i, s))
    if os.path.exists(os.path.join(d, "meta.json")) and not dry: return action, i, s, "kept"
    name, v, words = arch[i]
    frames = fn(v)
    if "src" in v:
        sd_ = src_dir(v["src"])
        sm = json.load(open(os.path.join(sd_, "meta.json")))
        canvas, x, up = sm["canvas"], sm["x"], sm["up"]
        rest = m3.rest3(who, canvas, x, up)
        # slide the rising body (not frame 0, which must match the drawing) so every frame stays inside the canvas
        base = frames
        for _try in range(25):
            _f, kps, _ = m3.to_kps(rest, m3.REST[who], frames, START[who][1])
            xs = [k["x"] for f in kps[1:] for k in f]; ys = [k["y"] for f in kps[1:] for k in f]
            if min(xs) >= .1 and max(xs) <= .92 and max(ys) <= .95: break
            dx = -.015 * (_try + 1) if min(xs) < .1 else .015 * (_try + 1)   # + side moves him screen-left here
            frames = [base[0]] + [dict(f, side=f.get("side", 0) + dx * min(1, k / 1.5), fwd=f.get("fwd", 0) + dx * min(1, k / 1.5)) for k, f in enumerate(base) if k]
        # and slide the whole take, first drawing included, so the left edge has room
        xs = [k["x"] for f in kps for k in f]
        sh = max(0, min(.12 - min(xs), .92 - max(xs)))
        px_ = int(round(sh * canvas)); sh = px_ / canvas
        kps = [[dict(k, x=k["x"] + sh) for k in f] for f in kps]
        first = kps[0]
        if dry: return kps, frames, canvas, x
        src_im = Image.open(os.path.join(sd_, "f%02d.png" % (sm["frames"] - 1))).convert("RGBA")
        st = Image.new("RGBA", src_im.size, (0, 0, 0, 0)); st.paste(src_im, (px_, 0), src_im)
    else:
        canvas, x, up, rest, first, kps, frames = place(who, frames)
        if dry: return kps, frames, canvas, x
        st = None
    for w in NOWORDS + (" it ", " it,", " it.", "catch", "save"):
        assert w not in (" " + words.lower() + " "), (action, i, w)
    if st is None: st = start_img(who, canvas, x, up)
    seed = 4400 + i * 29 + s * 1009
    tag = f"c1r4_{action}_{i:02d}_{s}"
    for attempt in range(2):
        sd = seed + attempt * 101
        if len(kps) <= 15:
            ims, _ = pl.pose_frames(st, first, kps, DESC[who], words[:900], START[who][1], seed=sd, tag=tag)
        else:
            a, _ = pl.pose_frames(st, first, kps[:SPLIT + 1], DESC[who], words[:900], START[who][1], seed=sd, tag=tag + "a")
            a = [clean(im, who == "K") for im in a]
            b, _ = pl.pose_frames(a[SPLIT], kps[SPLIT], kps[SPLIT:SPLIT + 15], DESC[who], words[:900], START[who][1], seed=sd + 7, tag=tag + "b")
            ims = a[:SPLIT + 1] + b[1:]
        ims = [clean(im, who == "K") for im in ims][:len(kps)]
        edge = sum(touches_edge(im) for im in ims)
        if not edge: break
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(os.path.join(d, "f%02d.png" % k))
    json.dump({"action": action, "who": who, "loop": False, "frames": len(ims), "dt": dt, "name": name, "prompt": words,
               "arch": i, "seed_k": s, "seed": seed, "canvas": canvas, "x": x, "up": up, "edge_frames": edge, "attempts": attempt + 1},
              open(os.path.join(d, "meta.json"), "w"), indent=1)
    return action, i, s, len(ims), canvas, x, up, "edge=%d" % edge

if __name__ == "__main__":
    acts = [a for a in sys.argv[1:] if not a.startswith("--")] or list(ACTIONS)
    only = next(([int(x) for x in a[7:].split(",")] for a in sys.argv if a.startswith("--only=")), None)
    seeds = next(([int(x) for x in a[8:].split(",")] for a in sys.argv if a.startswith("--seeds=")), [0, 1])
    jobs = [(a, i, s) for s in seeds for a in acts for i in (only if only is not None else range(len(ACTIONS[a][1])))]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
