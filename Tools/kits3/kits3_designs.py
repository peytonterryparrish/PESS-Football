"""v0.18 kits3 (ship state on; -pfnokits3 puts the v0.17 strips back): the strips of the nations the owner named
("Belgium has the old kits ... Mexico ... Netherlands, Bulgaria, Paraguay, Nigeria, Spain, Denmark, South Africa, France ...
Argentina, Colombia") drawn again, closer to his kit sheets (ArtSource/Owner_1998_2nd IMG_2112-2146), at the scale the match
draws them (a shirt is about 27 x 25 pixels). Same strip layout and layers as kits2 (Tools/coupe/kits2_designs.py); only the
nations changed here are written, to GameData/Kits/kits3/<nation>_<home|away|keeper>.png and kits3/kits3.json. The game
reads a kits3 strip where one exists and the kits2 one otherwise.

  python -I Tools/kits3/kits3_designs.py [nation ...]

Maker's marks are never drawn: Denmark's chevrons (sleeves, shorts, socks) are left off and its sleeves stay plain white;
the three-stripe shoulder trims on the Dutch, Spanish and Colombian sheets become one plain shoulder tape.
Argentina, Paraguay and France already matched their sheets in the match (the old pictures were on the menu cards, see
Tools/kits3/README.txt): they are not redrawn. France stays as the takes draw it."""
import json, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "coupe"))
import kits2_designs as KD
from kits2_designs import (Kit, hx, vstripes, band, sides, region, collar, sash, zigzag, chevrons, crest, yoke, line, ring,
                           sl_band, sl_zig, WHITE, BLACK, NAVY, RED, GREEN, GOLD)
ROOT = KD.ROOT
OUT = os.path.join(ROOT, "GameData", "Kits", "kits3")

# ---------------------------------------------------------------------------------------------------------- layers
def curve(col, pts, width, front=None):
    """a stroke along a polyline of (phi, v) points, `width` degrees wide (v counts 180 degrees a unit, as `line`)"""
    P = [np.array([p, v * 180.]) for p, v in pts]
    segs = []
    for a, b in zip(P[:-1], P[1:]):
        d = b - a; L = float(np.hypot(*d)); segs.append((a, d / L, L))
    def f(phi, v):
        if front and not (front[0] <= phi <= front[1]): return None
        q = np.array([phi, v * 180.])
        for a, u, L in segs:
            w = q - a; t = float(w @ u)
            if -width / 2 <= t <= L + width / 2 and abs(w[0] * u[1] - w[1] * u[0]) < width / 2: return col
        return None
    return f

def wedge(col, p_top, v_top, p_bot, v_bot, w_top, w_bot):
    """a tapering band from (p_top, v_top) to (p_bot, v_bot), w_top degrees wide at the top, w_bot at the bottom; mirrored
    on both sides of the chest (p_* are the right-hand side's |phi|)"""
    def f(phi, v):
        if not (min(v_top, v_bot) <= v <= max(v_top, v_bot)): return None
        t = (v - v_top) / (v_bot - v_top); c = p_top + (p_bot - p_top) * t; w = w_top + (w_bot - w_top) * t
        return col if abs(abs(phi) - c) < w / 2 else None
    return f

def raglan(col, p_neck=16., p_arm=86., v_arm=.34):
    """raglan shoulders: everything above the seam from the collar (|phi| p_neck, v 0) to the armpit (p_arm, v_arm)"""
    def f(phi, v):
        a = abs(phi)
        if a > 180 - p_neck: a = 180 - a if a > 90 else a   # the back: the seam mirrors round
        if a <= p_neck: return None
        s = min(1., (a - p_neck) / (p_arm - p_neck))
        return col if v < v_arm * s else None
    return f

def side_panel(col, p_top, p_bot, v0=.18, p_out=118.):
    """a panel down the side seam, from |phi| p_top at v0 widening to p_bot at the hem, out to p_out"""
    def f(phi, v):
        if v < v0: return None
        t = (v - v0) / (1 - v0); inner = p_top + (p_bot - p_top) * t
        return col if inner <= abs(phi) <= p_out else None
    return f

def edge(col, p_top, p_bot, w, v0=.18):
    """the piping along a side panel's inner edge"""
    def f(phi, v):
        if v < v0: return None
        t = (v - v0) / (1 - v0); inner = p_top + (p_bot - p_top) * t
        return col if inner - w <= abs(phi) < inner else None
    return f

