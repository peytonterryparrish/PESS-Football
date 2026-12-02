"""The 32 national flags as they flew in summer 1998, drawn here as pixel art (240 x 160).

  python -I Tools/coupe/flags.py [contact_sheet.png]       -> GameData/Nations/flags/<nation>.png

Drawn 6x oversize from plain geometry and cut down with a small palette, so nothing is downloaded or traced.
1998 details: Yugoslavia is blue-white-red with no star, Japan has the pre-1999 crimson and off-centre disc, Brazil has
its 27 stars of 1992, South Africa its 1994 flag, Romania and Bulgaria are plain."""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "GameData", "Nations", "flags")
W, H, S = 240, 160, 6
LAT = "D:/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/Roboto-Black.ttf"
ARA = "C:/Windows/Fonts/arialbd.ttf"


def sn(a): return math.sin(math.radians(a))
def cs(a): return math.cos(math.radians(a))


class F:
    def __init__(s, bg="#FFFFFF"):
        s.im = Image.new("RGB", (W * S, H * S), bg); s.d = ImageDraw.Draw(s.im)
    def r(s, x, y, w, h, c): s.d.rectangle([x * S, y * S, (x + w) * S - 1, (y + h) * S - 1], fill=c)
    def p(s, pts, c): s.d.polygon([(x * S, y * S) for x, y in pts], fill=c)
    def c(s, x, y, rad, c, o=None, w=0): s.d.ellipse([(x - rad) * S, (y - rad) * S, (x + rad) * S, (y + rad) * S], fill=c, outline=o, width=int(w * S))
    def e(s, x, y, a, b, c): s.d.ellipse([(x - a) * S, (y - b) * S, (x + a) * S, (y + b) * S], fill=c)
    def l(s, pts, c, w): s.d.line([(x * S, y * S) for x, y in pts], fill=c, width=int(w * S), joint="curve")
    def arc(s, x, y, rad, a0, a1, c, w): s.d.arc([(x - rad) * S, (y - rad) * S, (x + rad) * S, (y + rad) * S], a0, a1, fill=c, width=max(1, int(w * S)))
    def star(s, x, y, rad, c, rot=0, inner=0.382, n=5):
        pts = []
        for i in range(2 * n):
            k = rad if i % 2 == 0 else rad * inner
            pts.append((x + k * sn(rot + i * 180 / n), y - k * cs(rot + i * 180 / n)))
        s.p(pts, c)
    def text(s, t, x, y, px, c, font=LAT, rot=0):
        f = ImageFont.truetype(font, int(px * S)); b = f.getbbox(t)
        m = Image.new("L", (b[2] - b[0] + 8, b[3] - b[1] + 8), 0)
        ImageDraw.Draw(m).text((4 - b[0], 4 - b[1]), t, font=f, fill=255)
        if rot: m = m.rotate(rot, expand=True, resample=Image.BICUBIC)
        s.im.paste(Image.new("RGB", m.size, c), (int(x * S - m.size[0] / 2), int(y * S - m.size[1] / 2)), m)


def hb(cols, parts=None):
    f = F(); parts = parts or [1] * len(cols); t = sum(parts); y = 0
    for c, k in zip(cols, parts):
        f.r(0, y, W, H * k / t + 1, c); y += H * k / t
    return f


def vb(cols, parts=None):
    f = F(); parts = parts or [1] * len(cols); t = sum(parts); x = 0
    for c, k in zip(cols, parts):
        f.r(x, 0, W * k / t + 1, H, c); x += W * k / t
    return f


def nordic(bg, cr, inn=None):
    f = F(bg); u = W / 18.0; t = 4 * u if inn else 3 * u
    f.r(5 * u, 0, t, H, cr); f.r(0, H / 2 - t / 2, W, t, cr)
    if inn:
        f.r(6 * u, 0, 2 * u, H, inn); f.r(0, H / 2 - u, W, 2 * u, inn)
    return f


