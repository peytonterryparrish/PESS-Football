"""v0.17 kits2: each nation's home, away and keeper kit, reduced by hand from the owner's kit sheets
(ArtSource/Owner_1998_2nd IMG_2112-2152) and keeper T-poses (IMG_2215 Brazil, 2229 England, 2230 USA, 2231 Spain,
2233 Nigeria), to a 64 x 64 strip the runtime samples (see kits2.py for the layout).

  python -I Tools/coupe/kits2_designs.py [nation ...]   -> GameData/Kits/<nation>_<home|away|keeper>.png, kits2.json

Coordinates a design is written in:
  torso   phi  -180..180 degrees round the body, 0 = chest centre, +90 = the player's left side (the viewer's right
               when he faces you), +-180 = back centre; v 0 = collar .. 1 = hem
  sleeve  a    0 = shoulder .. 1 = cuff; phi the side as above
  shorts  phi as the torso; v 0 = waist .. 1 = hem
  socks   v    0 = top (the band under the knee) .. 1 = the boot
At ~47 x 97 px a stripe must be 3-4 px (about 25 degrees of the front), a collar 2 rows, a cuff or sock band 1-2 rows;
a crest is a 3 x 4 px two-colour dab on the left breast.
No FIFA, France 98, trophy, mascot or sponsor marks: the sheets' "FIFA WORLD CUP FRANCE 1998" text and logo, and the
maker's marks, are never copied."""
import json, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
KITS = os.path.join(ROOT, "GameData", "Kits")

def hx(s):
    s = s.lstrip("#"); return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))

# ---------------------------------------------------------------------------------------------------------- layers
def vstripes(col, period, width, offset=0., back=True):
    """vertical stripes every `period` degrees, `width` wide, one centred on `offset`"""
    def f(phi, v):
        if not back and abs(phi) > 100: return None
        return col if ((phi - offset + width / 2) % period) < width else None
    return f

def band(col, v0, v1, front=None):
    """a horizontal band (chest band, hoop); front=(a, b) limits it to that phi range"""
    def f(phi, v):
        if front and not (front[0] <= phi <= front[1]): return None
        return col if v0 <= v < v1 else None
    return f

def sides(col, a, b=180., v0=0., v1=1.):
    """side panels: |phi| between a and b"""
    return lambda phi, v: col if a <= abs(phi) <= b and v0 <= v <= v1 else None

def region(col, fn):
    return lambda phi, v: col if fn(phi, v) else None

def checks(c1, c2, cell_deg, cell_v, phi0, phi1, v0=0., v1=1.):
    """a checkerboard between phi0..phi1 and v0..v1"""
    def f(phi, v):
        if not (phi0 <= phi <= phi1 and v0 <= v <= v1): return None
        i = int(np.floor((phi - phi0) / cell_deg)); j = int(np.floor((v - v0) / cell_v))
        return c1 if (i + j) % 2 == 0 else c2
    return f

def collar(col, depth=.07, vneck=0., vcol=None):
    """the collar: the top rows all round; vneck: the front opening's depth (in v), in vcol"""
    def f(phi, v):
        if v < depth: return col
        if vneck and abs(phi) < 14 and v < depth + vneck * (1 - abs(phi) / 14): return vcol or col
        return None
    return f

def sash(col, width=.16, slope=.9, c=0., front_only=True):
    """a diagonal across the front, from the player's right shoulder down to his left hip (slope > 0) or mirrored"""
    def f(phi, v):
        if front_only and abs(phi) > 95: return None
        x = phi / 90.
        return col if abs(v - (.5 + slope * x * .5 + c)) < width / 2 else None
    return f

def zigzag(col, amp=.06, period=30., v0=.3, v1=.5, front=(-180, 180)):
    """a jagged flash: between two zigzag lines"""
    def f(phi, v):
        if not (front[0] <= phi <= front[1]): return None
        tri = abs(((phi / period) % 1.) - .5) * 2 * amp
        return col if v0 + tri <= v < v1 + tri else None
    return f

def diamonds(c1, c2, du=30., dv=.18, phi0=-180, phi1=180, v0=0., v1=1.):
    """harlequin diamonds"""
    def f(phi, v):
        if not (phi0 <= phi <= phi1 and v0 <= v <= v1): return None
        a = phi / du + v / dv; b = phi / du - v / dv
        return c1 if (int(np.floor(a)) + int(np.floor(b))) % 2 == 0 else c2
    return f

def chevrons(col, period=.18, width=.07, slope=.25, v0=0., v1=1., front=(-95, 95)):
    def f(phi, v):
        if not (front[0] <= phi <= front[1] and v0 <= v <= v1): return None
        return col if ((v - abs(phi) / 90. * slope) % period) < width else None
    return f

def crest(c_main, c_acc, phi=(30., 47.), v=(.13, .30)):
    """the crest dab, 3 x 4 px on the left breast: accent top row and centre, main round it"""
    def f(p, vv):
        if not (phi[0] <= p < phi[1] and v[0] <= vv < v[1]): return None
        i = int((p - phi[0]) / (phi[1] - phi[0]) * 3); j = int((vv - v[0]) / (v[1] - v[0]) * 4)
        if j == 0: return c_acc
        if j == 3 and i != 1: return None
        return c_acc if (i == 1 and j == 2) else c_main
    return f

def yoke(col, v1=.2, amp=0., period=30., front=None):
    """shoulder blocks: the top of the shirt down to v1 (a zigzag edge when amp), leaving the collar to its own layer"""
    def f(phi, v):
        if front and not (front[0] <= abs(phi) <= front[1]): return None
        tri = abs(((phi / period) % 1.) - .5) * 2 * amp if amp else 0.
        return col if v < v1 + tri else None
    return f

def line(col, p0, v0, p1, v1, width):
    """a straight stripe from (p0, v0) to (p1, v1), `width` degrees wide across it"""
    d = np.array([p1 - p0, (v1 - v0) * 180.]); L = np.hypot(*d); d = d / L
    def f(phi, v):
        q = np.array([phi - p0, (v - v0) * 180.]); t = q @ d
        if not (-2 <= t <= L + 2): return None
        return col if abs(q[0] * d[1] - q[1] * d[0]) < width / 2 else None
    return f

def splash(cols, blobs):
    """paint splash: blobs (phi, v, r_phi, r_v), coloured in turn from cols"""
    def f(phi, v):
        for i, (p, vv, rp, rv) in enumerate(blobs):
            if ((phi - p) / rp) ** 2 + ((v - vv) / rv) ** 2 < 1: return cols[i % len(cols)]
        return None
    return f

SPLASH = [(-40, .30, 16, .09), (25, .52, 20, .1), (-15, .78, 14, .07), (60, .25, 12, .08), (-70, .62, 14, .1),
          (5, .14, 9, .05), (45, .82, 12, .07), (-55, .9, 10, .05), (80, .55, 10, .08), (-90, .2, 10, .07),
          (150, .4, 20, .12), (-140, .7, 18, .1), (120, .8, 14, .08), (-160, .25, 14, .08)]

def ring(col, pc, vc, rp, rv, w):
    """a ring round (pc, vc): Mexico's calendar"""
    def f(phi, v):
        r = np.hypot((phi - pc) / rp, (v - vc) / rv)
        return col if abs(r - 1) < w else None
    return f

def sl_band(col, a0, a1):
    """a band round the sleeve between a0 and a1 (0 shoulder .. 1 cuff)"""
    return lambda a, p: col if a0 <= a < a1 else None

def sl_flame(c1, c2, a0=.25, a1=.85):
    """flames along the sleeve (Japan's): tongues of c1 edged in c2 rising from the cuff"""
    def f(a, p):
        if not (a0 <= a <= a1): return None
        t = (a - a0) / (a1 - a0); tri = abs(((p / 40.) % 1.) - .5) * 2
        if tri < t * 1.05 - .05: return c1
        if tri < t * 1.05 + .08: return c2
        return None
    return f

def sl_zig(col, a0, a1, amp=.06, period=40.):
    def f(a, p):
        tri = abs(((p / period) % 1.) - .5) * 2 * amp
        return col if a0 + tri <= a < a1 + tri else None
    return f