def teeth(col, v_top, v_bot, period, phase=0., p_lim=(0, 180), slope=0.):
    """a row of teeth pointing down: the band from v_top (+ slope * |phi|/90) down to a sawtooth reaching v_bot"""
    def f(phi, v):
        a = abs(phi)
        if not (p_lim[0] <= a <= p_lim[1]): return None
        off = slope * a / 90.
        tri = 1 - abs((((a + phase) / period) % 1.) - .5) * 2      # 1 at a tooth's tip, 0 between
        return col if v_top + off <= v < v_top + off + (v_bot - v_top) * tri else None
    return f

def tone(col, fn):
    return region(col, fn)

def sl_teeth(c1, c2, a0, a1, n=3):
    """sleeve teeth (Bulgaria's, Nigeria's cuffs): alternating c1 / c2 blocks along the sleeve"""
    def f(a, p):
        if not (a0 <= a < a1): return None
        k = int((a - a0) / (a1 - a0) * n * 2 + (p + 180) / 45.)
        return c1 if k % 2 == 0 else c2
    return f

D = {}

# Belgium, IMG_2131: black wedges edged gold from the armpits down to a V at mid-chest, gold and black stripes along the
# shoulders, the sleeves black with gold teeth; black collar edged gold; black shorts with gold and red side stripes; red
# socks with black and gold tops
BR, BY = "#D02028", "#F0C818"
D["belgium"] = dict(
    home=Kit(BR, [wedge(BLACK, 84, .18, 24, .60, 24, 12), wedge(BY, 74, .18, 16, .60, 7, 6), wedge(BY, 94, .18, 34, .62, 5, 4),
                  curve(BY, [(-16, .02), (-46, .06), (-84, .14)], 6.), curve(BY, [(16, .02), (46, .06), (84, .14)], 6.),
                  curve(BLACK, [(-20, .06), (-50, .10), (-86, .19)], 5.), curve(BLACK, [(20, .06), (50, .10), (86, .19)], 5.),
                  collar(BLACK, .07, .09, BLACK), region(BY, lambda p, v: abs(p) < 14 and .07 <= v < .09), crest(BY, BLACK)],
             sleeve_l=[sl_band(BLACK, .0, .30), sl_zig(BY, .26, .38, .06, 40.)], cuff=BLACK, cuff_a=.86,
             shorts=BLACK, shorts_l=[sides(BY, 82, 87), sides(BR, 87, 91), sides(BY, 91, 96)], socks=BR,
             socks_l=[band(BLACK, .0, .05), band(BY, .05, .08), band(BLACK, .08, .10)], number=BY, src="IMG_2131", trim=BLACK),
    away=Kit(WHITE, [wedge(BR, 84, .18, 24, .60, 24, 12), wedge(BLACK, 74, .18, 16, .60, 6, 5),
                     curve(BR, [(-16, .02), (-46, .06), (-84, .14)], 6.), curve(BR, [(16, .02), (46, .06), (84, .14)], 6.),
                     collar(BR, .07, .09, BR), region(BLACK, lambda p, v: abs(p) < 14 and .07 <= v < .09), crest(BY, BLACK)],
             sleeve_l=[sl_band(BR, .0, .30), sl_zig(BLACK, .26, .38, .06, 40.)], cuff=BR, cuff_a=.86, shorts=BR,
             shorts_l=[sides(BLACK, 82, 88), sides(BY, 88, 92)], socks=BR, socks_l=[band(BLACK, .0, .05), band(WHITE, .05, .08)], number=BR,
             trim=BR, derived=True, note="derived: the home design on white: red wedges edged black, red sleeves, red shorts and socks"),
)

