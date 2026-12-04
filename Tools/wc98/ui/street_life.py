"""v0.16 the street outside the Card Store (owner: "make it alive, cars driving by, people walking down the street").

Draws small side-view pixel sprites in the palette of GameData/UI/store/far.png (the street seen through the shop window):
cars, a van, a bus, a moped and a bicycle (4 frames: the wheels turn), and walkers (8-frame walk cycles: men, women,
a kid with a ball, an old man with a cane, a man with a baguette, a fan waving a flag, a jogger, a man walking his dog).
Every sprite faces right; the game flips it for the other way. Writes GameData/UI/store/street/*.png (frames side by
side) and street/street.json, and once cleans far.png (the parked car and the two men standing in the road would stand
still while the traffic drives through them).

    python Tools/wc98/ui/street_life.py            # sprites + json (+ far.png clean, idempotent)
    python Tools/wc98/ui/street_life.py --sheet X  # also a contact sheet PNG for a look
"""
import json, math, os, random, sys
from PIL import Image, ImageDraw

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
STORE = os.path.join(ROOT, "GameData", "UI", "store")
OUT = os.path.join(STORE, "street")

def hx(s, a=255):
    s = s.lstrip("#"); return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), a)

def shade(c, k):
    return tuple(max(0, min(255, int(v * k))) for v in c[:3]) + (c[3],)

TIRE, HUB, HUB2, ARCH = hx("261d1c"), hx("8b8478"), hx("b8b2a6"), hx("17110f")
GLASS, GLASS2 = hx("b9d2d8"), hx("e2eef0")
LAMP, TAIL, BUMP, CHROME = hx("f8f0c0"), hx("c02020"), hx("3f3d43"), hx("c8c8d0")
SKINS = [hx("e8b48a"), hx("d6763c"), hx("c08a5c"), hx("8a5a3a"), hx("5e3a26")]
HAIRS = [hx("2e2e33"), hx("4a3020"), hx("6b4a2a"), hx("9a9a9a"), hx("c8a050"), hx("1c1410")]