def argentina():
    f = hb(["#74ACDF", "#FFFFFF", "#74ACDF"]); g = "#F6B40E"
    for i in range(32):
        a = i * 11.25
        if i % 2 == 0:
            f.p([(120 + 9 * sn(a - 8), 80 - 9 * cs(a - 8)), (120 + 21 * sn(a), 80 - 21 * cs(a)), (120 + 9 * sn(a + 8), 80 - 9 * cs(a + 8))], g)
        else:
            f.l([(120 + 9 * sn(a), 80 - 9 * cs(a)), (120 + 15 * sn(a + 7), 80 - 15 * cs(a + 7)), (120 + 20 * sn(a), 80 - 20 * cs(a))], g, 1.4)
    f.c(120, 80, 11, "#85340A"); f.c(120, 80, 10, g)
    f.c(116.4, 78, 1.2, "#85340A"); f.c(123.6, 78, 1.2, "#85340A"); f.arc(120, 80, 5, 35, 145, "#85340A", 1); f.l([(120, 78), (119.5, 82)], "#85340A", .8)
    return f


def brazil():
    f = F("#009B3A"); f.p([(19, 80), (120, 15), (221, 80), (120, 145)], "#FEDF00"); f.c(120, 80, 40, "#002776")
    m = Image.new("L", f.im.size, 0); ImageDraw.Draw(m).ellipse([80 * S, 40 * S, 160 * S, 120 * S], fill=255)
    b = f.im.copy(); bd = ImageDraw.Draw(b); cx, cy = 88, 148
    bd.arc([(cx - 81) * S, (cy - 81) * S, (cx + 81) * S, (cy + 81) * S], 250, 345, fill="#FFFFFF", width=9 * S)
    f.im.paste(b, (0, 0), m); f.d = ImageDraw.Draw(f.im)
    fnt = ImageFont.truetype(LAT, int(6.6 * S)); t = "ORDEM E PROGRESSO"
    adv = [(fnt.getlength(c) + 1.2 * S) / S / 76.5 * 180 / math.pi for c in t]
    ang = -64.5 - sum(adv) / 2
    for ch, w in zip(t, adv):
        mid = ang + w / 2
        if ch != " ": f.text(ch, cx + 76.5 * cs(mid), cy + 76.5 * sn(mid), 6.6, "#009B3A", rot=-(mid + 90))
        ang += w
    st = [(128, 58, 1.6), (92, 88, 2), (97, 94, 1.3), (103, 91, 1.5), (88, 82, 1.3), (106, 101, 1.6), (112, 108, 1.2), (99, 103, 1.3), (120, 92, 1.7), (120, 103, 1.6), (116, 97, 1.2), (124, 97, 1.5), (122, 100, 1), (120, 114, .9),
          (133, 97, 1.5), (138, 100, 1.5), (143, 97, 1.7), (146, 92, 1.4), (150, 88, 1.2), (143, 103, 1.2), (138, 106, 1.3), (133, 104, 1.2), (130, 109, 1.2), (135, 112, 1.1), (151, 95, 1.3), (110, 97, 1.1), (94, 100, 1.1)]
    for x, y, r in st: f.star(x, y, r * 1.45, "#FFFFFF")
    return f


def cameroon():
    f = vb(["#007A5E", "#CE1126", "#FCD116"]); f.star(120, 80, 22, "#FCD116"); return f


def chile():
    f = hb(["#FFFFFF", "#D52B1E"]); f.r(0, 0, 80, 80, "#0039A6"); f.star(40, 40, 20, "#FFFFFF"); return f