# ---------------------------------------------------------------------------------------------------------- a kit
class Kit:
    def __init__(self, shirt, torso=(), sleeve=None, sleeve_l=(), cuff=None, cuff_a=.82, shorts="#F4F4F4", shorts_l=(),
                 socks="#F4F4F4", socks_l=(), number="#181818", src="", derived=False, note="", trim=None, pattern=0):
        h = lambda c: hx(c) if isinstance(c, str) else c
        self.shirt = h(shirt); self.torso = list(torso); self.sleeve = h(sleeve) if sleeve else None; self.sleeve_l = list(sleeve_l)
        self.cuff = h(cuff) if cuff else None; self.cuff_a = cuff_a
        self.shorts = h(shorts); self.shorts_l = list(shorts_l); self.socks = h(socks); self.socks_l = list(socks_l)
        self.number = h(number); self.src = src; self.derived = derived; self.note = note
        self.trim = h(trim) if trim else None; self.pattern = pattern

    def strip(self):
        S = np.zeros((64, 64, 4), np.uint8); S[..., 3] = 255
        h = lambda c: hx(c) if isinstance(c, str) else c
        def paint(y0, y1, base, layers, coord):
            for y in range(y0, y1):
                for x in range(64):
                    a, b = coord(x, y); col = base
                    for f in layers:
                        r = f(a, b)
                        if r is not None: col = h(r)
                    S[y, x, :3] = col
        # torso: x = U/4 (U 128 = chest), y = V/8
        paint(0, 32, self.shirt, self.torso, lambda x, y: ((x + .5) / 64 * 360 - 180, (y + .5) / 32))
        # sleeve: x = along, y = side; the torso pattern carries on where the sleeve meets it unless sleeve layers say
        sl = self.sleeve or self.shirt
        lay = list(self.sleeve_l) + ([lambda a, phi: self.cuff if a >= self.cuff_a else None] if self.cuff else [])
        paint(32, 40, sl, [(lambda f: (lambda a, phi: f(a, phi)))(f) for f in lay], lambda x, y: ((x + .5) / 64, (y - 32 + .5) / 8 * 360 - 180))
        paint(40, 48, self.shorts, self.shorts_l, lambda x, y: ((x + .5) / 64 * 360 - 180, (y - 40 + .5) / 8))
        paint(48, 56, self.socks, self.socks_l, lambda x, y: ((x + .5) / 64 * 360 - 180, (y - 48 + .5) / 8))
        S[56, 0, :3] = self.number
        # rows 57-63: a legend for the board (not read by the game): shirt, trim, shorts, socks, number
        for i, c in enumerate((self.shirt, self.dominant()[1], self.shorts, self.socks, self.number)):
            S[58:63, 2 + i * 12:12 + i * 12, :3] = c
        return S

    def dominant(self):
        """the strip's shirt colour and its second colour (for KitsClash, the referee and the HUD)"""
        S = self._torso_pixels()
        cols, cnt = np.unique(S.reshape(-1, 3), axis=0, return_counts=True); o = np.argsort(-cnt)
        first = tuple(int(c) for c in cols[o[0]])
        second = tuple(int(c) for c in cols[o[1]]) if len(o) > 1 and cnt[o[1]] > .12 * cnt[o[0]] else (self.trim or first)
        return first, second, (len(o) > 1 and cnt[o[1]] > .25 * cnt[o[0]])

    def _torso_pixels(self):
        out = []
        for y in range(2, 32):
            for x in range(12, 52):   # the front and sides the camera sees most
                phi, v = (x + .5) / 64 * 360 - 180, (y + .5) / 32; col = self.shirt
                for f in self.torso:
                    r = f(phi, v)
                    if r is not None: col = hx(r) if isinstance(r, str) else r
                out.append(col)
        return np.array(out, np.uint8)

# ---------------------------------------------------------------------------------------------------------- nations
WHITE, BLACK, NAVY = "#F4F4F4", "#181818", "#1B2E68"
D = {}

# Brazil, IMG_2113 home; keeper IMG_2215
BRY, BRG, BRB = "#F8DC1C", "#0A8A3C", "#1C4FC4"
D["brazil"] = dict(
    home=Kit(BRY, [collar(BRG, .08, .10, BRY), region(BRY, lambda p, v: abs(p) < 9 and .02 < v < .08), crest(BRB, BRG)],
             cuff=BRG, cuff_a=.80, sleeve_l=[lambda a, p: BRY if a >= .93 else None],
             shorts=BRB, shorts_l=[sides(WHITE, 78, 84), sides(WHITE, 90, 96)], socks=WHITE,
             socks_l=[band(BRG, .0, .09), band(BRY, .09, .16)], number=BRG, src="IMG_2113", trim=BRG),
    away=Kit("#2450C8", [collar(BRY, .07, .10, "#2450C8"), crest(BRB, BRY)], cuff=BRY, cuff_a=.86, shorts=WHITE,
             shorts_l=[sides(BRB, 86, 94)], socks="#2450C8", socks_l=[band(BRY, .0, .08), band(BRG, .08, .13)], number=WHITE,
             derived=True, note="derived: the 1998 change kit, blue with yellow trim, white shorts, blue socks", trim=BRY),
    keeper=Kit("#14A03C", [diamonds("#0E7A30", "#14A03C", 34., .22), sides("#0B5E26", 82, 98), collar(BRY, .07, .08, BRY),
                           region(BRY, lambda p, v: 52 < abs(p) < 60 and .05 < v < .35), crest(BRB, BRY)],
               sleeve="#14A03C", sleeve_l=[lambda a, p: BRY if .28 < a < .36 else None, lambda a, p: "#0E7A30" if (a * 6) % 1 < .35 else None],
               cuff=BLACK, cuff_a=.94, shorts=BLACK, shorts_l=[sides("#14A03C", 84, 92)], socks="#14A03C",
               socks_l=[band(BRY, .0, .07), band(WHITE, .07, .12)], number=WHITE, src="IMG_2215", trim=BRY),
)

# Argentina, IMG_2143
ARS, ARK = "#78B8E8", "#101010"
D["argentina"] = dict(
    home=Kit(WHITE, [vstripes(ARS, 50., 25., 25.), collar(ARK, .08, .08, ARK), crest("#78B8E8", "#E8B020")],
             sleeve_l=[lambda a, p: ARS if ((p + 12.5) % 50) < 25 else None], cuff=ARK, cuff_a=.84,
             shorts=ARK, shorts_l=[sides(ARS, 80, 86), sides(WHITE, 86, 92), sides(ARS, 92, 98)], socks=WHITE,
             socks_l=[band(ARS, .0, .05), band(ARK, .05, .1), band(ARS, .1, .15)], number=ARK, src="IMG_2143", trim=ARS, pattern=1),
    away=Kit(NAVY, [collar(ARS, .08, .08, NAVY), sides(ARS, 84, 96), crest(ARS, "#E8B020")], cuff=ARS, cuff_a=.86, shorts=NAVY,
             shorts_l=[sides(ARS, 86, 94)], socks=NAVY, socks_l=[band(ARS, .0, .08), band(WHITE, .08, .13)], number=WHITE, derived=True,
             note="derived: the 1998 change kit, navy with sky-blue collar, cuffs and side stripe, navy shorts and socks", trim=ARS),
    keeper=Kit("#F0D018", [zigzag("#108A50", .06, 45., .34, .54), collar("#108A50", .07, .06, "#108A50"), crest(ARS, "#E8B020")],
               sleeve_l=[lambda a, p: "#108A50" if .45 < a < .62 else None], cuff=BLACK, cuff_a=.94, shorts=BLACK,
               shorts_l=[sides("#F0D018", 86, 94)], socks="#F0D018", socks_l=[band(BLACK, .0, .07), band("#108A50", .07, .12)],
               number=BLACK, note="design: 1998 zigzag flash, yellow with a green and black chest zigzag", trim="#108A50"),
)