# ------------------------------------------------------------------------------------------------ vehicles
def wheel(d, cx, cy, r, k):
    d.ellipse((cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1), fill=ARCH)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=TIRE)
    hr = max(1, r // 2)
    d.ellipse((cx - hr, cy - hr, cx + hr, cy + hr), fill=HUB)
    a = k * math.pi / 2 + 0.4
    d.point((cx + round(math.cos(a) * hr), cy + round(math.sin(a) * hr)), fill=shade(HUB, 0.55))
    d.point((cx - round(math.cos(a) * hr), cy - round(math.sin(a) * hr)), fill=HUB2)

def car_body(d, body, cabin, wins, pillars, col, w, h, lamp_at, tail_at, bumpers):
    dark, light = shade(col, 0.72), shade(col, 1.18)
    d.polygon(cabin, fill=col); d.polygon(body, fill=col)
    ys = [p[1] for p in body]; y0, y1 = min(ys), max(ys)
    xs = [p[0] for p in body]
    d.line((min(xs) + 1, y1 - 1, max(xs) - 1, y1 - 1), fill=dark); d.line((min(xs) + 1, y1, max(xs) - 1, y1), fill=dark)
    d.line((min(xs) + 2, y0, max(xs) - 3, y0), fill=light)
    for wp in wins: d.polygon(wp, fill=GLASS)
    for wp in wins:   # a glint on each pane
        x0 = min(p[0] for p in wp); yt = min(p[1] for p in wp); d.line((x0 + 3, yt + 1, x0 + 5, yt + 1), fill=GLASS2)
    for px in pillars: d.line(px, fill=col)
    for (x, y) in lamp_at: d.rectangle((x, y, x + 1, y + 1), fill=LAMP)
    for (x, y) in tail_at: d.rectangle((x, y, x, y + 2), fill=TAIL)
    for b in bumpers: d.rectangle(b, fill=BUMP)

def hatch(col, k):
    w, h = 76, 32; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    car_body(d, [(3, 15), (71, 15), (74, 18), (74, 24), (3, 24)], [(7, 16), (14, 6), (47, 5), (58, 15)],
             [[(16, 14), (19, 8), (32, 8), (32, 14)], [(35, 14), (35, 8), (46, 8), (54, 14)]], [], col, w, h,
             [(72, 17)], [(3, 16)], [(70, 22, 75, 24), (2, 22, 6, 24)])
    d.line((34, 15, 34, 22), fill=shade(col, 0.72)); d.point((38, 17), fill=shade(col, 1.35))
    wheel(d, 16, g - 5, 5, k); wheel(d, 60, g - 5, 5, k)
    return im

def saloon(col, k):
    w, h = 90, 32; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    car_body(d, [(3, 14), (86, 15), (88, 18), (88, 24), (3, 24)], [(20, 15), (29, 5), (58, 5), (68, 15)],
             [[(30, 14), (32, 8), (44, 8), (44, 14)], [(47, 14), (47, 8), (57, 8), (64, 14)]], [], col, w, h,
             [(86, 17)], [(3, 15)], [(84, 22, 89, 24), (2, 22, 7, 24)])
    d.line((46, 15, 46, 22), fill=shade(col, 0.72)); d.line((20, 15, 3, 14), fill=shade(col, 1.18))
    wheel(d, 18, g - 5, 5, k); wheel(d, 72, g - 5, 5, k)
    return im

def classic(col, k):
    # a small rounded car with a canvas roof and separate wings (no make, our own drawing)
    w, h = 66, 34; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    dark, light = shade(col, 0.7), shade(col, 1.2)
    d.ellipse((6, 3, 52, 34), fill=col)                       # the round body
    d.polygon([(40, 14), (62, 19), (63, 25), (40, 25)], fill=col)   # the bonnet sloping down
    d.rectangle((4, 18, 62, 25), fill=col)
    d.ellipse((2, 18, 24, 30), fill=dark); d.ellipse((42, 18, 64, 30), fill=dark)   # the wings
    d.rectangle((0, 27, 66, 34), fill=(0, 0, 0, 0))
    d.rectangle((13, 4, 40, 6), fill=hx("4a4640"))            # the canvas roof
    d.polygon([(14, 15), (16, 8), (27, 7), (27, 15)], fill=GLASS); d.polygon([(30, 15), (30, 7), (38, 8), (44, 15)], fill=GLASS)
    d.line((16, 9, 18, 9), fill=GLASS2); d.line((31, 9, 33, 9), fill=GLASS2)
    d.line((28, 16, 28, 24), fill=dark); d.line((8, 17, 56, 17), fill=light)
    d.rectangle((61, 19, 62, 20), fill=LAMP); d.rectangle((3, 19, 3, 21), fill=TAIL)
    d.rectangle((60, 24, 65, 25), fill=CHROME); d.rectangle((1, 24, 5, 25), fill=CHROME)
    wheel(d, 13, g - 6, 5, k); wheel(d, 53, g - 6, 5, k)
    return im

def van(col, stripe, k):
    w, h = 92, 42; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    dark, light = shade(col, 0.74), shade(col, 1.12)
    d.rectangle((3, 4, 72, 34), fill=col); d.line((4, 4, 71, 4), fill=light)
    d.polygon([(72, 12), (80, 12), (88, 22), (89, 34), (72, 34)], fill=col)
    d.polygon([(75, 14), (80, 14), (86, 22), (75, 22)], fill=GLASS); d.line((76, 15, 78, 15), fill=GLASS2)
    d.rectangle((3, 18, 72, 22), fill=stripe); d.rectangle((73, 26, 88, 27), fill=stripe)
    d.line((3, 33, 89, 33), fill=dark); d.line((3, 34, 89, 34), fill=dark)
    d.line((60, 6, 60, 32), fill=dark); d.line((73, 13, 73, 33), fill=dark)
    d.rectangle((87, 24, 88, 25), fill=LAMP); d.rectangle((3, 24, 3, 27), fill=TAIL)
    d.rectangle((84, 31, 91, 33), fill=BUMP); d.rectangle((1, 31, 6, 33), fill=BUMP)
    wheel(d, 17, g - 6, 6, k); wheel(d, 74, g - 6, 6, k)
    return im

def bus(k):
    w, h = 176, 54; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    low, up, trim = hx("2f6b45"), hx("e8dcb8"), hx("1f4a30")
    d.rectangle((2, 4, 170, 44), fill=up); d.rectangle((2, 27, 170, 44), fill=low)
    d.polygon([(170, 4), (173, 8), (174, 44), (170, 44)], fill=up); d.rectangle((170, 27, 174, 44), fill=low)
    d.line((3, 4, 169, 4), fill=hx("f6eed6")); d.line((2, 26, 174, 26), fill=trim); d.line((2, 44, 174, 44), fill=trim)
    for i in range(8):
        x = 10 + i * 19
        if i == 6: continue
        d.rectangle((x, 9, x + 15, 22), fill=GLASS); d.line((x + 2, 10, x + 5, 10), fill=GLASS2)
    d.rectangle((124, 9, 140, 42), fill=hx("3a4a44")); d.line((132, 9, 132, 42), fill=trim)   # the doors
    d.rectangle((160, 8, 173, 24), fill=GLASS); d.rectangle((150, 5, 168, 8), fill=hx("1c1c22"))
    for i, c in enumerate([hx("f8d058")] * 6): d.point((152 + i * 3, 6), fill=c)   # the destination board
    d.rectangle((172, 34, 173, 35), fill=LAMP); d.rectangle((2, 30, 2, 34), fill=TAIL)
    d.rectangle((168, 41, 175, 43), fill=BUMP); d.rectangle((0, 41, 5, 43), fill=BUMP)
    wheel(d, 30, g - 7, 7, k); wheel(d, 146, g - 7, 7, k)
    return im

def rider(d, x, y, shirt, legs, skin, hair, helmet=None, pedal=None):
    """A seated rider facing right; (x, y) = hip. pedal: crank angle for a cyclist's legs."""
    d.rectangle((x - 2, y - 11, x + 2, y), fill=shirt)                      # back and chest
    d.line((x + 1, y - 9, x + 7, y - 5), fill=shade(shirt, 0.8))            # the arm to the bars
    d.point((x + 7, y - 5), fill=skin)
    d.rectangle((x - 2, y - 17, x + 3, y - 12), fill=skin)
    if helmet: d.rectangle((x - 3, y - 19, x + 3, y - 14), fill=helmet); d.point((x + 3, y - 14), fill=GLASS)
    else: d.rectangle((x - 2, y - 18, x + 3, y - 16), fill=hair); d.point((x - 2, y - 15), fill=hair)
    d.point((x + 2, y - 15), fill=hx("1c1410"))
    if pedal is None:
        d.line((x, y, x + 5, y), fill=legs); d.line((x + 5, y, x + 5, y + 5), fill=legs); d.point((x + 6, y + 5), fill=hx("1c1410"))
    else:
        for s, col in ((0, shade(legs, 0.7)), (math.pi, legs)):
            fx, fy = x + 4 + round(math.cos(pedal + s) * 3), y + 8 + round(math.sin(pedal + s) * 3)
            kx, ky = x + 4 + round(math.cos(pedal + s) * 1.5) + 1, y + 2
            d.line((x, y, kx, ky), fill=col); d.line((kx, ky, fx, fy), fill=col); d.point((fx + 1, fy), fill=hx("1c1410"))

def bicycle(shirt, k):
    w, h = 32, 44; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    fr = hx("a02828")
    for cx in (7, 25):
        d.ellipse((cx - 6, g - 12, cx + 6, g), outline=TIRE)
        a = k * math.pi / 4
        for s in (0, math.pi / 2): d.line((cx + round(math.cos(a + s) * 5), g - 6 + round(math.sin(a + s) * 5), cx - round(math.cos(a + s) * 5), g - 6 - round(math.sin(a + s) * 5)), fill=hx("8b8478"))
    d.line((7, g - 6, 15, g - 6), fill=fr); d.line((15, g - 6, 22, g - 15), fill=fr); d.line((7, g - 6, 13, g - 15), fill=fr)
    d.line((13, g - 15, 22, g - 15), fill=fr); d.line((22, g - 15, 25, g - 6), fill=fr); d.line((22, g - 15, 22, g - 18), fill=fr)
    d.line((21, g - 18, 23, g - 18), fill=BUMP); d.line((11, g - 16, 14, g - 16), fill=BUMP)
    rider(d, 13, g - 17, shirt, hx("3a3a48"), SKINS[k % 1], HAIRS[1], pedal=k * math.pi / 2)
    return im

def moped(col, k):
    w, h = 34, 42; im = Image.new("RGBA", (w, h)); d = ImageDraw.Draw(im); g = h - 1
    wheel(d, 7, g - 4, 4, k); wheel(d, 27, g - 4, 4, k)
    d.polygon([(4, g - 10), (18, g - 10), (24, g - 6), (12, g - 5)], fill=col)
    d.line((24, g - 6, 27, g - 18), fill=BUMP); d.line((25, g - 18, 29, g - 18), fill=BUMP)
    d.rectangle((6, g - 13, 15, g - 11), fill=hx("2a2420"))
    d.rectangle((26, g - 15, 28, g - 13), fill=col); d.point((29, g - 14), fill=LAMP)
    rider(d, 11, g - 13, hx("6b4a2a"), hx("2e3a56"), SKINS[0], HAIRS[0], helmet=hx("e8e4dc"))
    return im

# ------------------------------------------------------------------------------------------------ walkers
def limb(d, a, b, col, w=2):
    d.line((a[0], a[1], b[0], b[1]), fill=col, width=w)

def person(k, n, o):
    """One frame (k of n) of a walk (or run) facing right, on a 22 x 46 canvas, feet on the bottom row."""
    W, H = 22, 46; im = Image.new("RGBA", (W, H)); d = ImageDraw.Draw(im)
    tall = o.get("tall", 38); run = o.get("run", False); g = H - 1
    ph = 2 * math.pi * k / n
    swing = (34 if run else 24) * (o.get("stride", 1.0))
    bob = (0 if (k % (n // 2)) == 0 else 1) if not run else (1 if (k % (n // 2)) in (1, 2) else 0)
    hunch = o.get("hunch", 0)
    leg = tall * 0.45; hip_y = g - int(round(leg)) - (2 if run else 0) + bob
    hip_x = 10
    tor = int(round(tall * 0.32)); sh_y = hip_y - tor; head = max(5, int(round(tall * 0.17)))
    skin, hair = o["skin"], o["hair"]; top, low = o["top"], o["legs"]; shoe = o.get("shoe", hx("1c1410"))
    def foot(th, lift):
        th = math.radians(th); kx = hip_x + math.sin(th) * leg * 0.5; ky = hip_y + math.cos(th) * leg * 0.5
        bend = math.radians(lift)
        fx = kx + math.sin(th - bend) * leg * 0.5; fy = ky + math.cos(th - bend) * leg * 0.5
        return (round(kx), round(ky)), (round(fx), min(g, round(fy)))
    sA = math.sin(ph); sB = -sA
    # the leg moving forward bends its knee (it swings through)
    liftA = (40 if run else 25) * max(0, math.cos(ph)); liftB = (40 if run else 25) * max(0, -math.cos(ph))
    kA, fA = foot(swing * sA, liftA); kB, fB = foot(swing * sB, liftB)
    arm = tall * 0.3; aS = -(30 if not run else 45) * sA
    def hand(sgn):
        th = math.radians(aS * sgn) if not o.get("bag") or sgn > 0 else math.radians(4)
        ex = hip_x + math.sin(th) * arm * 0.5; ey = sh_y + 1 + math.cos(th) * arm * 0.5
        if run: th2 = th - math.radians(80); hx2 = ex + math.sin(th2) * arm * 0.5; hy2 = ey + math.cos(th2) * arm * 0.5
        else: hx2 = hip_x + math.sin(th) * arm; hy2 = sh_y + 1 + math.cos(th) * arm
        return (round(ex), round(ey)), (round(hx2), round(hy2))
    eF, hF = hand(-1); eN, hN = hand(1)
    farc, farl = shade(top, 0.72), shade(low, 0.72)
    lw = 3 if o.get("thick") else 2
    # far arm, far leg
    limb(d, (hip_x, sh_y + 1), eF, farc); limb(d, eF, hF, farc); d.point(hF, fill=shade(skin, 0.85))
    if o.get("bag"): d.rectangle((hF[0] - 2, hF[1], hF[0] + 2, hF[1] + 4), fill=o["bag"])
    limb(d, (hip_x, hip_y), kB, farl, lw); limb(d, kB, fB, farl if not o.get("skirt") else shade(skin, 0.8), lw); d.line((fB[0], fB[1], fB[0] + 2, fB[1]), fill=shoe)
    # the near leg
    limb(d, (hip_x, hip_y), kA, low, lw); limb(d, kA, fA, low if not o.get("skirt") else skin, lw); d.line((fA[0], fA[1], fA[0] + 2, fA[1]), fill=shoe)
    # the body (a coat or a dress runs down over the thighs)
    tw = 5 if not o.get("thick") else 6
    d.rectangle((hip_x - tw // 2 - hunch, sh_y, hip_x + tw - tw // 2 - 1 - hunch, hip_y), fill=top)
    if o.get("skirt") or o.get("coat"):
        ln = int(leg * (0.45 if o.get("skirt") else 0.6)); col = o.get("skirt") or top
        d.polygon([(hip_x - 3, hip_y - 1), (hip_x + 2, hip_y - 1), (hip_x + 4, hip_y + ln), (hip_x - 4, hip_y + ln)], fill=col)
    if o.get("scarf"): d.rectangle((hip_x - 2 - hunch, sh_y, hip_x + 2 - hunch, sh_y + 1), fill=o["scarf"]); d.line((hip_x - 3 - hunch, sh_y + 1, hip_x - 4 - hunch, sh_y + 5), fill=o["scarf"])
    d.line((hip_x - tw // 2 - hunch, sh_y, hip_x - tw // 2 - hunch, hip_y), fill=shade(top, 0.82))
    # the head: face to the right, hair over the top and the back
    hx0 = hip_x - 3 - hunch + (1 if hunch else 0); hy0 = sh_y - head - 1
    d.rectangle((hx0, hy0, hx0 + 5, hy0 + head - 1), fill=skin); d.point((hx0 + 6, hy0 + head // 2 + 1), fill=skin)
    d.point((hx0 + 4, hy0 + head // 2), fill=hx("1c1410"))
    d.rectangle((hx0, hy0, hx0 + 5, hy0 + 1), fill=hair); d.rectangle((hx0, hy0, hx0 + 1, hy0 + head // 2 + (3 if o.get("long") else 0)), fill=hair)
    if o.get("hat"): d.rectangle((hx0 - 1, hy0 - 1, hx0 + 5, hy0 + 1), fill=o["hat"]); d.point((hx0 + 2, hy0 - 2), fill=o["hat"])
    d.rectangle((hip_x - 1 - hunch, sh_y - 1, hip_x - hunch, sh_y), fill=skin)   # the neck
    # the near arm over the body
    limb(d, (hip_x, sh_y + 1), eN, shade(top, 1.08)); limb(d, eN, hN, shade(top, 1.08)); d.point(hN, fill=skin)
    if o.get("cane"):
        cx = hN[0] + 1; d.line((cx, hN[1], cx + 1 + (k % 2), g), fill=hx("4a3020"))
    if o.get("baguette"): d.line((hip_x - 5, sh_y + 5, hip_x + 6, sh_y + 1), fill=hx("d8a050"), width=2); d.point((hip_x + 6, sh_y + 1), fill=hx("e8c080"))
    if o.get("flag"):
        fx, fy = hN[0], hN[1]
        d.line((fx, fy, fx + 1, fy - 18), fill=hx("4a3020"))
        wave = [0, 1, 1, 0, -1, -1, 0, 1][k % 8]
        for i, c in enumerate([hx("243682"), hx("f1ebdb"), hx("c02020")]):
            d.rectangle((fx + 2 + i * 3, fy - 18 + (wave if i == 2 else 0), fx + 4 + i * 3, fy - 13 + (wave if i == 2 else 0)), fill=c)
    if o.get("ball") is not None:
        # a kid dribbling: the ball rolls a little ahead and comes back to his near foot
        bx = hip_x + 7 + round(2 * math.sin(ph)); by = g - 2
        d.ellipse((bx - 2, by - 2, bx + 2, by + 2), fill=hx("f1ebdb")); d.point((bx - 1 + (k % 3), by), fill=hx("1c1410"))
    return im

def dog(k, n):
    W, H = 18, 12; im = Image.new("RGBA", (W, H)); d = ImageDraw.Draw(im); g = H - 1
    fur, dark = hx("8a5d20"), hx("5a3a14")
    ph = 2 * math.pi * k / n; s = round(2 * math.sin(ph))
    for (x, sg, c) in ((4, 1, dark), (12, -1, dark), (5, -1, fur), (13, 1, fur)):
        d.line((x, g - 4, x + sg * s // 2, g), fill=c)
    d.rectangle((3, g - 7, 14, g - 4), fill=fur); d.rectangle((13, g - 10, 17, g - 6), fill=fur); d.point((16, g - 9), fill=hx("1c1410"))
    d.point((14, g - 11), fill=dark); d.line((2, g - 7, 0, g - 9 - (k % 2)), fill=fur)
    return im

# ------------------------------------------------------------------------------------------------ far.png: the street left empty
def clean_far():
    p = os.path.join(STORE, "far.png"); im = Image.open(p).convert("RGBA"); px = im.load()
    side = {(0xc8, 0xa4, 0x68), (0xa6, 0x78, 0x38), (0xdc, 0xca, 0xa6)}
    def is_side(c): return c[:3] in side or (c[0] > 190 and c[1] > 170 and c[2] > 130)
    # already clean? (the parked car's blue at its middle)
    if px[555, 395][:3] != (0x30, 0x51, 0x9f) and px[556, 392][:3] not in ((0x30, 0x51, 0x9f), (0x24, 0x36, 0x82)):
        return False
    def copy(x0, x1, y0, y1, dx, only_figure=False, keep=()):
        src = im.copy().load()
        for y in range(y0, y1):
            for x in range(x0, x1):
                c = src[x, y]
                if only_figure and (is_side(c) or c[:3] in keep): continue
                px[x, y] = src[x + dx, y]
    # the parked car: over the kerb from a clean bit of pavement, the road from a clean bit of road (dashes every 120 px)
    copy(514, 602, 371, 390, -360); copy(514, 602, 390, 410, -240)
    # the man standing in the road (and his flag stick): his head over the pavement, then the road and his shoes
    copy(40, 80, 374, 390, 60); copy(40, 80, 390, 446, 120)
    # the boy with the ball: keep the parked bicycle's wheels just above his head
    copy(700, 746, 378, 390, 48, only_figure=True, keep={(0x26, 0x1d, 0x1c), (0x24, 0x36, 0x82), (0x30, 0x51, 0x9f), (0x19, 0x1f, 0x63)})
    copy(700, 746, 390, 446, -240)
    im.save(p); return True

# ------------------------------------------------------------------------------------------------ build
def strip(frames):
    w, h = frames[0].size; s = Image.new("RGBA", (w * len(frames), h))
    for i, f in enumerate(frames): s.paste(f, (i * w, 0))
    return s

def main():
    os.makedirs(OUT, exist_ok=True)
    cleaned = clean_far()
    J = {"comment": "v0.16 street life (Tools/wc98/ui/street_life.py). Coordinates are far.png pixels; the far layer is drawn at y = far_y.",
         "far_y": -90, "parallax": 0.5, "loop": [-220, 2140],
         "lanes": [
             {"name": "pavement", "y": 386, "dir": 0, "kind": "walk"},
             {"name": "pavement_front", "y": 390, "dir": 0, "kind": "walk"},
             {"name": "bikes", "y": 400, "dir": -1, "speed": 34, "kind": "bike", "slots": 3},
             {"name": "far_lane", "y": 411, "dir": -1, "speed": 58, "kind": "car", "slots": 6},
             {"name": "near_lane", "y": 434, "dir": 1, "speed": 66, "kind": "car", "slots": 6}],
         "vehicles": [], "walkers": []}
    V = []
    cars = [("hatch_blue", hatch, hx("30519f")), ("hatch_red", hatch, hx("b02a26")), ("hatch_white", hatch, hx("e6e2d6")), ("hatch_yellow", hatch, hx("e0b030")),
            ("saloon_grey", saloon, hx("8a8e96")), ("saloon_green", saloon, hx("3a6a4a")), ("saloon_black", saloon, hx("2e2e33")),
            ("classic_grey", classic, hx("9a9c9e")), ("classic_red", classic, hx("8a2434")), ("classic_cream", classic, hx("e0d4b0"))]
    for name, fn, col in cars: V.append((name, [fn(col, k) for k in range(4)], "car"))
    V.append(("van_white", [van(hx("e8e4dc"), hx("c02020"), k) for k in range(4)], "car"))
    V.append(("van_yellow", [van(hx("e8c040"), hx("243682"), k) for k in range(4)], "car"))
    V.append(("bus", [bus(k) for k in range(4)], "car"))
    V.append(("bicycle_a", [bicycle(hx("c02020"), k) for k in range(8)], "bike"))
    V.append(("bicycle_b", [bicycle(hx("243682"), k) for k in range(8)], "bike"))
    V.append(("moped", [moped(hx("3a8a9a"), k) for k in range(4)], "bike"))
    for name, fr, kind in V:
        strip(fr).save(os.path.join(OUT, name + ".png"))
        J["vehicles"].append({"tex": "street/" + name + ".png", "n": len(fr), "w": fr[0].size[0], "h": fr[0].size[1], "kind": kind,
                              "wheel": 0.11 if kind == "car" else 0.09, "weight": 1 if name != "bus" else 0.5})
    rnd = random.Random(98)
    P = [("man_navy", dict(top=hx("243682"), legs=hx("4a4640"), skin=SKINS[0], hair=HAIRS[0]), 21),
         ("man_beret", dict(top=hx("6b4a2a"), legs=hx("2e2e33"), skin=SKINS[2], hair=HAIRS[3], hat=hx("1c1c2a")), 18),
         ("man_baguette", dict(top=hx("f1ebdb"), legs=hx("2e3a56"), skin=SKINS[1], hair=HAIRS[1], baguette=True), 20),
         ("woman_dress", dict(top=hx("c02020"), legs=hx("c02020"), skirt=hx("c02020"), skin=SKINS[0], hair=HAIRS[4], long=True, bag=hx("2a1c10")), 19),
         ("woman_coat", dict(top=hx("3a6a4a"), legs=hx("2e2e33"), coat=True, skin=SKINS[3], hair=HAIRS[5], long=True, scarf=hx("e0b030")), 20),
         ("woman_blue", dict(top=hx("7aa0d0"), legs=hx("f1ebdb"), skirt=hx("243682"), skin=SKINS[4], hair=HAIRS[5], long=True), 22),
         ("old_man", dict(top=hx("8a8e96"), legs=hx("4a4640"), skin=SKINS[0], hair=HAIRS[3], hat=hx("4a4640"), cane=True, hunch=1, stride=0.7, tall=36), 11),
         ("kid_ball", dict(top=hx("243682"), legs=hx("f1ebdb"), skin=SKINS[1], hair=HAIRS[0], tall=28, ball=True, stride=1.1), 24),
         ("fan_flag", dict(top=hx("243682"), legs=hx("f1ebdb"), skin=SKINS[2], hair=HAIRS[2], flag=True, scarf=hx("c02020")), 20),
         ("jogger", dict(top=hx("e8e4dc"), legs=hx("243682"), skin=SKINS[3], hair=HAIRS[0], run=True, tall=37), 44),
         ("man_dog", dict(top=hx("a67838"), legs=hx("3a3a48"), skin=SKINS[1], hair=HAIRS[2]), 17)]
    for name, o, speed in P:
        n = 8; fr = [person(k, n, o) for k in range(n)]
        if name == "man_dog":   # his dog trots ahead on a lead
            fr2 = []
            for k, f in enumerate(fr):
                c = Image.new("RGBA", (40, 46)); c.paste(f, (0, 0), f); dg = dog(k, n); c.paste(dg, (22, 46 - dg.size[1]), dg)
                ImageDraw.Draw(c).line((14, 24, 36, 37), fill=hx("2a1c10")); fr2.append(c)
            fr = fr2
        strip(fr).save(os.path.join(OUT, name + ".png"))
        stride = (2.6 if not o.get("run") else 5.5) * o.get("stride", 1.0) * o.get("tall", 38) / 38.0
        J["walkers"].append({"tex": "street/" + name + ".png", "n": n, "w": fr[0].size[0], "h": fr[0].size[1], "speed": speed, "stride": round(stride, 2)})
    with open(os.path.join(OUT, "street.json"), "w") as f: json.dump(J, f, indent=1)
    print("street: %d vehicles, %d walkers, far.png cleaned: %s" % (len(J["vehicles"]), len(J["walkers"]), cleaned))
    if "--sheet" in sys.argv:
        dst = sys.argv[sys.argv.index("--sheet") + 1]
        items = [Image.open(os.path.join(STORE, v["tex"])) for v in J["vehicles"] + J["walkers"]]
        Wd = max(i.size[0] for i in items); sh = Image.new("RGBA", (Wd * 3, sum(i.size[1] + 6 for i in items)), hx("55525a"))
        y = 0
        for i in items: sh.paste(i, (0, y), i); y += i.size[1] + 6
        sh = sh.crop((0, 0, max(i.size[0] for i in items), y)); sh.resize((sh.size[0] * 3, sh.size[1] * 3), Image.NEAREST).save(dst)

if __name__ == "__main__":
    main()
