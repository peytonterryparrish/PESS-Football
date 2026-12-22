"""v0.27 (switch celeb27): five more celebrations for the man who scored, drawn facing the camera (he always turns to it: PFPresent.cpp GoalScene).

  python Tools/wc98/celeb27.py dry  [take ...]                 stick figures (free), takes/france/celeb27/_dry
  python Tools/wc98/celeb27.py draw [take ...] [--seed=N]      ArtWork/wc98/takes/france/celeb27/<take>_R/south

  aero    arms out wide, an aeroplane banking left and right
  cradle  rocks a baby in his arms, side to side
  knees   down on both knees, leaning back, arms up to the sky
  dance   the corner-flag dance: a hand on his hip, the other in the air, hips swinging
  ear     a hand to his ear: let me hear you
Made as the tackles are (tackle23.py): posed in metres, drawn by PixelLab on the outfield's base figure. In the game the first eight drawings play once
and the last five go round."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import tackle23 as T
T.OUT = os.path.join(T.ROOT, "ArtWork", "wc98", "takes", "france", "celeb27"); T.FACES = ["south"]; T.LOW = (); K = T.K
ST = dict(lean=2, l_hip=3, l_knee=6, r_hip=0, r_knee=5, l_sh=2, r_sh=2, l_el=22, r_el=22, l_shabd=10, r_shabd=10)
def arms(b, **k): return dict(dict(ST, l_shabd=86, r_shabd=86, l_sh=0, r_sh=0, l_el=6, r_el=6, roll=b, l_hip=6, l_knee=14, r_hip=6, r_knee=14, l_abd=8, r_abd=8), **k)
def baby(b): return dict(ST, l_sh=42, r_sh=36, l_el=98, r_el=104, l_shabd=8, r_shabd=8, roll=b * .5, twist=b * 1.6, side=0, head=10, l_hip=8, l_knee=16, r_hip=8, r_knee=16, l_abd=8, r_abd=8)
def kn(a, l): return dict(lean=l, l_hip=-4, r_hip=-4, l_knee=100, r_knee=100, l_abd=10, r_abd=10, l_sh=a, r_sh=a, l_shabd=34 if a < 90 else -26, r_shabd=34 if a < 90 else -26, l_el=10, r_el=10, head=-16)
def dn(s): return dict(ST, roll=9 * s, twist=10 * s, r_sh=158 + 8 * s, r_shabd=16, r_el=30 + 14 * s, l_sh=-14, l_shabd=48, l_el=100, l_hip=10 + 8 * s, l_knee=20 + 16 * s, r_hip=10 - 8 * s, r_knee=20 - 14 * s, l_abd=9, r_abd=9)
def er(b): return dict(ST, twist=-10, roll=b, lean=8, r_sh=62, r_shabd=62, r_el=142, l_sh=8, l_shabd=52, l_el=24, l_abd=10, r_abd=10, l_hip=8, l_knee=14, r_hip=8, r_knee=14, head=0)
w = ", then keeps going, facing the viewer, happy, celebrating a goal"
T.T = dict(
    aero=dict(ev=-1, keys=[K(0, **ST), K(1.6, **arms(0, l_shabd=54, r_shabd=54)), K(3, **arms(0)), K(5, **arms(17, l_knee=30, l_hip=16)), K(7.2, **arms(-17, r_knee=30, r_hip=16)), K(9, **arms(15, l_knee=28, l_hip=15)), K(11, **arms(-15, r_knee=28, r_hip=15)), K(12, **arms(-4))],
        words="stands facing the viewer and spreads both arms straight out wide to the sides like the wings of an aeroplane, tilts his whole body to one side and then to the other, banking like a plane" + w),
    cradle=dict(ev=-1, keys=[K(0, **ST), K(2, **baby(0)), K(4, **baby(11)), K(6, **baby(-11)), K(8, **baby(11)), K(10, **baby(-11)), K(12, **baby(9))],
        words="stands facing the viewer, folds both forearms in front of his stomach as if holding a baby and rocks his arms gently from side to side" + w),
    knees=dict(ev=-1, keys=[K(0, **ST), K(1.4, lean=14, l_hip=40, r_hip=36, l_knee=70, r_knee=66, l_abd=8, r_abd=8, l_sh=20, r_sh=20, l_shabd=30, r_shabd=30, l_el=30, r_el=30), K(3, **kn(40, 4)), K(5, **kn(140, -12)), K(7, **kn(160, -16)), K(8.5, **kn(150, -10)), K(10, **kn(162, -16)), K(12, **kn(152, -11))],
        words="drops down onto both knees on the grass facing the viewer, leans his upper body back and throws both arms up high to the sky with open hands, stays kneeling and shakes his arms" + w),
    dance=dict(ev=-1, keys=[K(0, **ST), K(2, **dn(0)), K(4, **dn(1)), K(6, **dn(-1)), K(8, **dn(1)), K(10, **dn(-1)), K(12, **dn(.8))],
        words="dances on the spot facing the viewer, left hand on his hip, right arm raised above his head, swinging his hips from side to side" + w),
    ear=dict(ev=-1, keys=[K(0, **ST), K(2.5, **er(0)), K(4.5, **er(-5)), K(6.5, **er(3)), K(8.5, **er(-5)), K(10.5, **er(3)), K(12, **er(-4))],
        words="stands facing the viewer and cups his right hand behind his right ear, elbow out, leaning forward to listen to the crowd, left arm held out to the side" + w))
T.ORDER = list(T.T); T.FEET = {t: ["R"] for t in T.ORDER}
if __name__ == "__main__":
    s = open(os.path.join(HERE, "tackle23.py"), encoding="utf-8").read(); exec(compile(s[s.index('if __name__ == "__main__":'):].replace("v023_tackle", "v027_celeb"), "celeb27", "exec"), dict(vars(T), __name__="__main__"))