# Mexico, IMG_2133: the stone calendar in a lighter green on the green, the face at its centre; white collar with red and
# green tips; white, red and green cuffs; white shorts with green and red side stripes; red socks with white and green tops
MX, MXL = "#13724A", "#2E9A60"
D["mexico"] = dict(
    home=Kit(MX, [ring(MXL, 0., .56, 50., .30, .07), ring(MXL, 0., .56, 32., .19, .09), ring(MXL, 0., .56, 13., .08, .3),
                  region(MXL, lambda p, v: abs(p) < 4 and .5 < v < .62), region(MXL, lambda p, v: 60 < abs(p) < 66 and v > .3),
                  collar(WHITE, .06, .09, MX), region(RED, lambda p, v: 4 < abs(p) < 14 and v < .04), crest(WHITE, RED)],
             sleeve_l=[sl_band(WHITE, .80, .86), sl_band(RED, .86, .90), sl_band(WHITE, .90, .94)], cuff=MX, cuff_a=.94,
             shorts=WHITE, shorts_l=[sides(MX, 82, 87), sides(RED, 87, 92)], socks=RED,
             socks_l=[band(WHITE, .02, .05), band(MX, .05, .08), band(WHITE, .08, .10)], number=WHITE, src="IMG_2133", trim=WHITE),
    away=Kit(WHITE, [ring("#D8DCD8", 0., .56, 50., .30, .07), ring("#D8DCD8", 0., .56, 32., .19, .09), collar(MX, .06, .09, WHITE),
                     region(RED, lambda p, v: 4 < abs(p) < 14 and v < .04), crest(MX, RED)],
             sleeve_l=[sl_band(MX, .80, .86), sl_band(RED, .86, .90)], cuff=MX, cuff_a=.94, shorts=MX, shorts_l=[sides(WHITE, 82, 87), sides(RED, 87, 92)],
             socks=RED, socks_l=[band(MX, .02, .05), band(WHITE, .05, .08)], number=MX, trim=MX, derived=True,
             note="derived: the home design on white, the calendar in pale grey, green collar and cuffs, green shorts, red socks"),
)

# Netherlands, IMG_2130: orange with darker orange arrows down the front, a dark shoulder tape (the sheet's stripes, one
# plain band), white collar with a black V; white, black and white cuffs; white shorts with orange and black side
# stripes; orange socks with black and white tops
NO, NOD, NOT = "#F07018", "#D85C10", "#A84410"
D["netherlands"] = dict(
    home=Kit(NO, [chevrons(NOD, .26, .07, .45, .30, 1.01, (-80, 80)), curve(NOT, [(-18, .02), (-52, .07), (-88, .14)], 5.),
                  curve(NOT, [(18, .02), (52, .07), (88, .14)], 5.), collar(WHITE, .06, .09, BLACK),
                  region(BLACK, lambda p, v: abs(p) < 18 and .06 <= v < .075), crest(BLACK, WHITE)],
             sleeve_l=[sl_band(WHITE, .80, .85), sl_band(BLACK, .85, .89), sl_band(WHITE, .89, .93)], cuff=NO, cuff_a=.93,
             shorts=WHITE, shorts_l=[sides(NO, 82, 87), sides(BLACK, 87, 91)], socks=NO,
             socks_l=[band(BLACK, .0, .05), band(WHITE, .05, .08), band(BLACK, .08, .10)], number=WHITE, src="IMG_2130", trim=WHITE),
    away=Kit(WHITE, [chevrons("#E6E6E6", .26, .07, .45, .30, 1.01, (-80, 80)), curve(NO, [(-18, .02), (-52, .07), (-88, .14)], 5.),
                     curve(NO, [(18, .02), (52, .07), (88, .14)], 5.), collar(NO, .06, .09, BLACK), crest(NO, BLACK)],
             sleeve_l=[sl_band(NO, .80, .85), sl_band(BLACK, .85, .89)], cuff=WHITE, cuff_a=.93, shorts=NO,
             shorts_l=[sides(WHITE, 82, 87), sides(BLACK, 87, 91)], socks=WHITE, socks_l=[band(NO, .0, .05), band(BLACK, .05, .08)], number=NO,
             trim=NO, derived=True, note="derived: the home design on white, orange shoulder tape, collar and cuffs, orange shorts, white socks"),
)