# Croatia, IMG_2144 home and IMG_2152 away (the only away sheet)
HR, HB, HN = "#E02030", "#2048C0", "#1B2E78"
D["croatia"] = dict(
    home=Kit(WHITE, [checks(HR, WHITE, 18., .125, -112., 8., .08, 1.01), collar(HB, .07, .07, HB),
                     region(HR, lambda p, v: .07 <= v < .09), crest(HR, "#E8B020")],
             sleeve_l=[lambda a, p: (HR if (int(a * 4) + int((p + 180) / 30)) % 2 == 0 else WHITE) if p < 0 else None],
             cuff=HB, cuff_a=.84, shorts=WHITE, shorts_l=[checks(HR, WHITE, 10., .2, 70., 100., 0., 1.01)], socks=HB,
             socks_l=[checks(HR, WHITE, 30., .06, -180., 180., 0., .12)], number=HN, src="IMG_2144", trim=HR, pattern=3),
    away=Kit(HB, [checks(HR, WHITE, 8., .085, 38., 54., .1, 1.01), checks(HR, WHITE, 8., .085, -54., -38., .1, 1.01),
                  collar(WHITE, .07, .07, WHITE), region(HR, lambda p, v: .07 <= v < .09), crest(HR, WHITE)],
             cuff=WHITE, cuff_a=.84, sleeve_l=[lambda a, p: HR if .78 < a < .84 else None], shorts=HB,
             shorts_l=[checks(HR, WHITE, 8., .2, 80., 100., 0., 1.01)], socks=HB, socks_l=[band(HR, .0, .05), band(WHITE, .05, .1)],
             number=WHITE, src="IMG_2152", trim=HR),
    keeper=Kit("#18A8B0", [diamonds("#0E7A80", "#18A8B0", 26., .16, -95., 95.), collar(BLACK, .07, .06, BLACK), crest(HR, WHITE)],
               cuff=BLACK, cuff_a=.94, sleeve_l=[lambda a, p: "#0E7A80" if .2 < a < .5 else None], shorts=BLACK,
               shorts_l=[sides("#18A8B0", 86, 94)], socks=BLACK, socks_l=[band("#18A8B0", .0, .1)], number=WHITE,
               note="design: 1998 diamond harlequin, teal on teal, black shorts and socks", trim="#0E7A80"),
)

# USA, IMG_2137 home; keeper IMG_2230
UR, UN = "#C82030", "#1B2E68"
D["usa"] = dict(
    home=Kit(WHITE, [band(UR, .28, .44), band(UN, .26, .28), region(UN, lambda p, v: abs(p) > 62 and v > .5 - (abs(p) - 62) / 200 and abs(p) < 118),
                     collar(WHITE, .05, .08, WHITE), region(UN, lambda p, v: .05 <= v < .075), region(UR, lambda p, v: abs(p) < 10 and .075 <= v < .1),
                     crest(UN, UR, v=(.1, .26))],
             cuff=UN, cuff_a=.82, sleeve_l=[lambda a, p: UR if .9 < a else None], shorts=UN,
             shorts_l=[sides(UR, 82, 88), sides(WHITE, 88, 94)], socks=WHITE, socks_l=[band(UR, .0, .05), band(UN, .05, .1), band(UR, .1, .14)],
             number=UN, src="IMG_2137", trim=UR),
    away=Kit(UR, [band(WHITE, .28, .44), band(UN, .26, .28), collar(UN, .07, .08, UN), crest(UN, WHITE, v=(.1, .26))],
             cuff=UN, cuff_a=.84, shorts=UN, shorts_l=[sides(WHITE, 84, 92)], socks=WHITE,
             socks_l=[band(UN, .0, .06), band(UR, .06, .11)], number=UN, derived=True,
             note="derived: the home design reversed, red with a white chest band, navy shorts, white socks", trim=WHITE),
    keeper=Kit("#2A3AD0", [zigzag(UR, .09, 26., .18, .30), zigzag(BLACK, .09, 26., .30, .38), zigzag(UR, .09, 26., .52, .62),
                           zigzag(BLACK, .09, 26., .62, .68), collar(BLACK, .07, .07, BLACK), crest(UN, UR, v=(.1, .26))],
               sleeve_l=[lambda a, p: UR if .3 < a < .4 or .6 < a < .7 else (BLACK if .4 <= a < .45 or .7 <= a < .75 else None)],
               cuff=BLACK, cuff_a=.94, shorts=BLACK, shorts_l=[sides("#2A3AD0", 82, 88), sides(UR, 88, 94)], socks=BLACK,
               socks_l=[band(UR, .0, .06), band("#2A3AD0", .06, .11)], number=WHITE, src="IMG_2230", trim=UR),
)

# France: the takes are drawn in it (IMG_2121, the blue shirt with the red chest band), kept as drawn
FB, FR = "#2048C8", "#D42430"
D["france"] = dict(
    home=Kit(FB, [band(FR, .30, .40), band(WHITE, .29, .30), band(WHITE, .40, .41), collar(WHITE, .07, .07, FB), crest(WHITE, FR)],
             cuff=WHITE, cuff_a=.86, shorts=WHITE, shorts_l=[sides(FB, 86, 94)], socks=FR, socks_l=[band(FB, .0, .06), band(WHITE, .06, .1)],
             number=WHITE, src="IMG_2121", trim=FR),
    away=Kit(WHITE, [band(FB, .30, .40), band(FR, .40, .42), collar(FB, .07, .07, WHITE), crest(FB, FR)], cuff=FB, cuff_a=.86,
             shorts=WHITE, shorts_l=[sides(FB, 86, 94)], socks=FR, socks_l=[band(FB, .0, .06)], number=FB, derived=True,
             note="derived: the home design on white, blue chest band", trim=FB),
    keeper=Kit("#F0C818", [zigzag("#2048C8", .07, 28., .44, .56, front=(40, 140)), zigzag("#2048C8", .07, 28., .44, .56, front=(-140, -40)),
                           collar(BLACK, .07, .06, BLACK), crest(FB, FR)],
               cuff=BLACK, cuff_a=.94, shorts=BLACK, shorts_l=[sides("#9C9C9C", 86, 94)], socks="#F0C818",
               socks_l=[band(BLACK, .0, .06), band("#9C9C9C", .06, .1)], number=BLACK,
               note="design: the keeper as drawn, yellow with the blue side flash", trim="#2048C8"),
)

FIRST4 = ("brazil", "argentina", "croatia", "usa")

def gk(base, layers, accent, crest_l, sleeve_l=(), shorts=BLACK, shorts_side=None, socks=None, socks_l=None, number=None,
       src="", note="", collar_c=BLACK):
    """a keeper kit in the 1998 templates: base shirt, its design layers, collar, crest; black shorts and cuffs"""
    socks = socks or base
    return Kit(base, list(layers) + [collar(collar_c, .07, .06, collar_c), crest_l], sleeve_l=list(sleeve_l), cuff=BLACK, cuff_a=.94,
               shorts=shorts, shorts_l=[sides(shorts_side or base, 86, 94)], socks=socks,
               socks_l=socks_l if socks_l is not None else [band(BLACK, .0, .07), band(accent, .07, .11)],
               number=number or (BLACK if luma_hex(base) > 150 else WHITE), src=src, note=note, trim=accent)

def luma_hex(c):
    r, g, b = hx(c); return .299 * r + .587 * g + .114 * b

def derived(note):
    return dict(derived=True, note="derived: " + note)

GOLD, RED, GREEN = "#E8B020", "#D02430", "#108A50"

# Scotland, IMG_2114
SN = "#1B2550"
D["scotland"] = dict(
    home=Kit(SN, [collar(WHITE, .07, .08, SN), crest("#F0C818", WHITE)], cuff=WHITE, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(SN, 86, 94)], socks=SN, socks_l=[band(RED, .0, .05), band(WHITE, .05, .09)], number=WHITE,
             src="IMG_2114", trim=WHITE),
    away=Kit("#F2C61E", [collar(SN, .07, .08, SN), crest(SN, WHITE)], cuff=SN, cuff_a=.88, shorts=SN, shorts_l=[sides("#F2C61E", 86, 94)],
             socks=SN, socks_l=[band("#F2C61E", .0, .06)], number=SN, trim=SN,
             **derived("the change kit in the home design's colours reversed: yellow, navy collar and cuffs, navy shorts and socks")),
    keeper=gk("#D8252C", [diamonds("#A81820", "#D8252C", 30., .2, -95., 95.)], WHITE, crest("#F0C818", WHITE),
              note="design: 1998 diamond harlequin, red on red"),
)

# Morocco, IMG_2115
MG = "#108A50"
D["morocco"] = dict(
    home=Kit(MG, [band(RED, .30, .40), band(WHITE, .28, .30), band(WHITE, .40, .42), collar(WHITE, .07, .08, MG), crest(RED, GOLD)],
             cuff=WHITE, cuff_a=.86, sleeve_l=[sl_band(RED, .92, 1.01)], shorts=MG, shorts_l=[sides(RED, 84, 90), sides(WHITE, 90, 96)],
             socks=RED, socks_l=[band(MG, .0, .05), band(WHITE, .05, .09)], number=WHITE, src="IMG_2115", trim=RED),
    away=Kit(WHITE, [band(MG, .30, .40), band(RED, .40, .42), collar(MG, .07, .08, WHITE), crest(RED, MG)], cuff=MG, cuff_a=.86,
             shorts=RED, shorts_l=[sides(WHITE, 86, 94)], socks=MG, socks_l=[band(WHITE, .0, .06)], number=MG, trim=MG,
             **derived("the home design on white: green chest band, red shorts, green socks")),
    keeper=gk("#30B8E8", [splash(["#1B2E68", WHITE], SPLASH)], "#1B2E68", crest(RED, GOLD), note="design: 1998 paint splash, sky blue with navy and white"),
)