def croatia():
    f = hb(["#FF0000", "#FFFFFF", "#171796"]); x0, y0, q = 100, 52, 8.0
    f.p([(x0 - 1.5, y0 - 1.5), (x0 + 41.5, y0 - 1.5), (x0 + 41.5, y0 + 30), (x0 + 36, y0 + 40), (x0 + 20, y0 + 46), (x0 + 4, y0 + 40), (x0 - 1.5, y0 + 30)], "#D40000")
    m = Image.new("L", f.im.size, 0)
    ImageDraw.Draw(m).polygon([(x * S, y * S) for x, y in [(x0, y0), (x0 + 40, y0), (x0 + 40, y0 + 30), (x0 + 35, y0 + 39), (x0 + 20, y0 + 44.5), (x0 + 5, y0 + 39), (x0, y0 + 30)]], fill=255)
    b = Image.new("RGB", f.im.size, "#FFFFFF"); bd = ImageDraw.Draw(b)
    for i in range(5):
        for j in range(6):
            if (i + j) % 2 == 0: bd.rectangle([(x0 + i * q) * S, (y0 + j * q) * S, (x0 + i * q + q) * S - 1, (y0 + j * q + q) * S - 1], fill="#FF0000")
    f.im.paste(b, (0, 0), m); f.d = ImageDraw.Draw(f.im)
    cols = ["#0093DD", "#171796", "#0093DD", "#171796", "#0093DD"]
    for i in range(5):
        a = i - 2; cx = 120 + a * 9.2; cy = 41 + abs(a) * 1.5
        f.p([(cx - 5, cy - 5), (cx - 2.5, cy - 7.5), (cx, cy - 5), (cx + 2.5, cy - 7.5), (cx + 5, cy - 5), (cx + 4, cy + 7), (cx - 4, cy + 7)], "#D40000")
        f.p([(cx - 4, cy - 4), (cx + 4, cy - 4), (cx + 3.2, cy + 6), (cx - 3.2, cy + 6)], cols[i])
        f.c(cx, cy + 1, 2 if i == 0 else 1.6, "#F7DB17")
    return f


def japan():
    f = F(); f.c(120 - 2.4, 80, 48, "#B0283C"); return f


def jamaica():
    f = F("#FED100"); f.p([(22, 0), (218, 0), (120, 65)], "#009B3A"); f.p([(22, 160), (218, 160), (120, 95)], "#009B3A")
    f.p([(0, 15), (98, 80), (0, 145)], "#111111"); f.p([(240, 15), (142, 80), (240, 145)], "#111111"); return f


def iran():
    f = hb(["#239F40", "#FFFFFF", "#DA0000"])
    for y, c in ((47.7, "#239F40"), (106.7, "#DA0000")):     # the border script, drawn as its square-kufic rhythm
        f.r(0, y, W, 5.6, "#FFFFFF")
        for i in range(12):
            for k, h in ((1, 5), (4, 3.2), (6.5, 5), (9, 2.4), (11.5, 5), (14.5, 3.2), (17, 5), (19, 2.2)): f.r(i * 21.8 + k, y + 5.4 - h, 1.2, h, c)
            f.r(i * 21.8 + 1, y + 4.4, 18.5, 1, c)
    red = "#DA0000"; f.p([(118.8, 66), (121.2, 66), (121.6, 97), (120, 99), (118.4, 97)], red)
    for sg in (-1, 1):
        for a, b, t0 in ((11, 8.2, 0), (5.8, 2.8, 25)):
            o = 4 if t0 == 0 else 2
            pts = [(120 + sg * (o + a * sn(t)), 81 - 14.5 * cs(t)) for t in range(t0, 181, 5)] + [(120 + sg * (o - 1.5 + b * sn(t)), 81 - 14.5 * cs(t)) for t in range(180, t0 - 1, -5)]
            f.p(pts, red)
    f.arc(117.7, 61.5, 2.6, 0, 180, red, 1.2); f.arc(122.3, 61.5, 2.6, 0, 180, red, 1.2)
    return f