# Bulgaria, IMG_2129: white, with a broad band of red and green teeth hanging from the collar and over the shoulders; green
# collar; green, red and white cuffs; green shorts with red and white side stripes; white socks with green and red tops
BG = "#108A50"
D["bulgaria"] = dict(
    home=Kit(WHITE, [yoke(BG, .09), teeth(BG, .06, .30, 22., 0., (0, 180), .10), teeth(RED, .06, .20, 22., 11., (0, 180), .10),
                     collar(BG, .07, .09, WHITE), crest(GOLD, BG)],
             sleeve_l=[sl_teeth(BG, RED, .0, .36, 2), sl_band(BG, .82, .87), sl_band(RED, .87, .90), sl_band(WHITE, .90, .94)], cuff=BG, cuff_a=.94,
             shorts=BG, shorts_l=[sides(RED, 82, 87), sides(WHITE, 87, 92)], socks=WHITE,
             socks_l=[band(BG, .02, .05), band(RED, .05, .08), band(BG, .08, .10)], number=BG, src="IMG_2129", trim=BG),
    away=Kit(RED, [yoke(BG, .09), teeth(BG, .06, .30, 22., 0., (0, 180), .10), teeth(WHITE, .06, .20, 22., 11., (0, 180), .10),
                   collar(BG, .07, .09, RED), crest(GOLD, BG)],
             sleeve_l=[sl_teeth(BG, WHITE, .0, .36, 2), sl_band(BG, .82, .87), sl_band(WHITE, .87, .90)], cuff=BG, cuff_a=.94, shorts=BG,
             shorts_l=[sides(WHITE, 82, 87), sides(RED, 87, 92)], socks=RED, socks_l=[band(BG, .02, .05), band(WHITE, .05, .08)], number=WHITE,
             trim=BG, derived=True, note="derived: the home design on red, green and white teeth, green shorts, red socks"),
)

# Nigeria, IMG_2127: green with white panels down both sides, widening to the hem, darker green slashes down the front,
# the white collar and cuffs cut with green teeth; green shorts with a white side stripe; green socks with two white bands
NG, NGD = "#128A48", "#0E7038"
D["nigeria"] = dict(
    home=Kit(NG, [region(NGD, lambda p, v: abs(p) < 54 and v > .3 and (p * .9 + 140 * v) % 46 < 7), side_panel(WHITE, 80, 44, .2, 120),
                  collar(WHITE, .07, .09, WHITE), zigzag(NG, .03, 18., .0, .04, (-30, 30)), crest(WHITE, BLACK)],
             sleeve_l=[sl_teeth(WHITE, NG, .70, .94, 2)], cuff=WHITE, cuff_a=.94, shorts=NG, shorts_l=[sides(WHITE, 84, 92)], socks=NG,
             socks_l=[band(WHITE, .02, .05), band(WHITE, .07, .10)], number=WHITE, src="IMG_2127", trim=WHITE),
    away=Kit(WHITE, [side_panel(NG, 80, 44, .2, 120), collar(NG, .07, .09, NG), zigzag(WHITE, .03, 18., .0, .04, (-30, 30)), crest(NG, BLACK)],
             sleeve_l=[sl_teeth(NG, WHITE, .70, .94, 2)], cuff=NG, cuff_a=.94, shorts=NG, shorts_l=[sides(WHITE, 84, 92)], socks=WHITE,
             socks_l=[band(NG, .02, .05), band(NG, .07, .10)], number=NG, trim=NG, derived=True,
             note="derived: the home design reversed: white with green side panels, green collar and cuffs, green shorts, white socks"),
)

# Spain, IMG_2126: red with navy panels down both sides edged in gold, a gold and navy shoulder tape (one plain band for the
# sheet's stripes), navy collar tipped gold; navy cuffs piped gold; navy shorts with gold and red side stripes; navy socks
# with red, gold and red tops
ER, EY, EN = "#D02028", "#F0C018", "#1B2E78"
D["spain"] = dict(
    home=Kit(ER, [side_panel(EN, 82, 56, .16, 120), edge(EY, 82, 56, 6., .16), curve(EY, [(-16, .02), (-50, .07), (-88, .15)], 6.),
                  curve(EY, [(16, .02), (50, .07), (88, .15)], 6.), collar(EN, .07, .09, EN), region(EY, lambda p, v: abs(p) < 16 and .07 <= v < .085),
                  crest(EY, EN)],
             sleeve_l=[sl_band(EN, .80, .86), sl_band(EY, .86, .89)], cuff=EN, cuff_a=.89, shorts=EN,
             shorts_l=[sides(EY, 82, 87), sides(ER, 87, 91)], socks=EN, socks_l=[band(ER, .02, .05), band(EY, .05, .08), band(ER, .08, .11)],
             number=EY, src="IMG_2126", trim=EN),
    away=Kit(WHITE, [side_panel(ER, 82, 56, .16, 120), edge(EY, 82, 56, 6., .16), curve(ER, [(-16, .02), (-50, .07), (-88, .15)], 6.),
                     curve(ER, [(16, .02), (50, .07), (88, .15)], 6.), collar(ER, .07, .09, ER), crest(ER, EY)],
             sleeve_l=[sl_band(ER, .80, .86), sl_band(EY, .86, .89)], cuff=ER, cuff_a=.89, shorts=EN,
             shorts_l=[sides(ER, 82, 87), sides(EY, 87, 91)], socks=EN, socks_l=[band(ER, .02, .05), band(EY, .05, .08)], number=ER, trim=ER,
             derived=True, note="derived: the home design on white: red side panels edged gold, red shoulder tape, navy shorts and socks"),
)