# Norway, IMG_2116
NR = "#D42430"
D["norway"] = dict(
    home=Kit(NR, [collar(WHITE, .07, .08, NR), crest(WHITE, NAVY)], cuff=WHITE, cuff_a=.84, sleeve_l=[sl_band(NAVY, .9, 1.01)],
             shorts=WHITE, shorts_l=[sides(NAVY, 84, 90), sides(NR, 90, 96)], socks=NR, socks_l=[band(NAVY, .0, .05), band(WHITE, .05, .09)],
             number=WHITE, src="IMG_2116", trim=WHITE),
    away=Kit(NAVY, [collar(WHITE, .07, .08, NR), crest(NR, WHITE)], cuff=WHITE, cuff_a=.84, sleeve_l=[sl_band(NR, .9, 1.01)], shorts=NAVY,
             shorts_l=[sides(NR, 86, 94)], socks=NAVY, socks_l=[band(NR, .0, .05), band(WHITE, .05, .09)], number=WHITE, trim=WHITE,
             **derived("navy (the flag's blue) with white and red trim, navy shorts and socks; a white change kit clashed with Croatia's")),
    keeper=gk("#2CA858", [band(WHITE, .32, .42), band(NAVY, .30, .32), band(NAVY, .42, .44)], WHITE, crest(NR, WHITE),
              note="design: 1998 plain with a chest band, green with a white band edged navy"),
)

# Italy, IMG_2117
IB = "#1C50D0"
D["italy"] = dict(
    home=Kit(IB, [collar(WHITE, .06, .08, IB), region(GREEN, lambda p, v: -10 < p < -3 and v < .06), region(RED, lambda p, v: 3 < p < 10 and v < .06),
                  crest(WHITE, GOLD)], cuff=WHITE, cuff_a=.9, shorts=WHITE, shorts_l=[sides(IB, 86, 94)], socks=IB,
             socks_l=[band(WHITE, .0, .05)], number=WHITE, src="IMG_2117", trim=WHITE),
    away=Kit(WHITE, [collar(IB, .06, .08, WHITE), crest(IB, GOLD)], cuff=IB, cuff_a=.9, shorts=IB, shorts_l=[sides(WHITE, 86, 94)],
             socks=WHITE, socks_l=[band(IB, .0, .06)], number=IB, trim=IB, **derived("white with blue collar and cuffs, blue shorts, white socks")),
    keeper=gk("#A8A8AC", [band(BLACK, .32, .40), band(WHITE, .40, .42)], WHITE, crest(IB, GOLD),
              note="design: 1998 plain with a chest band, silver grey with a black band"),
)

# Chile, IMG_2118: the white and blue flash over his right shoulder
CR, CB = "#D02430", "#1C4CB8"
D["chile"] = dict(
    home=Kit(CR, [line(WHITE, -20, .0, -95, .55, 14.), line(CB, -34, .0, -105, .5, 6.), collar(WHITE, .07, .08, CB), crest(WHITE, CB)],
             cuff=WHITE, cuff_a=.88, sleeve_l=[sl_band(CB, .84, .88)], shorts=CB, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE,
             socks_l=[band(CR, .0, .05), band(CB, .05, .09)], number=WHITE, src="IMG_2118", trim=WHITE),
    away=Kit(WHITE, [line(CR, -20, .0, -95, .55, 14.), line(CB, -34, .0, -105, .5, 6.), collar(CR, .07, .08, CB), crest(CR, CB)],
             cuff=CR, cuff_a=.88, shorts=CB, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE, socks_l=[band(CR, .0, .05), band(CB, .05, .09)],
             number=CR, trim=CR, **derived("the home design on white, the shoulder flash in red and blue")),
    keeper=gk("#E86090", [zigzag(BLACK, .07, 30., .40, .48), zigzag(WHITE, .07, 30., .48, .51)], BLACK, crest(WHITE, CB),
              note="design: 1998 zigzag flash, pink with a black and white chest zigzag"),
)

# Cameroon, IMG_2119
KG, KY = "#14633A", "#F0C818"
D["cameroon"] = dict(
    home=Kit(KG, [collar(KY, .07, .08, KG), crest(KY, RED)], sleeve_l=[sl_band(RED, .10, .18), sl_band(KY, .18, .24)], cuff=KY, cuff_a=.9,
             shorts=RED, shorts_l=[sides(KY, 84, 90), sides(KG, 90, 96)], socks=KY, socks_l=[band(KG, .0, .05), band(RED, .05, .08)],
             number=KY, src="IMG_2119", trim=KY),
    away=Kit(KY, [collar(KG, .07, .08, KY), crest(KG, RED)], sleeve_l=[sl_band(RED, .10, .18), sl_band(KG, .18, .24)], cuff=KG, cuff_a=.9,
             shorts=RED, shorts_l=[sides(KG, 86, 94)], socks=KG, socks_l=[band(KY, .0, .06)], number=KG, trim=KG,
             **derived("the home design on yellow, green collar and shoulder stripes, red shorts, green socks")),
    keeper=gk("#9C70D8", [yoke(BLACK, .16, .05, 40.)], KY, crest(KY, RED), collar_c=KY,
              note="design: 1998 shoulder blocks, lilac with a jagged black yoke"),
)

# Austria, IMG_2120
AR = "#C42028"
D["austria"] = dict(
    home=Kit(WHITE, [collar(BLACK, .07, .08, BLACK), region(AR, lambda p, v: .07 <= v < .09 and abs(p) < 40), crest(AR, BLACK)],
             sleeve_l=[lambda a, p: (BLACK if p < 0 else None) if .05 < a < .7 else None, lambda a, p: AR if p < 0 and .3 < a < .4 else None],
             cuff=BLACK, cuff_a=.88, shorts=BLACK, shorts_l=[sides(AR, 84, 90), sides(WHITE, 90, 96)], socks=WHITE,
             socks_l=[band(BLACK, .0, .04), band(AR, .04, .08), band(BLACK, .08, .11)], number=BLACK, src="IMG_2120", trim=BLACK),
    away=Kit(AR, [collar(WHITE, .07, .08, WHITE), crest(WHITE, BLACK)], sleeve_l=[lambda a, p: (BLACK if p < 0 else None) if .05 < a < .7 else None],
             cuff=WHITE, cuff_a=.88, shorts=BLACK, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE, socks_l=[band(AR, .0, .05), band(BLACK, .05, .08)],
             number=WHITE, trim=WHITE, **derived("red with the black right sleeve panel, white collar, black shorts, white socks")),
    keeper=gk("#50B0F0", [zigzag(BLACK, .08, 28., .22, .30), zigzag(BLACK, .08, 28., .60, .66)], AR, crest(AR, BLACK),
              note="design: 1998 zigzag flash, sky blue with two black zigzags"),
)

# South Africa, IMG_2122: green, gold and black sweeps from his left hip up over the right shoulder
ZG, ZY = "#0E7A40", "#F0B818"
D["south-africa"] = dict(
    home=Kit(WHITE, [line(ZG, 95, .95, -70, .05, 16.), line(ZY, 95, .78, -60, -.05, 7.), line(BLACK, 95, .7, -50, -.08, 4.),
                     collar(ZG, .07, .08, ZY), crest(ZG, ZY)], sleeve_l=[lambda a, p: ZG if p < 0 and .3 < a < .6 else None],
             cuff=ZG, cuff_a=.88, shorts=ZG, shorts_l=[sides(ZY, 86, 94)], socks=WHITE,
             socks_l=[band(ZG, .0, .05), band(ZY, .05, .09)], number=BLACK, src="IMG_2122", trim=ZG),
    away=Kit("#F0C018", [line(ZG, 95, .95, -70, .05, 16.), line(BLACK, 95, .78, -60, -.05, 5.), collar(ZG, .07, .08, ZG), crest(ZG, BLACK)],
             cuff=ZG, cuff_a=.88, shorts=BLACK, shorts_l=[sides(ZG, 86, 94)], socks=WHITE, socks_l=[band(ZG, .0, .06)], number=BLACK,
             trim=ZG, **derived("the home sweep on gold, black shorts, white socks")),
    keeper=gk("#D02830", [zigzag(ZY, .07, 34., .36, .44), zigzag(ZG, .07, 34., .44, .50)], ZY, crest(ZG, ZY),
              note="design: 1998 zigzag flash, red with a gold and green zigzag"),
)