def mexico():
    f = vb(["#006847", "#FFFFFF", "#CE1126"]); g, b, d = "#5B8C2A", "#8A5A24", "#4A2E12"
    f.arc(120, 84, 23, 15, 165, "#2E7D32", 3.2)
    for a in range(20, 161, 14): f.e(120 + 23 * cs(a), 84 + 23 * sn(a), 2.6, 1.8, "#5FA23A")
    f.p([(115, 105), (125, 105), (122, 110), (118, 110)], "#CE1126")
    f.e(120, 99, 12, 3, "#4FB3D9"); f.e(120, 96, 8, 2.6, b)
    f.l([(120, 96), (120, 87)], g, 4); f.e(112, 89, 4.4, 3, g); f.e(128, 89, 4.4, 3, g); f.e(120, 87, 3.6, 3, g)
    f.p([(108, 62), (113, 58), (121, 64), (128, 60), (133, 70), (131, 80), (124, 84), (117, 83), (111, 76)], b)
    f.p([(121, 64), (131, 57), (137, 66), (136, 80), (130, 83), (127, 72)], d); f.p([(110, 66), (103, 70), (101, 80), (107, 83), (113, 76)], d)
    f.c(112.5, 58, 4.2, b); f.p([(109, 57), (104.5, 60), (109, 61)], "#E9B824"); f.c(112, 57, .8, "#FFFFFF")
    f.l([(105, 60), (101, 64), (105, 68), (101, 73), (106, 77)], "#3E8E41", 1.8)
    f.l([(119, 83), (118, 87)], "#E9B824", 1.6); f.l([(124, 83), (126, 87)], "#E9B824", 1.6)
    return f


def morocco():
    f = F("#C1272D"); q = [(120 + 30 * sn(i * 72), 82 - 30 * cs(i * 72)) for i in range(5)]
    f.l([q[0], q[2], q[4], q[1], q[3], q[0], q[2]], "#006233", 5.6); return f


def paraguay():
    f = hb(["#D52B1E", "#FFFFFF", "#0038A8"]); f.c(120, 80, 23, "#111111"); f.c(120, 80, 22, "#FFFFFF"); f.arc(120, 80, 20.5, 0, 360, "#D52B1E", 4.6)
    f.arc(120, 80, 13.5, -60, 85, "#0E7A33", 2.6); f.arc(120, 80, 13.5, 95, 240, "#4E9B33", 2.6); f.star(120, 79, 7, "#E8B800"); return f


# plain joining to the Unicode presentation forms (no shaping library here), then right to left
AR = {"ا": (0xFE8D, 2), "إ": (0xFE87, 2), "ل": (0xFEDD, 4), "ه": (0xFEE9, 4), "م": (0xFEE1, 4), "ح": (0xFEA1, 4), "د": (0xFEA9, 2), "ر": (0xFEAD, 2), "س": (0xFEB1, 4), "و": (0xFEED, 2)}


def arab(t):
    out = []
    for w in t.split(" "):
        u, i = [], 0
        while i < len(w):
            if w[i] == "ل" and i + 1 < len(w) and w[i + 1] in "اإ":
                u.append(("LA" + w[i + 1], 2)); i += 2
            else:
                u.append((w[i], AR[w[i]][1])); i += 1
        g = ""
        for k, (ch, n) in enumerate(u):
            prev = k > 0 and u[k - 1][1] == 4; nxt = n == 4 and k + 1 < len(u)
            if ch.startswith("LA"):
                g += chr((0xFEFB if ch[2] == "ا" else 0xFEF9) + (1 if prev else 0)); continue
            g += chr(AR[ch][0] + (3 if prev and nxt else 2 if nxt else 1 if prev else 0))
        out.append(g)
    return " ".join(out)[::-1]


def saudi():
    f = F("#006C35"); f.text(arab("لا إله إلا الله محمد رسول الله"), 120, 64, 19, "#FFFFFF", font=ARA)
    f.p([(60, 110), (72, 107.8), (172, 107.8), (172, 112.2), (72, 112.2)], "#FFFFFF"); f.r(166, 102, 3.4, 16, "#FFFFFF"); f.r(169, 107.4, 12, 5, "#FFFFFF"); f.c(182, 110, 4, "#FFFFFF"); return f


def south_africa():
    f = F(); f.r(0, 0, W, H / 2, "#DE3831"); f.r(0, H / 2, W, H / 2, "#002395")
    f.p([(0, -27), (40, -27), (122, 53.3), (240, 53.3), (240, 106.7), (122, 106.7), (40, 187), (0, 187)], "#FFFFFF")
    f.p([(0, -13), (28, -13), (116, 64), (240, 64), (240, 96), (116, 96), (28, 173), (0, 173)], "#007A4D")
    f.p([(-10, 12), (92, 80), (-10, 148)], "#FFB612"); f.p([(-10, 31), (64, 80), (-10, 129)], "#111111"); return f