# Denmark, IMG_2124: red with white raglan sleeves and a white collar; red, white and red cuffs; white shorts; red socks with
# a white top. The sheet's chevrons (sleeves, shorts, socks) are a maker's mark: left off, the sleeves and shorts plain,
# a plain red side stripe on the shorts
DR = "#C82030"
D["denmark"] = dict(
    home=Kit(DR, [raglan(WHITE, 16., 88., .36), collar(WHITE, .07, .09, DR), region(DR, lambda p, v: 7 < abs(p) < 16 and v < .03),
                  crest(WHITE, "#901018")],
             sleeve=WHITE, sleeve_l=[sl_band(DR, .82, .86), sl_band(WHITE, .86, .89), sl_band(DR, .89, .93)], cuff=WHITE, cuff_a=.93,
             shorts=WHITE, shorts_l=[sides(DR, 84, 92)], socks=DR, socks_l=[band(WHITE, .04, .08)], number=WHITE, src="IMG_2124", trim=WHITE,
             note="the sheet's sleeve, shorts and sock chevrons are a maker's mark: left off, plain white raglan sleeves and a plain red side stripe instead"),
    away=Kit("#C4C6CC", [raglan(DR, 16., 88., .36), collar(DR, .07, .09, "#C4C6CC"), crest(DR, WHITE)],
             sleeve=DR, sleeve_l=[sl_band("#C4C6CC", .82, .86), sl_band(DR, .86, .89)], cuff="#C4C6CC", cuff_a=.89, shorts=DR,
             shorts_l=[sides(WHITE, 84, 92)], socks=DR, socks_l=[band(WHITE, .04, .08)], number=DR, trim=DR, derived=True,
             note="derived: the home design on silver-grey: red raglan sleeves and collar, red shorts and socks (white clashed with Croatia)"),
)

# South Africa, IMG_2122: white, with green, gold and black sweeps rising from the hem on his right across the front, a
# green sweep over his right shoulder and a green, gold and black one down his left side; his right sleeve green, his left
# black, both cuffed gold; green collar tipped gold; green shorts with a gold side stripe; white socks with green and gold tops
ZG, ZY = "#0E7A40", "#F0B818"
D["south-africa"] = dict(
    home=Kit(WHITE, [curve(ZG, [(-100, .95), (-60, .80), (-20, .70), (14, .64)], 14.), curve(ZY, [(-100, .82), (-62, .70), (-24, .62), (8, .56)], 7.),
                     curve(BLACK, [(-100, .73), (-64, .62), (-30, .55)], 6.),
                     curve(ZG, [(-24, .03), (-62, .12), (-88, .30), (-100, .5)], 12.), curve(ZY, [(-34, .10), (-70, .22), (-92, .44)], 5.),
                     curve(ZG, [(30, .04), (64, .16), (86, .40), (96, .62)], 11.), curve(ZY, [(40, .14), (70, .30), (86, .52)], 5.),
                     curve(BLACK, [(48, .24), (74, .40), (88, .60)], 5.),
                     collar(ZG, .06, .09, WHITE), region(ZY, lambda p, v: 8 < abs(p) < 18 and v < .04), crest(ZG, ZY)],
             sleeve_l=[lambda a, p: ZG if p < 0 else BLACK, lambda a, p: ZY if a > .84 else None], cuff=ZY, cuff_a=.92,
             shorts=ZG, shorts_l=[sides(ZY, 84, 91)], socks=WHITE, socks_l=[band(ZG, .02, .05), band(ZY, .05, .08), band(ZG, .08, .10)],
             number=BLACK, src="IMG_2122", trim=ZG),
    away=Kit("#F0C018", [curve(ZG, [(-100, .95), (-60, .80), (-20, .70), (14, .64)], 14.), curve(BLACK, [(-100, .82), (-62, .70), (-24, .62), (8, .56)], 6.),
                         curve(ZG, [(-24, .03), (-62, .12), (-88, .30), (-100, .5)], 12.), curve(ZG, [(30, .04), (64, .16), (86, .40), (96, .62)], 11.),
                         curve(BLACK, [(48, .24), (74, .40), (88, .60)], 5.), collar(ZG, .06, .09, "#F0C018"), crest(ZG, BLACK)],
             sleeve_l=[lambda a, p: ZG if p < 0 else BLACK, lambda a, p: WHITE if a > .84 else None], cuff=WHITE, cuff_a=.92, shorts=BLACK,
             shorts_l=[sides(ZG, 84, 91)], socks=WHITE, socks_l=[band(ZG, .02, .05), band(BLACK, .05, .08)], number=BLACK, trim=ZG, derived=True,
             note="derived: the home sweeps on gold, green and black, black shorts, white socks"),
)