# Saudi Arabia, IMG_2123
SG = "#108A50"
D["saudi-arabia"] = dict(
    home=Kit(WHITE, [collar(SG, .07, .08, SG), yoke(SG, .1, .06, 30., front=(40, 180)), crest(SG, GOLD)],
             sleeve_l=[lambda a, p: SG if (int(a * 7) % 2 == 0 and a < .7) else None], cuff=SG, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(SG, 84, 88), sides(SG, 92, 96)], socks=WHITE, socks_l=[band(SG, .0, .04), band(SG, .07, .1)], number=SG,
             src="IMG_2123", trim=SG),
    away=Kit(SG, [collar(WHITE, .07, .08, WHITE), yoke(WHITE, .1, .06, 30., front=(40, 180)), crest(WHITE, GOLD)],
             sleeve_l=[lambda a, p: WHITE if (int(a * 7) % 2 == 0 and a < .7) else None], cuff=WHITE, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(SG, 86, 94)], socks=WHITE, socks_l=[band(SG, .0, .06)], number=WHITE, trim=WHITE,
             **derived("the home design on green, white trim, white shorts and socks")),
    keeper=gk("#F07818", [zigzag(WHITE, .08, 28., .38, .46)], WHITE, crest(SG, GOLD), note="design: 1998 zigzag flash, orange with a white zigzag"),
)

# Denmark, IMG_2124 (the sheet's chevrons down the sleeves and shorts are the maker's mark: left off, a plain shoulder
# stripe and side stripe instead)
DR = "#C82030"
D["denmark"] = dict(
    home=Kit(DR, [collar(WHITE, .07, .08, DR), line(WHITE, -22, .0, -92, .08, 3.), line(WHITE, 22, .0, 92, .08, 3.), crest(WHITE, "#901018")],
             sleeve_l=[sl_band(WHITE, .0, .1)], cuff=WHITE, cuff_a=.9, shorts=WHITE, shorts_l=[sides(DR, 86, 94)], socks=DR,
             socks_l=[band(WHITE, .0, .04)], number=WHITE, src="IMG_2124", trim=WHITE,
             note="the sheet's sleeve and shorts chevrons are a maker's mark: a plain white shoulder stripe and side stripe instead"),
    away=Kit("#C4C6CC", [collar(DR, .07, .08, DR), line(DR, -22, .0, -92, .08, 3.), line(DR, 22, .0, 92, .08, 3.), crest(DR, WHITE)],
             sleeve_l=[sl_band(DR, .0, .1)], cuff=DR, cuff_a=.9, shorts=DR, shorts_l=[sides(WHITE, 86, 94)], socks=DR,
             socks_l=[band(WHITE, .0, .05)], number=DR, trim=DR,
             **derived("silver-grey with red trim, red shorts and socks; a white change kit clashed with Croatia's, a navy one with Norway's")),
    keeper=gk("#1CB098", [yoke("#12806E", .2, .06, 24.), yoke(BLACK, .12, .04, 24.)], WHITE, crest(WHITE, "#901018"),
              sleeve_l=[sl_band("#12806E", .0, .3)], note="design: 1998 shoulder blocks, teal-green with black and dark teal jagged shoulders"),
)

# Spain, IMG_2126; keeper IMG_2231
ER, EY, EN = "#D02028", "#F0C018", "#1B2E78"
D["spain"] = dict(
    home=Kit(ER, [sides(EN, 62, 118, .18, 1.01), sides(EY, 60, 62, .2, 1.01), collar(EN, .07, .08, EN), region(EY, lambda p, v: .07 <= v < .085),
                  crest(EY, EN)], cuff=EN, cuff_a=.88, sleeve_l=[sl_band(EY, .86, .88)], shorts=EN,
             shorts_l=[sides(ER, 84, 89), sides(EY, 89, 91), sides(ER, 91, 96)], socks=EN, socks_l=[band(ER, .0, .04), band(EY, .04, .07), band(ER, .07, .1)],
             number=EY, src="IMG_2126", trim=EN),
    away=Kit(WHITE, [sides(ER, 60, 63, .2, 1.01), sides(EY, 63, 65, .2, 1.01), collar(ER, .07, .08, ER), crest(ER, EY)], cuff=ER, cuff_a=.88,
             shorts=EN, shorts_l=[sides(ER, 86, 94)], socks=EN, socks_l=[band(ER, .0, .04), band(EY, .04, .07)], number=ER, trim=ER,
             **derived("white with red and gold side piping, navy shorts and socks")),
    keeper=gk("#20B8C8", [zigzag(EY, .08, 26., .14, .22, front=(30, 180)), zigzag(EY, .08, 26., .14, .22, front=(-180, -30)),
                          zigzag(EN, .08, 26., .22, .27, front=(30, 180)), zigzag(EN, .08, 26., .22, .27, front=(-180, -30)),
                          zigzag("#1890A0", .1, 26., .55, .7)],
              EY, crest(EY, ER), sleeve_l=[sl_zig(EY, .3, .4), sl_zig(EN, .4, .45)], shorts=EN, shorts_side=EY, socks=EN,
              socks_l=[band(ER, .0, .04), band(EY, .04, .07), band(ER, .07, .1)], number=WHITE, src="IMG_2231", collar_c=EN),
)

# Nigeria, IMG_2127; keeper IMG_2233
NG = "#128A48"
D["nigeria"] = dict(
    home=Kit(NG, [collar(WHITE, .05, .06, WHITE), zigzag(WHITE, .05, 30., .03, .07), region("#0E7038", lambda p, v: abs(p) < 60 and (p + 120 * v) % 60 < 8),
                  crest(WHITE, BLACK)], sleeve_l=[sl_zig(WHITE, .8, .86, .05, 40.)], cuff=WHITE, cuff_a=.92, shorts=NG,
             shorts_l=[sides(WHITE, 84, 88), sides(WHITE, 92, 96)], socks=NG, socks_l=[band(WHITE, .0, .04), band(WHITE, .07, .1)], number=WHITE,
             src="IMG_2127", trim=WHITE),
    away=Kit(WHITE, [collar(NG, .05, .06, NG), zigzag(NG, .05, 30., .03, .07), crest(NG, BLACK)], sleeve_l=[sl_zig(NG, .8, .86, .05, 40.)],
             cuff=NG, cuff_a=.92, shorts=NG, shorts_l=[sides(WHITE, 86, 94)], socks=NG, socks_l=[band(WHITE, .0, .05)], number=NG, trim=NG,
             **derived("the home design on white, green zigzag collar and cuffs, green shorts and socks")),
    keeper=gk("#8A30D0", [zigzag(BLACK, .1, 24., .16, .24), zigzag(BLACK, .1, 24., .44, .50), zigzag("#6A20A8", .1, 24., .70, .76)],
              "#8A30D0", crest(WHITE, NG), sleeve_l=[sl_zig(BLACK, .35, .45)], socks=BLACK,
              socks_l=[band("#8A30D0", .0, .05), band(WHITE, .05, .08)], number=WHITE, src="IMG_2233", collar_c=NG),
)

# Paraguay, IMG_2128
PR, PB = "#D02430", "#2048C0"
D["paraguay"] = dict(
    home=Kit(WHITE, [vstripes(PR, 40., 20., 20.), collar(PB, .07, .08, WHITE), crest(PB, "#F0C818")], sleeve_l=[lambda a, p: PR if ((p + 10) % 40) < 20 else None],
             cuff=PB, cuff_a=.86, shorts=PB, shorts_l=[sides(WHITE, 84, 90)], socks=PB, socks_l=[band(PR, .0, .04), band(WHITE, .04, .07), band(PR, .07, .1)],
             number=PB, src="IMG_2128", trim=PR, pattern=1),
    away=Kit("#F0C818", [collar(PB, .07, .08, PR), crest(PB, PR)], cuff=PB, cuff_a=.88, sleeve_l=[sl_band(PR, .84, .88)], shorts=PB,
             shorts_l=[sides(WHITE, 86, 94)], socks=PB, socks_l=[band(PR, .0, .05), band(WHITE, .05, .08)], number=PB, trim=PB,
             **derived("gold (the crest's star) with blue and red trim, blue shorts and socks; sky blue clashed with Argentina, white and blue "
                       "with the white-and-blue and the red sides")),
    keeper=gk("#50B0F0", [diamonds("#2C88D0", "#50B0F0", 30., .2, -95., 95.)], BLACK, crest(PB, "#F0C818"),
              note="design: 1998 diamond harlequin, sky blue with darker blue diamonds"),
)