def korea():
    R, a, cx, cy = 40, math.degrees(math.atan2(2, 3)), 120, 80; red, blue = "#C60C30", "#003478"
    im = Image.new("RGB", (W * S, H * S), "#FFFFFF"); d = ImageDraw.Draw(im)
    box = [(cx - R) * S, (cy - R) * S, (cx + R) * S, (cy + R) * S]
    d.ellipse(box, fill=blue); d.pieslice(box, 180, 360, fill=red)
    d.ellipse([(cx - R) * S, (cy - R / 2) * S, cx * S, (cy + R / 2) * S], fill=red); d.ellipse([cx * S, (cy - R / 2) * S, (cx + R) * S, (cy + R / 2) * S], fill=blue)
    im = im.rotate(-a, center=(cx * S, cy * S), resample=Image.BICUBIC, fillcolor="#FFFFFF")
    f = F(); f.im = im; f.d = ImageDraw.Draw(im)
    def tri(ang, bars):
        c, s = cs(ang), sn(ang); ox, oy = cx + 67 * c, cy + 67 * s
        for i, b in enumerate(bars):
            o = (i - 1) * 10
            for u, v in ([(-20, 20)] if b else [(-20, -1.7), (1.7, 20)]):
                f.p([(ox + x * c - y * s, oy + x * s + y * c) for x, y in [(o - 3.3, u), (o + 3.3, u), (o + 3.3, v), (o - 3.3, v)]], "#111111")
    tri(180 + a, (1, 1, 1)); tri(a, (0, 0, 0)); tri(-a, (0, 1, 0)); tri(180 - a, (1, 0, 1)); return f


def spain():
    f = hb(["#C60B1E", "#FFC400", "#C60B1E"], [1, 2, 1]); x, y = 62, 64; red, gold = "#C60B1E", "#FFC400"
    for cx in (x - 8, x + 38):
        f.r(cx - 2, y + 4, 4, 28, "#CCCCCC"); f.r(cx - 3.6, y + 2, 7.2, 3, "#C8961E"); f.r(cx - 3.6, y + 31, 7.2, 3, "#C8961E"); f.r(cx - 3.6, y - 3, 7.2, 4, red)
        f.p([(cx - 5, y + 14), (cx + 5, y + 18), (cx + 5, y + 21), (cx - 5, y + 17)], red); f.r(cx - 4, y + 35, 8, 1.6, "#0039A6")
    f.p([(x - 1, y - 1), (x + 31, y - 1), (x + 31, y + 28), (x + 15, y + 38), (x - 1, y + 28)], "#7A0A14")
    f.r(x, y, 15, 14, red); f.r(x + 15, y, 15, 14, "#EEEEEE"); f.r(x, y + 14, 15, 14, gold); f.p([(x, y + 28), (x + 15, y + 28), (x + 15, y + 36)], gold)
    f.r(x + 15, y + 14, 15, 14, red); f.p([(x + 15, y + 28), (x + 30, y + 28), (x + 15, y + 36)], red)
    for i in (1, 5, 9, 13): f.r(x + i, y + 14, 1.8, 14, red)
    f.r(x + 4, y + 4, 7, 7, gold); f.r(x + 4, y + 2, 1.6, 3, gold); f.r(x + 6.8, y + 2, 1.6, 3, gold); f.r(x + 9.4, y + 2, 1.6, 3, gold); f.r(x + 6.6, y + 7, 2, 4, "#0039A6")
    f.e(x + 22.5, y + 7, 4, 4.6, "#AD5FA0"); f.r(x + 20, y + 2, 5, 2, gold)
    f.l([(x + 18, y + 17), (x + 27, y + 26)], gold, 1); f.l([(x + 27, y + 17), (x + 18, y + 26)], gold, 1); f.c(x + 22.5, y + 21.5, 3.6, None, gold, 1); f.c(x + 15, y + 15, 3.2, red); f.c(x + 15, y + 15, 2.5, "#0039A6")
    f.p([(x + 3, y - 2), (x + 1, y - 10), (x + 8, y - 13), (x + 15, y - 16), (x + 22, y - 13), (x + 29, y - 10), (x + 27, y - 2)], "#C8961E")
    f.p([(x + 5, y - 4), (x + 5, y - 9), (x + 15, y - 12), (x + 25, y - 9), (x + 25, y - 4)], red); f.c(x + 15, y - 17, 1.8, "#C8961E"); f.l([(x + 15, y - 14), (x + 15, y - 4)], "#C8961E", 1.4)
    return f


