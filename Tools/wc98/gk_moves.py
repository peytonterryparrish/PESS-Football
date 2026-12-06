"""v0.17 candidates (behind -pfgkmoves): the seven keeper moments that had no drawing on the v0.17 board ("no take" cards):
a low catch standing, beaten with the ball in the net, a ground ball gathered, the kick from his hands, the roll out, the
dive at a forward's feet and the throw.

  python -I Tools/wc98/gk_moves.py [move ...] [--dry] [--view=front|back] [--only=a,b] [--seed=N]

Drawn the way the approved keeper takes and the walk with the ball (Tools/wc98/gk_hold.py) were: the France keeper base
figure (ArtWork/wc98/base/france/keeper), one PixelLab skeleton job (animate-with-skeleton-v3, 256 canvas, 128 px man,
Tools/wc98/generate.py place()) per take, 15 skeleton frames smoothed like generate.py (the 15th repeats and is dropped).
Front takes (the far goal's keeper, keeper.json) are drawn facing south-west like every approved front keeper take; back
takes (the near goal's keeper, keeper_back.json) facing north-east like the round 5/6 takes from behind. The engine
mirrors a take for the other side. The ball is never drawn: the engine draws it in his gloves (hand anchors from the
skeleton, Tools/coupe/gk_moves_atlas.py) until it leaves them.

Each move has 3 candidates (a, b, c). Output: ArtWork/wc98/takes/france/gk_moves/<move>_<v>/<front|back>/fNN.png,
kps.json, meta.json (with the frame where the ball leaves him, "ev", and where his hands let it go, "drop").
Finished takes are kept, never paid for twice."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
import moves as mv, generate as g
import plclient as pl, c1_motion3 as m3
from c1_motion import mirror

OUT = os.path.join(ROOT, "ArtWork", "wc98", "takes", "france", "gk_moves")
DESC = ("athletic man with brown curly mullet hair, yellow long-sleeved jersey with blue and black zigzag sides, black shorts, "
        "long yellow socks, black shoes, white goalkeeper gloves")
FACE = {"front": "south-west", "back": "north-east"}
seq, add = m3.seq, m3.add

# ---- poses (c1_motion conventions: lean = torso forward, hip/knee flex, sh = arm forward swing, el = elbow bend,
# shabd = arm out to the side, abd = leg out to the side, roll = onto his side, pitch = onto his front, air/fwd/side = m)
STAND = dict(r_shabd=14, l_shabd=14, r_el=22, l_el=22, r_abd=5, l_abd=5, r_knee=4, l_knee=4)
SET = dict(lean=14, r_hip=30, r_knee=46, l_hip=30, l_knee=46, r_sh=40, l_sh=40, r_el=45, l_el=45, r_shabd=22, l_shabd=22, r_abd=8, l_abd=8)
HUG = dict(r_sh=34, l_sh=34, r_el=112, l_el=112, r_shabd=-6, l_shabd=-6)          # forearms wrapped round something at his chest
HOLD = dict(r_sh=42, l_sh=42, r_el=84, l_el=84, r_shabd=-6, l_shabd=-6)           # held out in front of his chest in both gloves
FRONTW = "seen from the front, chest and face toward the viewer the whole time, his back is never seen, "
BACKW = "seen from behind, his back and the number 1 on his shirt toward the viewer the whole time, his face is never seen, "
REAL = "realistic human anatomy, arms and legs bending only at the elbows and knees, smooth natural movement, "


def M(p, **mk): return dict(p, **mk)        # a key with markers (ev = the ball leaves him, drop = his hands let it go)


# ------------------------------------------------------------------ 1 gk_catch: a low ball taken standing (straight at him)
def catch_a(v):
    return seq([(0, SET),
                (2, dict(SET, lean=30, r_hip=40, l_hip=40, r_knee=30, l_knee=30, r_abd=1, l_abd=1, r_sh=62, l_sh=62, r_el=18, l_el=18, r_shabd=8, l_shabd=8, head=18)),
                (2, M(dict(lean=50, r_hip=56, l_hip=56, r_knee=26, l_knee=26, r_abd=0, l_abd=0, r_sh=74, l_sh=74, r_el=14, l_el=14, r_shabd=4, l_shabd=4, head=24), ev=1)),
                (2, dict(lean=32, r_hip=36, l_hip=36, r_knee=24, l_knee=24, r_sh=42, l_sh=42, r_el=96, l_el=96, r_shabd=-4, l_shabd=-4, head=12)),
                (2, dict(HUG, lean=10, r_hip=10, l_hip=10, r_knee=10, l_knee=10, head=4)),
                (3, dict(HUG, lean=4, r_knee=5, l_knee=5))], 15)
def catch_b(v):
    kn = dict(free=1, yaw=-28, lean=28, l_hip=62, l_knee=96, r_hip=-8, r_knee=112, r_abd=4, l_abd=6, head=24)
    return seq([(0, SET),
                (2, dict(SET, yaw=-14, lean=20, r_hip=34, r_knee=78, l_hip=40, l_knee=62)),
                (2, M(dict(kn, r_sh=72, l_sh=72, r_el=14, l_el=14, r_shabd=6, l_shabd=6), ev=1)),
                (2, dict(kn, r_sh=44, l_sh=44, r_el=100, l_el=100, r_shabd=-4, l_shabd=-4, head=14)),
                (2, dict(HUG, yaw=-10, lean=22, r_hip=40, r_knee=62, l_hip=44, l_knee=60)),
                (3, dict(HUG, lean=5, r_knee=6, l_knee=6))], 15)
def catch_c(v):
    return seq([(0, SET),
                (2, dict(SET, lean=20, r_sh=52, l_sh=52, r_el=40, l_el=40, r_shabd=8, l_shabd=8)),
                (1, M(dict(lean=34, r_hip=42, l_hip=42, r_knee=40, l_knee=40, r_sh=40, l_sh=40, r_el=92, l_el=92, r_shabd=-6, l_shabd=-6, head=20, r_abd=4, l_abd=4), ev=1)),
                (2, dict(HUG, lean=30, r_hip=40, l_hip=40, r_knee=44, l_knee=44, head=18)),
                (2, dict(HUG, lean=12, r_hip=16, l_hip=16, r_knee=20, l_knee=20, head=6)),
                (3, dict(HUG, lean=4, r_knee=5, l_knee=5))], 15)

# ------------------------------------------------------------------ 2 gk_conceded: beaten, the ball in the net behind him
def conceded_a(v):     # sinks to his knees, head bowed
    return seq([(0, STAND),
                (2, dict(STAND, lean=8, head=20, r_sh=10, l_sh=10, r_el=30, l_el=30)),
                (2, dict(lean=20, head=30, r_hip=50, r_knee=80, l_hip=30, l_knee=70, r_sh=10, l_sh=10, r_el=20, l_el=20)),
                (3, dict(free=1, lean=10, head=38, r_hip=0, r_knee=100, l_hip=0, l_knee=100, r_sh=20, l_sh=20, r_el=40, l_el=40, r_shabd=10, l_shabd=10)),
                (4, dict(free=1, lean=16, head=44, r_hip=-4, r_knee=105, l_hip=-4, l_knee=105, r_sh=60, l_sh=60, r_el=150, l_el=150, r_shabd=30, l_shabd=30))], 15)
def conceded_b(v):     # hands on his head, turns away, then hands on his hips, head down
    return seq([(0, STAND),
                (2, dict(STAND, head=-10, r_sh=100, l_sh=100, r_el=140, l_el=140, r_shabd=40, l_shabd=40)),
                (3, dict(STAND, head=-18, r_sh=120, l_sh=120, r_el=150, l_el=150, r_shabd=50, l_shabd=50, twist=-20)),
                (3, dict(STAND, head=14, twist=-12, lean=6, r_sh=-18, l_sh=-18, r_shabd=48, l_shabd=48, r_el=95, l_el=95)),
                (4, dict(STAND, head=26, lean=10, r_sh=-18, l_sh=-18, r_shabd=48, l_shabd=48, r_el=95, l_el=95))], 15)
def conceded_c(v):     # crouches down on his heels, elbows on his knees, head in his hands
    return seq([(0, STAND),
                (2, dict(STAND, lean=10, head=16)),
                (3, dict(lean=30, head=20, r_hip=80, r_knee=110, l_hip=80, l_knee=110, r_sh=40, l_sh=40, r_el=60, l_el=60, r_abd=12, l_abd=12)),
                (4, dict(lean=40, head=36, r_hip=110, r_knee=140, l_hip=110, l_knee=140, r_sh=70, l_sh=70, r_el=150, l_el=150, r_shabd=8, l_shabd=8, r_abd=14, l_abd=14))], 15)

# ------------------------------------------------------------------ 3 gk_pickup: a slow ground ball gathered
def pickup_a(v):       # legs together, stoops, scoops it up
    return seq([(0, STAND),
                (2, dict(lean=12, r_hip=22, r_knee=14, l_hip=-8, l_knee=18, r_sh=-12, l_sh=14, r_el=30, l_el=30)),
                (2, dict(lean=48, r_hip=52, l_hip=52, r_knee=20, l_knee=20, r_abd=1, l_abd=1, r_sh=76, l_sh=76, r_el=14, l_el=14, r_shabd=6, l_shabd=6, head=24)),
                (2, M(dict(lean=60, r_hip=66, l_hip=66, r_knee=26, l_knee=26, r_sh=86, l_sh=86, r_el=26, l_el=26, r_shabd=2, l_shabd=2, head=26), ev=1)),
                (2, dict(lean=30, r_hip=30, l_hip=30, r_knee=16, l_knee=16, r_sh=48, l_sh=48, r_el=96, l_el=96, r_shabd=-4, l_shabd=-4, head=10)),
                (3, dict(HUG, lean=4, r_knee=5, l_knee=5))], 15)
def pickup_b(v):       # down on his right knee behind it, gathers it in
    kn = dict(free=1, lean=34, l_hip=70, l_knee=92, r_hip=-4, r_knee=110, r_abd=3, l_abd=6, head=24)
    return seq([(0, STAND),
                (2, dict(lean=14, r_hip=24, r_knee=30, l_hip=10, l_knee=26)),
                (2, dict(lean=26, l_hip=60, l_knee=80, r_hip=20, r_knee=90, r_sh=50, l_sh=50, r_el=30, l_el=30)),
                (2, M(dict(kn, r_sh=80, l_sh=80, r_el=16, l_el=16, r_shabd=4, l_shabd=4), ev=1)),
                (2, dict(kn, r_sh=44, l_sh=44, r_el=104, l_el=104, r_shabd=-4, l_shabd=-4, head=12)),
                (2, dict(HUG, lean=22, r_hip=40, r_knee=60, l_hip=46, l_knee=62)),
                (3, dict(HUG, lean=5, r_knee=6, l_knee=6))], 15)
def pickup_c(v):       # squats down on both heels, scoops it into his chest
    return seq([(0, STAND),
                (2, dict(lean=16, r_hip=40, r_knee=50, l_hip=40, l_knee=50, r_sh=30, l_sh=30, r_el=30, l_el=30, r_abd=8, l_abd=8)),
                (2, M(dict(lean=36, r_hip=96, r_knee=118, l_hip=96, l_knee=118, r_abd=10, l_abd=10, r_sh=70, l_sh=70, r_el=20, l_el=20, r_shabd=4, l_shabd=4, head=26), ev=1)),
                (2, dict(lean=30, r_hip=90, r_knee=110, l_hip=90, l_knee=110, r_abd=10, l_abd=10, r_sh=40, l_sh=40, r_el=104, l_el=104, r_shabd=-4, l_shabd=-4, head=14)),
                (2, dict(HUG, lean=16, r_hip=36, r_knee=46, l_hip=36, l_knee=46)),
                (3, dict(HUG, lean=4, r_knee=5, l_knee=5))], 15)

# ------------------------------------------------------------------ 4 gk_punt: the kick from his hands
def punt(steps, lift, back):
    p = [(0, dict(STAND, **HOLD))]
    f = 0.
    for i in range(steps):
        f += .22
        q = dict(lean=6, l_hip=26, l_knee=14, r_hip=-14, r_knee=26, fwd=f, **HOLD) if (steps - i) % 2 == 0 else dict(lean=8, r_hip=26, r_knee=14, l_hip=-14, l_knee=26, fwd=f, **HOLD)
        p.append((2, q))
    f += .2
    p += [(2, M(dict(lean=4, l_hip=12, l_knee=14, r_hip=-30, r_knee=62, r_sh=62, l_sh=62, r_el=18, l_el=18, r_shabd=2, l_shabd=2, fwd=f), drop=1)),
          (1, dict(lean=-4, l_hip=6, l_knee=12, r_hip=12, r_knee=72, r_sh=24, l_sh=70, r_el=22, l_el=14, r_shabd=40, l_shabd=30, fwd=f + .04)),
          (1, M(dict(lean=-back * .7, l_hip=0, l_knee=8, r_hip=78, r_knee=12, r_sh=-8, l_sh=82, r_el=20, l_el=10, r_shabd=50, l_shabd=36, fwd=f + .08), ev=1)),
          (2, dict(lean=-back, l_hip=0, l_knee=4, r_hip=lift, r_knee=6, air=.06, r_sh=-20, l_sh=92, r_el=22, l_el=10, r_shabd=56, l_shabd=40, fwd=f + .16)),
          (2, dict(lean=6, r_hip=30, r_knee=22, l_hip=-10, l_knee=24, r_sh=20, l_sh=30, r_el=40, l_el=40, r_shabd=20, l_shabd=20, fwd=f + .34)),
          (2, dict(STAND, fwd=f + .4))]
    return seq(p, 15)
def punt_a(v): return punt(2, 118, 16)       # two strides, a big high swing through
def punt_b(v): return punt(1, 100, 10)       # one stride, a quick firm kick
def punt_c(v): return punt(2, 92, 6)         # two strides, a low driven kick

# ------------------------------------------------------------------ 5 gk_roll: rolled out along the grass, underarm
def roll(low, back, step):
    p = [(0, dict(STAND, **HOLD)),
         (2, dict(lean=10, r_sh=-10, l_sh=40, r_el=30, l_el=60, r_shabd=10, l_shabd=-4, l_hip=10, l_knee=10)),
         (2, dict(lean=20 + low * .3, l_hip=40 + low * .4, l_knee=50 + low * .6, r_hip=-20, r_knee=40 + low * .5, r_sh=-back, l_sh=60, r_el=12, l_el=30, r_shabd=12, l_shabd=10, fwd=step * .5)),
         (2, dict(lean=34 + low * .4, l_hip=60 + low * .4, l_knee=74 + low * .6, r_hip=-24, r_knee=56 + low * .6, r_sh=-back * .4, l_sh=50, r_el=10, l_el=30, r_shabd=8, l_shabd=14, head=18, fwd=step)),
         (1, M(dict(lean=40 + low * .4, l_hip=64 + low * .4, l_knee=80 + low * .6, r_hip=-26, r_knee=60 + low * .6, r_sh=30, l_sh=40, r_el=8, l_el=30, r_shabd=4, l_shabd=16, head=20, fwd=step), ev=1)),
         (2, dict(lean=30, l_hip=50, l_knee=60, r_hip=-20, r_knee=50, r_sh=70, l_sh=30, r_el=10, l_el=30, r_shabd=6, l_shabd=14, head=10, fwd=step)),
         (3, dict(STAND, fwd=step + .06))]
    return seq(p, 15)
def roll_a(v): return roll(20, 60, .35)      # a long low bowl, right arm right back
def roll_b(v): return roll(0, 40, .22)       # a short quick roll
def roll_c(v): return roll(34, 50, .3)       # down very low, almost a knee to the grass

# ------------------------------------------------------------------ 6 gk_smother: the dive at a forward's feet
def smother(fly, end, low):
    p = [(0, SET),
         (2, dict(SET, lean=26, r_hip=44 + low * .3, l_hip=44 + low * .3, r_knee=70 + low * .4, l_knee=70 + low * .4, r_sh=60, l_sh=60, r_el=30, l_el=30, fwd=.05)),
         (2, dict(free=1, pitch=30, lean=40, r_hip=-10, r_knee=10, l_hip=40, l_knee=60, r_sh=110, l_sh=110, r_el=12, l_el=12, r_shabd=14, l_shabd=14, air=fly * .6, fwd=.35, head=-10)),
         (2, M(dict(free=1, pitch=70, roll=10, lean=10, r_hip=0, r_knee=20, l_hip=10, l_knee=30, r_sh=140, l_sh=140, r_el=16, l_el=16, r_shabd=16, l_shabd=16, air=fly, fwd=.75, head=-14), ev=1))]
    if end == "front":      # down on his front, gloves clamped on it under his chest
        p += [(2, dict(free=1, pitch=85, roll=20, lean=8, r_hip=10, r_knee=30, l_hip=20, l_knee=40, r_sh=90, l_sh=90, r_el=90, l_el=90, fwd=1.0, head=-6)),
              (4, dict(free=1, pitch=88, roll=24, lean=12, r_hip=20, r_knee=50, l_hip=30, l_knee=60, r_sh=60, l_sh=60, r_el=130, l_el=130, fwd=1.02, head=4))]
    elif end == "side":     # lands on his side round it, curled up
        p += [(2, dict(free=1, roll=80, pitch=20, r_hip=30, r_knee=40, l_hip=40, l_knee=60, r_sh=80, l_sh=80, r_el=110, l_el=110, fwd=.95)),
              (4, dict(free=1, roll=88, lean=24, r_hip=60, r_knee=90, l_hip=54, l_knee=84, r_sh=40, l_sh=40, r_el=138, l_el=138, fwd=.98))]
    else:                   # a spread barrier: on his side, top leg and arm spread to fill the gap
        p += [(2, dict(free=1, roll=80, pitch=10, r_hip=20, r_knee=20, l_hip=50, l_knee=30, l_abd=30, r_sh=150, l_sh=100, r_el=10, l_el=20, l_shabd=40, fwd=.9)),
              (4, dict(free=1, roll=88, r_hip=24, r_knee=24, l_hip=56, l_knee=36, l_abd=34, r_sh=120, l_sh=90, r_el=60, l_el=100, l_shabd=30, fwd=.92))]
    return seq(p, 15)
def smother_a(v): return smother(.12, "front", 10)
def smother_b(v): return smother(.08, "side", 20)
def smother_c(v): return smother(.05, "spread", 0)

# ------------------------------------------------------------------ 7 gk_throw: thrown out overarm (or slung)
def throw(kind, step):
    if kind == "over":      # the javelin: ball back behind his head in the right glove, left arm points, whips it over the top
        arm = [dict(r_sh=110, r_el=100, r_shabd=60, twist=-30, l_sh=80, l_el=10, l_shabd=10),
               dict(r_sh=160, r_el=40, r_shabd=30, twist=-6, l_sh=40, l_el=30, l_shabd=20),
               dict(r_sh=120, r_el=10, r_shabd=14, twist=14, l_sh=-10, l_el=40, l_shabd=30),
               dict(r_sh=40, r_el=20, r_shabd=10, twist=24, l_sh=-20, l_el=40, l_shabd=30)]
    else:                   # slung round low and flat at hip height
        arm = [dict(r_sh=-40, r_el=20, r_shabd=70, twist=-40, l_sh=60, l_el=20, l_shabd=30),
               dict(r_sh=20, r_el=14, r_shabd=88, twist=-10, l_sh=30, l_el=30, l_shabd=30),
               dict(r_sh=70, r_el=10, r_shabd=50, twist=20, l_sh=-10, l_el=40, l_shabd=30),
               dict(r_sh=60, r_el=20, r_shabd=20, twist=28, l_sh=-20, l_el=40, l_shabd=30)]
    p = [(0, dict(STAND, **HOLD)),
         (2, dict(lean=-4, r_hip=4, r_knee=10, l_hip=10, l_knee=8, **arm[0])),
         (2, dict(lean=-8, l_hip=34, l_knee=12, r_hip=-12, r_knee=24, fwd=step * .5, **arm[0])),
         (2, dict(lean=4, l_hip=24, l_knee=16, r_hip=-20, r_knee=30, fwd=step * .8, **arm[1])),
         (1, M(dict(lean=18, l_hip=18, l_knee=20, r_hip=-24, r_knee=34, fwd=step, **arm[2]), ev=1)),
         (2, dict(lean=24, l_hip=16, l_knee=22, r_hip=10, r_knee=40, fwd=step + .08, **arm[3])),
         (3, dict(STAND, fwd=step + .2))]
    return seq(p, 15)
def throw_a(v): return throw("over", .35)
def throw_b(v): return throw("over", .6)
def throw_c(v): return throw("sling", .3)

W_HOLD = "both forearms held up in front of his chest, gloved hands together as if hugging something round to his chest"
MOVES = {
 "gk_catch": {"a": (catch_a, "both", "man in gloves taking a low knock in front of him while standing: legs together, he bends forward from the hips, both gloved hands scoop down low palms up in front of his shins, then he pulls his hands up into his chest and straightens up, " + W_HOLD),
              "b": (catch_b, "both", "man in gloves making a low barrier: turns a little side-on and drops his right knee to the grass beside his left heel, body behind his hands, both gloved hands scoop down palms up, gathers them into his chest, then stands up, " + W_HOLD),
              "c": (catch_c, "both", "man in gloves taking a knock at waist height: from a ready crouch his gloved hands cup forward low, his body curls forward over his hands, then he pulls his hands into his stomach and chest and straightens up, " + W_HOLD)},
 "gk_conceded": {"a": (conceded_a, None, "man in gloves dejected and beaten: his head drops, he sinks down onto both knees on the grass, sits back on his heels and holds his head in both hands"),
                 "b": (conceded_b, None, "man in gloves dejected and beaten: both hands go up onto his head in disbelief, he turns his shoulders away, then drops his hands onto his hips and stares at the grass, head down"),
                 "c": (conceded_c, None, "man in gloves dejected and beaten: crouches down low on his heels, elbows resting on his knees, head bowed into his hands")},
 "gk_pickup": {"a": (pickup_a, "both", "man in gloves gathering from the grass: one step in, legs together, he stoops from the hips, both gloved hands scoop down palms up at his feet, then he lifts his hands into his chest and stands tall, " + W_HOLD),
               "b": (pickup_b, "both", "man in gloves gathering from the grass: steps in and goes down on his right knee, body behind his hands, both gloved hands scoop down palms up at the grass, then he gathers them into his chest and stands up, " + W_HOLD),
               "c": (pickup_c, "both", "man in gloves gathering from the grass: squats down low on both heels, both gloved hands scoop down palms up in front of his feet, then he hugs his hands into his chest and stands up, " + W_HOLD)},
 "gk_punt": {"a": (punt_a, "punt", "man in gloves kicking from his hands: holding something round out in front of his chest in both gloves, two strides forward, he lets go with both hands and swings his right leg up through in a huge high arc, left arm out for balance, hops on the follow-through"),
             "b": (punt_b, "punt", "man in gloves kicking from his hands: holding something round out in front of his chest in both gloves, one quick stride, he lets go and swings his right leg firmly up through, left arm out, lands balanced"),
             "c": (punt_c, "punt", "man in gloves kicking from his hands: holding something round out in front of his chest, two strides, he lets go low and drives his right leg through flat and hard, leaning over his kicking leg, left arm out")},
 "gk_roll": {"a": (roll_a, "right", "man in gloves bowling underarm along the grass: holding something round in his right glove, he steps forward onto his left foot, crouches low, swings his right arm right back then forward low along the grass and lets go at his ankles, follows through with his right arm"),
             "b": (roll_b, "right", "man in gloves rolling underarm: holding something round in his right glove, a short step onto the left foot, bends his knees and swings his right arm back and forward low, letting go by his feet"),
             "c": (roll_c, "right", "man in gloves bowling underarm: holding something round in his right glove, a long step onto his left foot, gets down very low with his right knee almost on the grass, swings his right arm forward along the grass and lets go, follows through")},
 "gk_smother": {"a": (smother_a, "both", "man in gloves diving forward low at someone's feet: from a crouch he springs forward and down, arms stretched out ahead of him, gloved hands reaching low, he lands flat on his front on the grass and smothers whatever is under his gloves, staying down where he lands"),
                "b": (smother_b, "both", "man in gloves diving forward low at someone's feet: springs forward with arms reaching out low, lands on his side on the grass and curls round his gloved hands, staying down where he lands"),
                "c": (smother_c, "both", "man in gloves throwing himself down at someone's feet as a barrier: drops forward and down onto his side on the grass with his top leg and top arm spread out wide to block, staying down where he lands")},
 "gk_throw": {"a": (throw_a, "right", "man in gloves throwing overarm like a javelin: holding something round in his right glove, he takes his right arm back behind his head, left arm pointing forward, steps onto his left foot and whips his right arm over the top, letting go high in front of him, follows through"),
              "b": (throw_b, "right", "man in gloves making a long overarm throw: holding something round in his right glove, a run of two steps, right arm right back behind his head, left arm pointing ahead, then he whips his right arm over the top with a big stride and lets go, follows through"),
              "c": (throw_c, "right", "man in gloves slinging sidearm: holding something round in his right glove at his right hip, he steps onto his left foot and slings his right arm round flat at hip height, letting go out in front, follows through across his body")},
}
BAD = ("ball", " pass", "shot", "shoot", " it ", " it,", " it.", "catch", "save", "goalkeeper")


def markers(frames):
    """strip the marker keys and say at which frame each peaks"""
    out, mk = [], {}
    for i, f in enumerate(frames):
        f = dict(f)
        for k in ("ev", "drop"):
            x = f.pop(k, 0.)
            if x > mk.get(k, (-1, 0.))[1]: mk[k] = (i, x)
        out.append(f)
    return out, {k: i for k, (i, x) in mk.items() if x > .3}


def build(move, v):
    fn, hand, words = MOVES[move][v]
    fr, hold = g.smooth(fn({}), 14)
    fr, mk = markers(fr)
    return fr + [dict(fr[-1])], hold, mk, hand, words


def one(move, v, view, dry=False, reseed=0):
    d = os.path.join(OUT, "%s_%s" % (move, v), view)
    if os.path.exists(d + "/meta.json") and not dry: return move, v, view, "kept"
    frames, hold, mk, hand, words = build(move, v)
    face = FACE[view]
    st, first, kps, off = g.place("france", "keeper", frames, face)
    words = (FRONTW if view == "front" else BACKW) + REAL + words + ", alone on the grass"
    for x in BAD: assert x not in " " + words.lower() + " ", (x, words)
    if dry:
        os.makedirs(os.path.join(OUT, "_dry"), exist_ok=True)
        g.stick([first] + kps, 96).save(os.path.join(OUT, "_dry", "%s_%s_%s.png" % (move, v, view)))
        return move, v, view, "dry", mk
    seed = 1998 + 61 + sum(map(ord, move)) * 3 + ord(v) * 7 + (0 if view == "front" else 500) + reseed * 977
    ims, _ = pl.pose_frames(st, first, kps, DESC, words[:900], face, seed=seed, tag="v017_gkmoves_%s_%s_%s" % (move, v, view))
    ims = [pl.lone(im, 25) for im in ims][:len(kps)]
    ims, kps = ims[:14], kps[:14]
    os.makedirs(d, exist_ok=True)
    for k, im in enumerate(ims): im.save(d + "/f%02d.png" % k)
    json.dump(kps, open(d + "/kps.json", "w"))
    json.dump(dict(move=move, variant=v, view=view, facing=face, frames=len(ims), loop=False, dt=.06, hold=hold, ev=mk.get("ev", -1), drop=mk.get("drop", -1),
                   hand=hand, words=words, offset=off, seed=seed, reseed=reseed), open(d + "/meta.json", "w"), indent=1)
    return move, v, view, len(ims)


if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if not a.startswith("--")] or list(MOVES)
    op = dict(a[2:].split("=", 1) if "=" in a else (a[2:], "1") for a in sys.argv[1:] if a.startswith("--"))
    views = [op["view"]] if "view" in op else ["front", "back"]
    vs = op["only"].split(",") if "only" in op else ["a", "b", "c"]
    jobs = [(m, v, w) for m in av for v in vs for w in views]
    print(len(jobs), "jobs", flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "14"))) as ex:
        for r in cf.as_completed([ex.submit(one, *j, "dry" in op, int(op.get("seed", 0))) for j in jobs]):
            try: print(*r.result(), flush=True)
            except Exception as e: print("FAILED", repr(e)[:300], flush=True)