# Bulgaria, IMG_2129: the green and red teeth over the shoulders
BG = "#108A50"
D["bulgaria"] = dict(
    home=Kit(WHITE, [yoke(RED, .17, .07, 24.), yoke(BG, .11, .07, 24.), collar(BG, .07, .08, WHITE), crest(GOLD, BG)],
             sleeve_l=[sl_band(BG, .0, .12), sl_band(RED, .12, .2)], cuff=BG, cuff_a=.9, shorts=BG,
             shorts_l=[sides(WHITE, 84, 88), sides(RED, 88, 92), sides(WHITE, 92, 96)], socks=WHITE, socks_l=[band(BG, .0, .04), band(RED, .04, .07)],
             number=BG, src="IMG_2129", trim=BG),
    away=Kit(RED, [yoke(WHITE, .17, .07, 24.), yoke(BG, .11, .07, 24.), collar(BG, .07, .08, RED), crest(GOLD, BG)],
             sleeve_l=[sl_band(BG, .0, .12), sl_band(WHITE, .12, .2)], cuff=BG, cuff_a=.9, shorts=BG, shorts_l=[sides(WHITE, 86, 94)], socks=RED,
             socks_l=[band(BG, .0, .05), band(WHITE, .05, .08)], number=WHITE, trim=BG,
             **derived("the home design on red, green and white teeth, green shorts, red socks")),
    keeper=gk("#A8A8AC", [zigzag(BG, .08, 30., .30, .38), zigzag(RED, .08, 30., .38, .41)], BG, crest(GOLD, BG),
              note="design: 1998 zigzag flash, grey with a green and red zigzag"),
)

# Netherlands, IMG_2130
NO = "#F07018"
D["netherlands"] = dict(
    home=Kit(NO, [collar(WHITE, .05, .08, BLACK), region(BLACK, lambda p, v: .05 <= v < .075), crest(BLACK, WHITE)], cuff=WHITE, cuff_a=.86,
             sleeve_l=[sl_band(BLACK, .84, .86)], shorts=WHITE, shorts_l=[sides(NO, 84, 90), sides(BLACK, 90, 92)], socks=NO,
             socks_l=[band(BLACK, .0, .04), band(WHITE, .04, .07)], number=WHITE, src="IMG_2130", trim=WHITE),
    away=Kit(WHITE, [collar(NO, .05, .08, BLACK), region(BLACK, lambda p, v: .05 <= v < .075), crest(NO, BLACK)], cuff=NO, cuff_a=.86,
             sleeve_l=[sl_band(BLACK, .84, .86)], shorts=NO, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE, socks_l=[band(NO, .0, .05)],
             number=NO, trim=NO, **derived("white with orange and black trim, orange shorts, white socks")),
    keeper=gk("#B8B8C0", [diamonds("#8C8C98", "#B8B8C0", 26., .16, -95., 95., .2, .75)], NO, crest(BLACK, WHITE),
              note="design: 1998 diamond harlequin, silver with a darker diamond front"),
)

# Belgium, IMG_2131: the black and gold teeth running down from the shoulders to a V
BR, BY = "#D02028", "#F0C818"
D["belgium"] = dict(
    home=Kit(BR, [chevrons(BLACK, 1., .05, .35, .12, .7), chevrons(BY, 1., .04, .35, .17, .7), collar(BLACK, .07, .08, BY), crest(BY, BLACK)],
             sleeve_l=[sl_zig(BLACK, .2, .3), sl_zig(BY, .3, .36)], cuff=BLACK, cuff_a=.9, shorts=BLACK,
             shorts_l=[sides(BY, 84, 88), sides(BR, 88, 92), sides(BY, 92, 96)], socks=BR, socks_l=[band(BLACK, .0, .04), band(BY, .04, .07)],
             number=BY, src="IMG_2131", trim=BLACK),
    away=Kit(WHITE, [chevrons(BR, 1., .05, .35, .12, .7), chevrons(BLACK, 1., .03, .35, .17, .7), collar(BR, .07, .08, BLACK), crest(BY, BLACK)],
             sleeve_l=[sl_zig(BR, .2, .3)], cuff=BR, cuff_a=.9, shorts=BR, shorts_l=[sides(BLACK, 86, 94)], socks=BR,
             socks_l=[band(BLACK, .0, .04), band(BY, .04, .07)], number=BR, trim=BR,
             **derived("the home design on white, red and black teeth, red shorts and socks")),
    keeper=gk("#2CA858", [zigzag(BY, .08, 30., .44, .50)], BY, crest(BY, BLACK), note="design: 1998 zigzag flash, green with a gold zigzag"),
)

# South Korea, IMG_2132: blue shoulders over red
KR, KB = "#D83038", "#2048C8"
D["south-korea"] = dict(
    home=Kit(KR, [yoke(KB, .2, 0.), line(WHITE, -90, .3, -20, .0, 4.), line(WHITE, 90, .3, 20, .0, 4.), collar(WHITE, .07, .08, KR), crest(WHITE, KB)],
             sleeve=KB, cuff=WHITE, cuff_a=.88, shorts=KB, shorts_l=[sides(WHITE, 84, 88), sides(KR, 88, 92)], socks=KR,
             socks_l=[band(KB, .0, .04), band(WHITE, .04, .07), band(KB, .07, .1)], number=WHITE, src="IMG_2132", trim=KB),
    away=Kit(WHITE, [yoke(KR, .2, 0.), line(KB, -90, .3, -20, .0, 4.), line(KB, 90, .3, 20, .0, 4.), collar(KB, .07, .08, WHITE), crest(KR, KB)],
             sleeve=KR, cuff=KB, cuff_a=.88, shorts=KB, shorts_l=[sides(WHITE, 86, 94)], socks=KR, socks_l=[band(WHITE, .0, .05)], number=KB, trim=KR,
             **derived("white with red shoulders, blue shorts, red socks")),
    keeper=gk("#2A60D8", [diamonds("#5A90F0", "#2A60D8", 30., .2, -95., 95., .1, .9)], WHITE, crest(WHITE, KR),
              note="design: 1998 diamond harlequin, royal blue with light blue diamonds"),
)

# Mexico, IMG_2133: the stone calendar, tone on tone
MX = "#106848"
D["mexico"] = dict(
    home=Kit(MX, [ring("#0C5638", 0., .52, 46., .28, .14), ring("#0C5638", 0., .52, 22., .14, .2), collar(WHITE, .05, .08, RED),
                  region(RED, lambda p, v: .05 <= v < .075), crest(WHITE, RED)], cuff=WHITE, cuff_a=.88, sleeve_l=[sl_band(RED, .86, .88)],
             shorts=WHITE, shorts_l=[sides(MX, 84, 88), sides(RED, 88, 92)], socks=RED, socks_l=[band(MX, .0, .04), band(WHITE, .04, .07)],
             number=WHITE, src="IMG_2133", trim=WHITE),
    away=Kit(WHITE, [ring("#E2E2E2", 0., .52, 46., .28, .14), collar(MX, .05, .08, RED), region(RED, lambda p, v: .05 <= v < .075), crest(MX, RED)],
             cuff=MX, cuff_a=.88, shorts=MX, shorts_l=[sides(WHITE, 86, 94)], socks=RED, socks_l=[band(MX, .0, .04), band(WHITE, .04, .07)],
             number=MX, trim=MX, **derived("white with the calendar in pale grey, green collar and cuffs, green shorts, red socks")),
    keeper=gk("#F07018", [splash(["#E8508C", "#F0D018", "#2A60D8"], SPLASH)], "#E8508C", crest(WHITE, RED),
              note="design: 1998 paint splash, orange with pink, yellow and blue"),
)