def tunisia():
    f = F("#E70013"); f.c(120, 80, 40, "#FFFFFF"); f.c(120, 80, 30, "#E70013"); f.c(128, 80, 24, "#FFFFFF"); f.star(129, 80, 16.5, "#E70013", rot=-90); return f


def usa():
    f = F()
    for i in range(13): f.r(0, i * H / 13, W, H / 13 + .4, "#B22234" if i % 2 == 0 else "#FFFFFF")
    f.r(0, 0, 104, H * 7 / 13, "#3C3B6E")
    for r in range(9):
        for c in range(6 if r % 2 == 0 else 5): f.star((8.6 if r % 2 == 0 else 17.3) + c * 17.3, 8.6 + r * 8.6, 4.4, "#FFFFFF")
    return f


def scotland():
    f = F("#0062B4"); f.l([(-10, -6.7), (250, 166.7)], "#FFFFFF", 32); f.l([(-10, 166.7), (250, -6.7)], "#FFFFFF", 32); return f


def england():
    f = F(); f.r(104, 0, 32, H, "#CE1124"); f.r(0, 64, W, 32, "#CE1124"); return f


FLAGS = {
    "argentina": argentina, "austria": lambda: hb(["#D8222F", "#FFFFFF", "#D8222F"]), "belgium": lambda: vb(["#111111", "#FAE042", "#ED2939"]),
    "brazil": brazil, "bulgaria": lambda: hb(["#FFFFFF", "#00966E", "#D62612"]), "cameroon": cameroon, "chile": chile,
    "colombia": lambda: hb(["#FCD116", "#003893", "#CE1126"], [2, 1, 1]), "croatia": croatia, "denmark": lambda: nordic("#C60C30", "#FFFFFF"),
    "england": england, "france": lambda: vb(["#0055A4", "#FFFFFF", "#EF4135"]), "germany": lambda: hb(["#111111", "#DD0000", "#FFCE00"]),
    "iran": iran, "italy": lambda: vb(["#009246", "#FFFFFF", "#CE2B37"]), "jamaica": jamaica, "japan": japan, "mexico": mexico, "morocco": morocco,
    "netherlands": lambda: hb(["#AE1C28", "#FFFFFF", "#21468B"]), "nigeria": lambda: vb(["#008751", "#FFFFFF", "#008751"]),
    "norway": lambda: nordic("#EF2B2D", "#FFFFFF", "#002868"), "paraguay": paraguay, "romania": lambda: vb(["#002B7F", "#FCD116", "#CE1126"]),
    "saudi-arabia": saudi, "scotland": scotland, "south-africa": south_africa, "south-korea": korea, "spain": spain, "tunisia": tunisia, "usa": usa,
    "yugoslavia": lambda: hb(["#0C4076", "#FFFFFF", "#DE0000"])}

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for n, fn in FLAGS.items():
        fn().im.resize((W, H), Image.BOX).quantize(48, method=Image.MEDIANCUT, dither=Image.NONE).convert("RGB").save(os.path.join(OUT, n + ".png"))
    if len(sys.argv) > 1:
        sh = Image.new("RGB", (8 * 250, 4 * 170), "#555555")
        for i, n in enumerate(sorted(FLAGS)): sh.paste(Image.open(os.path.join(OUT, n + ".png")), ((i % 8) * 250 + 5, (i // 8) * 170 + 5))
        sh.save(sys.argv[1])
    print(len(FLAGS), "flags")