# Colombia, IMG_2140: yellow with faint darker stripes, a navy shoulder tape (one plain band for the sheet's stripes), navy
# collar with red and yellow tips; navy and red cuffs; navy shorts with red and yellow side stripes; red socks with navy and
# yellow tops
CY, CN = "#F0D018", "#1B2E78"
D["colombia"] = dict(
    home=Kit(CY, [vstripes("#E2C410", 24., 6., 0.), curve(CN, [(-16, .02), (-50, .07), (-88, .15)], 6.), curve(CN, [(16, .02), (50, .07), (88, .15)], 6.),
                  collar(CN, .07, .09, CN), region(RED, lambda p, v: 8 < abs(p) < 18 and v < .03), region(CY, lambda p, v: 3 < abs(p) < 8 and v < .03),
                  crest(CN, RED)],
             sleeve_l=[sl_band(CN, .80, .85), sl_band(RED, .85, .89), sl_band(CN, .89, .93)], cuff=CY, cuff_a=.93,
             shorts=CN, shorts_l=[sides(RED, 82, 87), sides(CY, 87, 92)], socks=RED,
             socks_l=[band(CN, .02, .05), band(CY, .05, .08), band(CN, .08, .10)], number=CN, src="IMG_2140", trim=CN),
)

def strip_changes():
    """which kits differ from their kits2 strip"""
    out = {}
    for nat, kits in D.items():
        for kd, k in kits.items():
            old = os.path.join(ROOT, "GameData", "Kits", "%s_%s.png" % (nat, kd))
            a = np.array(Image.open(old).convert("RGBA"))[:57] if os.path.exists(old) else None
            out["%s_%s" % (nat, kd)] = None if a is None else int((np.abs(a.astype(int) - k.strip()[:57].astype(int)).sum(2) > 0).sum())
    return out

def write(nations=None):
    os.makedirs(OUT, exist_ok=True)
    mp = os.path.join(OUT, "kits3.json")
    meta = json.load(open(mp)).get("nations", {}) if os.path.exists(mp) else {}
    for nat, kits in D.items():
        if nations and nat not in nations: continue
        m = {}
        for kd, k in kits.items():
            Image.fromarray(k.strip(), "RGBA").save(os.path.join(OUT, "%s_%s.png" % (nat, kd)), optimize=True)
            first, second, two = k.dominant()
            h = lambda c: "#%02X%02X%02X" % tuple(c)
            m[kd] = dict(shirt=h(first), trim=h(second), shorts=h(k.shorts), socks=h(k.socks), number=h(k.number),
                         pattern=("solid", "vertical", "hoops", "halves")[k.pattern or (1 if two else 0)], source=k.src, derived=k.derived, note=k.note)
        meta[nat] = m
        print(nat, ", ".join("%s %s/%s" % (kd, m[kd]["shirt"], m[kd]["trim"]) for kd in m))
    json.dump({"about": "v0.18 kits3 (ship state on, -pfnokits3): the strips redrawn closer to the owner's sheets; each strip's colours "
                        "for KitsClash, the referee and the HUD (over kits2.json). Tools/kits3/kits3_designs.py", "nations": meta}, open(mp, "w"), indent=1)

if __name__ == "__main__":
    write([a for a in sys.argv[1:]] or None)