# Germany, IMG_2134 (the three shoulder stripes are the maker's mark: left off)
GB, GR, GY = BLACK, "#D02430", "#F0C018"
D["germany"] = dict(
    home=Kit(WHITE, [band(GB, .30, .34), band(GR, .34, .38), band(GY, .38, .42), collar(BLACK, .05, .08, BLACK),
                     region(GR, lambda p, v: .05 <= v < .065), region(GY, lambda p, v: .065 <= v < .08), crest(GY, BLACK)],
             cuff=BLACK, cuff_a=.86, sleeve_l=[sl_band(GR, .86, .88), sl_band(GY, .88, .9)], shorts=BLACK,
             shorts_l=[sides(GR, 86, 90), sides(GY, 90, 94)], socks=WHITE, socks_l=[band(GB, .0, .03), band(GR, .03, .06), band(GY, .06, .09)],
             number=BLACK, src="IMG_2134", trim=BLACK, note="the sheet's three shoulder stripes are a maker's mark: left off"),
    away=Kit("#107848", [band(GB, .30, .32), band(GR, .32, .34), band(GY, .34, .36), collar(WHITE, .07, .08, WHITE), crest(GY, BLACK)],
             cuff=WHITE, cuff_a=.88, shorts=BLACK, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE, socks_l=[band("#107848", .0, .06)], number=WHITE,
             trim=WHITE, **derived("the classic green change shirt with a thin chest band, black shorts, white socks")),
    keeper=gk("#50B0F0", [yoke(WHITE, .2, 0., front=(25, 180)), yoke(BLACK, .18, 0., front=(25, 180))], WHITE, crest(GY, BLACK),
              sleeve_l=[sl_band(BLACK, .0, .3)], note="design: 1998 shoulder blocks, sky blue with black shoulders"),
)

# FR Yugoslavia, IMG_2135: red and white flashes over the shoulders
YB = "#2048C8"
D["yugoslavia"] = dict(
    home=Kit(YB, [line(WHITE, -25, .0, -100, .32, 9.), line(RED, -35, .0, -110, .28, 6.), line(WHITE, 25, .0, 100, .32, 9.), line(RED, 35, .0, 110, .28, 6.),
                  collar(WHITE, .07, .08, RED), crest(WHITE, RED)], cuff=WHITE, cuff_a=.88, sleeve_l=[sl_band(RED, .86, .88)], shorts=WHITE,
             shorts_l=[sides(YB, 84, 88), sides(RED, 88, 92)], socks=WHITE, socks_l=[band(YB, .0, .04), band(RED, .04, .07), band(YB, .07, .1)],
             number=WHITE, src="IMG_2135", trim=WHITE),
    away=Kit(WHITE, [line(YB, -25, .0, -100, .32, 9.), line(RED, -35, .0, -110, .28, 6.), line(YB, 25, .0, 100, .32, 9.), line(RED, 35, .0, 110, .28, 6.),
                     collar(YB, .07, .08, RED), crest(YB, RED)], cuff=YB, cuff_a=.88, shorts=YB, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE,
             socks_l=[band(YB, .0, .04), band(RED, .04, .07)], number=YB, trim=YB, **derived("the home design on white, blue shorts, white socks")),
    keeper=gk("#D02430", [band(WHITE, .32, .40), band(YB, .40, .42)], WHITE, crest(WHITE, YB),
              note="design: 1998 plain with a chest band, red with a white band edged blue"),
)

# Iran, IMG_2136
IG = "#108A50"
D["iran"] = dict(
    home=Kit(WHITE, [collar(IG, .05, .08, IG), region(RED, lambda p, v: .05 <= v < .07), line(IG, -20, .0, -90, .12, 4.), line(IG, 20, .0, 90, .12, 4.),
                     crest(IG, RED)], sleeve_l=[sl_band(IG, .1, .14), sl_band(RED, .16, .2)], cuff=IG, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(IG, 84, 88), sides(RED, 90, 94)], socks=WHITE, socks_l=[band(IG, .0, .04), band(RED, .05, .08)], number=IG,
             src="IMG_2136", trim=IG),
    away=Kit(RED, [collar(WHITE, .05, .08, IG), region(IG, lambda p, v: .05 <= v < .07), line(WHITE, -20, .0, -90, .12, 4.), line(WHITE, 20, .0, 90, .12, 4.),
                   crest(WHITE, IG)], sleeve_l=[sl_band(WHITE, .1, .14), sl_band(IG, .16, .2)], cuff=WHITE, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(RED, 86, 94)], socks=WHITE, socks_l=[band(RED, .0, .05)], number=WHITE, trim=WHITE,
             **derived("the home design on red, white shorts and socks")),
    keeper=gk("#1CA0A0", [splash([WHITE, "#0C6868"], SPLASH)], WHITE, crest(IG, RED), note="design: 1998 paint splash, teal with white and dark teal"),
)

# England, IMG_2138 (crest IMG_2172, the owner's choice for now); keeper IMG_2229
EGN, EGR = "#1B2E68", "#D02030"
D["england"] = dict(
    home=Kit(WHITE, [line(EGN, 80, .0, 25, 1.05, 5.), line(EGR, 70, .0, 15, 1.05, 9.), line(EGN, 60, .0, 5, 1.05, 4.), collar(EGN, .05, .08, EGN),
                     region(EGR, lambda p, v: .05 <= v < .07), crest(EGN, EGR)], cuff=EGN, cuff_a=.86, sleeve_l=[sl_band(EGR, .86, .88)],
             shorts=EGN, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE, socks_l=[band(EGN, .0, .04), band(EGR, .04, .07)], number=EGN,
             src="IMG_2138", trim=EGN),
    away=Kit("#C82030", [line(EGN, 80, .0, 25, 1.05, 5.), line(WHITE, 70, .0, 15, 1.05, 9.), line(EGN, 60, .0, 5, 1.05, 4.), collar(EGN, .05, .08, EGN),
                         crest(WHITE, EGN)], cuff=EGN, cuff_a=.86, shorts=EGN, shorts_l=[sides(WHITE, 86, 94)], socks=WHITE,
             socks_l=[band(EGN, .0, .04), band(EGR, .04, .07)], number=WHITE, trim=EGN,
             **derived("the home design on red, the sash in navy and white, navy shorts, white socks")),
    keeper=gk("#E8C020", [zigzag(EGN, .1, 24., .16, .24), zigzag(BLACK, .1, 24., .24, .27), zigzag(EGN, .1, 24., .46, .52)], BLACK,
              crest(WHITE, EGN), sleeve_l=[sl_zig(EGN, .3, .42), sl_zig(BLACK, .42, .46)], src="IMG_2229"),
)

# Colombia, IMG_2140
CY, CN = "#F0D018", "#1B2E78"
D["colombia"] = dict(
    home=Kit(CY, [vstripes("#E2C410", 24., 6., 0.), collar(CN, .05, .08, CN), region(RED, lambda p, v: .05 <= v < .07), crest(CN, RED)],
             cuff=CN, cuff_a=.86, sleeve_l=[sl_band(RED, .86, .88)], shorts=CN, shorts_l=[sides(CY, 84, 88), sides(RED, 88, 92)], socks=RED,
             socks_l=[band(CY, .0, .04), band(CN, .04, .07)], number=CN, src="IMG_2140", trim=CN),
    away=Kit(CN, [collar(CY, .05, .08, CY), region(RED, lambda p, v: .05 <= v < .07), crest(CY, RED)], cuff=CY, cuff_a=.86,
             sleeve_l=[sl_band(RED, .86, .88)], shorts=CN, shorts_l=[sides(CY, 86, 94)], socks=RED, socks_l=[band(CY, .0, .04)], number=CY,
             trim=CY, **derived("navy with yellow and red trim, navy shorts, red socks")),
    keeper=gk("#E86090", [splash(["#6A20A8", BLACK], SPLASH)], "#6A20A8", crest(CN, RED), note="design: 1998 paint splash, pink with purple and black"),
)

# Romania, IMG_2141: blue and red teeth up both sides
RY, RB = "#F0D018", "#2048C0"
_rteeth = lambda col, off: region(col, lambda p, v: 40 + off < abs(p) < 110 and v > .35 + abs(((abs(p) - 40 - off) / 22.) % 1. - .5) * .5)
D["romania"] = dict(
    home=Kit(RY, [_rteeth(RB, 0.), _rteeth(RED, 14.), collar(RB, .05, .08, RB), region(RED, lambda p, v: .05 <= v < .07), crest(RB, RED)],
             cuff=RB, cuff_a=.86, sleeve_l=[sl_band(RED, .86, .88)], shorts=RY, shorts_l=[sides(RB, 84, 88), sides(RED, 88, 92)], socks=RY,
             socks_l=[band(RB, .0, .04), band(RED, .04, .07)], number=RB, src="IMG_2141", trim=RB),
    away=Kit(RED, [_rteeth(RB, 0.), _rteeth(RY, 14.), collar(RB, .05, .08, RB), region(RY, lambda p, v: .05 <= v < .07), crest(RB, RY)],
             cuff=RB, cuff_a=.86, shorts=RY, shorts_l=[sides(RB, 86, 94)], socks=RY, socks_l=[band(RB, .0, .04)], number=RY, trim=RB,
             **derived("the home design on red, blue and yellow teeth, yellow shorts and socks")),
    keeper=gk("#30B8E8", [band("#1B2E68", .30, .40)], "#1B2E68", crest(RB, RED), note="design: 1998 plain with a chest band, sky blue with a navy band"),
)

# Tunisia, IMG_2142
TR = "#D02430"
D["tunisia"] = dict(
    home=Kit(WHITE, [collar(TR, .07, .08, TR), line(TR, -20, .0, -95, .1, 3.), line(TR, 20, .0, 95, .1, 3.), crest(TR, GOLD)],
             sleeve_l=[sl_band(TR, .1, .14)], cuff=TR, cuff_a=.88, shorts=WHITE, shorts_l=[sides(TR, 84, 88), sides(TR, 90, 94)], socks=WHITE,
             socks_l=[band(TR, .0, .04), band(TR, .06, .09)], number=TR, src="IMG_2142", trim=TR),
    away=Kit(TR, [collar(WHITE, .07, .08, WHITE), line(WHITE, -20, .0, -95, .1, 3.), line(WHITE, 20, .0, 95, .1, 3.), crest(WHITE, GOLD)],
             sleeve_l=[sl_band(WHITE, .1, .14)], cuff=WHITE, cuff_a=.88, shorts=WHITE, shorts_l=[sides(TR, 86, 94)], socks=WHITE,
             socks_l=[band(TR, .0, .05)], number=WHITE, trim=WHITE, **derived("the home design on red, white shorts and socks")),
    keeper=gk("#2CA858", [yoke(BLACK, .16, 0., front=(25, 180))], BLACK, crest(TR, GOLD), sleeve_l=[sl_band(BLACK, .0, .25)],
              note="design: 1998 shoulder blocks, green with black shoulders"),
)

# Jamaica, IMG_2145: the green and black diagonal of teeth
JY, JG = "#F0D018", "#108A40"
D["jamaica"] = dict(
    home=Kit(JY, [line(JG, -70, .0, 40, 1.05, 18.), line(BLACK, -75, .0, 35, 1.05, 5.),
                  collar(BLACK, .05, .08, JG), zigzag(JG, .04, 24., .05, .08), crest(JG, BLACK)],
             sleeve_l=[sl_zig(JG, .8, .88, .05, 40.)], cuff=BLACK, cuff_a=.9, shorts=BLACK, shorts_l=[sides(JG, 84, 88), sides(JY, 88, 92)],
             socks=JY, socks_l=[band(JG, .0, .05), zigzag(JG, .04, 40., .05, .08)], number=BLACK, src="IMG_2145", trim=JG),
    away=Kit(JG, [line(JY, -70, .0, 40, 1.05, 18.), line(BLACK, -75, .0, 35, 1.05, 5.), collar(BLACK, .05, .08, JY), crest(JY, BLACK)],
             sleeve_l=[sl_zig(JY, .8, .88, .05, 40.)], cuff=BLACK, cuff_a=.9, shorts=BLACK, shorts_l=[sides(JY, 86, 94)], socks=JY,
             socks_l=[band(JG, .0, .05)], number=BLACK, trim=JY, **derived("the home design on green, a gold diagonal, black shorts, gold socks")),
    keeper=gk("#2A60D8", [band(JY, .30, .40), band(BLACK, .40, .42)], JY, crest(JG, BLACK), number=WHITE,
              note="design: 1998 plain with a chest band, royal blue with a gold band"),
)

# Japan, IMG_2146: flames up the sleeves
JB = "#2038C8"
D["japan"] = dict(
    home=Kit(JB, [collar(WHITE, .07, .08, JB), crest("#F0C818", RED)], sleeve_l=[sl_flame(RED, WHITE)], cuff=WHITE, cuff_a=.9, shorts=WHITE,
             shorts_l=[region(JB, lambda p, v: 76 < abs(p) < 100 and v > .3 and abs(((abs(p) - 76) / 8.) % 1. - .5) * 2 < v)], socks=JB,
             socks_l=[zigzag(RED, .05, 40., .0, .06), zigzag(WHITE, .05, 40., .06, .08)], number=WHITE, src="IMG_2146", trim=WHITE),
    away=Kit(WHITE, [collar(JB, .07, .08, WHITE), crest(JB, RED)], sleeve_l=[sl_flame(JB, RED)], cuff=JB, cuff_a=.9, shorts=WHITE,
             shorts_l=[sides(JB, 86, 94)], socks=JB, socks_l=[band(WHITE, .0, .05)], number=JB, trim=JB,
             **derived("white with blue flames up the sleeves, white shorts, blue socks")),
    keeper=gk("#F07018", [yoke(BLACK, .16, .05, 30.)], BLACK, crest("#F0C818", RED), sleeve_l=[sl_band(BLACK, .0, .3)],
              note="design: 1998 shoulder blocks, orange with a jagged black yoke"),
)

# Croatia's keeper: lime harlequin (the teal is Spain's, from the owner's T-pose; a small black chequer read as speckle)
D["croatia"]["keeper"] = gk("#9CD02C", [diamonds("#6E9E1C", "#9CD02C", 30., .2, -95., 95.)], BLACK, crest(HR, WHITE),
                            note="design: 1998 diamond harlequin, lime on lime")

# every keeper's number is drawn dark, as the takes have it (black on the yellow): the keeper's number pixels carry the
# drawing's dark detail (the name-plate, folds), which a light number colour turns into white speckle
for _k in D.values(): _k["keeper"].number = hx("#141414")

def audit():
    """every keeper: not dark (the referee would change), far from his own outfield shirts, and no two keepers alike"""
    dist = lambda a, b: sum(abs(x - y) for x, y in zip(hx(a), hx(b))) / 255.
    dark = lambda c: luma_hex(c) < 70 and max(hx(c)) < 105
    bad = []; seen = {}
    for nat, kits in D.items():
        ks = kits["keeper"]; kh = "#%02X%02X%02X" % ks.dominant()[0]
        if dark(kh): bad.append("%s keeper dark %s" % (nat, kh))
        for kd in ("home", "away"):
            sh = "#%02X%02X%02X" % kits[kd].dominant()[0]
            if dist(kh, sh) < .6: bad.append("%s keeper %s near %s %s" % (nat, kh, kd, sh))
            if dist(kh, "#181818") < .6: bad.append("%s keeper near the referee's black" % nat)
        sig = ks.strip()[:40, ::2, :3].tobytes()
        if sig in seen: bad.append("%s keeper same as %s" % (nat, seen[sig]))
        seen[sig] = nat
    return bad

def write(nations=None):
    os.makedirs(KITS, exist_ok=True)
    meta = {}
    mp = os.path.join(KITS, "kits2.json")
    if os.path.exists(mp): meta = json.load(open(mp)).get("nations", {})
    for nat, kits in D.items():
        if nations and nat not in nations: continue
        m = {}
        for kd, k in kits.items():
            Image.fromarray(k.strip(), "RGBA").save(os.path.join(KITS, "%s_%s.png" % (nat, kd)), optimize=True)
            first, second, two = k.dominant()
            h = lambda c: "#%02X%02X%02X" % tuple(c)
            m[kd] = dict(shirt=h(first), trim=h(second), shorts=h(k.shorts), socks=h(k.socks), number=h(k.number),
                         pattern=("solid", "vertical", "hoops", "halves")[k.pattern or (1 if two else 0)], source=k.src, derived=k.derived, note=k.note)
        meta[nat] = m
        print(nat, ", ".join("%s %s" % (kd, m[kd]["shirt"]) for kd in m))
    json.dump({"about": "v0.17 kits2 (behind -pfkits2): each strip's colours for KitsClash, the referee and the HUD; "
                        "Tools/coupe/kits2_designs.py", "nations": meta}, open(mp, "w"), indent=1)

if __name__ == "__main__":
    write([a for a in sys.argv[1:]] or None)
