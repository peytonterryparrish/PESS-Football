"""v0.21.4 (switch life22): a little life in the menu backgrounds. The owner's 1998 pictures (GameData/UI/c98/ui2/bg, 640 x 360) stay as they
are; next to them go small pieces cut out of the same pictures, which PFLife22.cpp lays over them in whole picture pixels:

  python Tools/wc98/bg_life.py [scene ...]      -> GameData/UI/c98/ui2/life/<scene>_*.png, life.json

  sky     the clouds drift: <scene>_fg.png (the picture without its sky) over <scene>_sky.png (the sky twice as wide, its second half mirrored, so it runs round)
  crowd   the crowd stirs: four drawings of the stand, a few people up a pixel in each
  flag    a flag or a string of bunting in the wind: eight drawings
  glow    lamps and beams, laid on as light, breathing
  spark   points that light up now and then (sun on water, flash cameras, stars, towns on the map)"""
import os, sys, json
import numpy as np
from PIL import Image
from scipy import ndimage as ni
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
B = os.path.join(ROOT, "GameData", "UI", "c98", "ui2", "bg"); O = os.environ.get("PF_LIFE") or os.path.join(ROOT, "GameData", "UI", "c98", "ui2", "life")
rng = np.random.default_rng(98)


def load(s): return np.array(Image.open(os.path.join(B, s + ".png")).convert("RGB"))
def save(a, n): Image.fromarray(a.astype(np.uint8), "RGBA" if a.shape[2] == 4 else "RGB").save(os.path.join(O, n), optimize=True)
def lum(a): return a.astype(float) @ [.3, .59, .11]
def hsv(a): return np.array(Image.fromarray(a).convert("HSV")).astype(int)


M = 16   # the sky sways this many pixels to each side and back


def sky(s, a, mask, period, specks=False):
    """mask: the sky's pixels. A rim round the land and what it hides are filled with the sky beside it turned round; the clouds only sway, so little of that is ever seen"""
    if specks: l, n = ni.label(~mask, np.ones((3, 3))); sz = np.bincount(l.ravel()); sz[0] = 0; mask = mask | ((sz < 60)[l] & (l > 0))   # specks of cloud the colour test missed
    mask = ni.binary_erosion(mask, np.ones((3, 3)), border_value=1); fg = np.dstack([a, np.where(mask, 0, 255)]); h = mask.any(1).nonzero()[0].max() + 1
    ok = ni.binary_erosion(mask, np.ones((3, 3)), iterations=2, border_value=1); S = a.copy()
    d, (iy, ix) = ni.distance_transform_edt(~ok, return_indices=True); Y, X = np.mgrid[0:360, 0:640]; my, mx = np.clip(2 * iy - Y, 0, 359), np.clip(2 * ix - X, 0, 639); good = ok[my, mx]
    S[~ok] = np.where(good[..., None], a[my, mx], a[iy, ix])[~ok]; S = np.pad(S[:h], ((0, 0), (M, M), (0, 0)), mode="symmetric")
    save(S, s + "_sky.png"); save(fg[:h], s + "_fg.png"); return dict(sky=s + "_sky.png", fg=s + "_fg.png", h=int(h), m=M, period=period)


def crowd(s, a, box, mask, share=.16, n=4):
    x0, y0, x1, y1 = box; r = a[y0:y1, x0:x1]; m = mask[y0:y1, x0:x1]; F = []
    for k in range(n):
        o = np.zeros(r.shape[:2] + (4,), int)
        for y in range(1, r.shape[0] - 4, 4):
            for x in range(0, r.shape[1] - 3, 3):
                if rng.random() > share or not m[y - 1:y + 4, x:x + 3].all(): continue
                o[y - 1:y + 3, x:x + 3, :3] = r[y:y + 4, x:x + 3]; o[y - 1:y + 3, x:x + 3, 3] = 255
        F.append(o)
    nm = s + "_crowd%d.png" % y0; save(np.concatenate(F, 0), nm); return dict(file=nm, x=x0, y=y0, w=x1 - x0, h=y1 - y0, n=n, fps=3.0)


def wave(s, a, box, mask, plate, amp, n=8, length=26., fix="left", name="flag"):
    """the cloth's pixels move up and down in a wave that runs away from the pole; where it was, the plate behind shows"""
    x0, y0, x1, y1 = box; p = 4; r = a[y0:y1, x0:x1]; m = mask[y0:y1, x0:x1]; F = []; W = x1 - x0
    for k in range(n):
        o = np.zeros((y1 - y0 + 2 * p, W, 4), int); o[p:-p][m] = np.concatenate([plate[y0:y1, x0:x1][m], np.full((m.sum(), 1), 255)], 1)
        for x in range(W):
            f = x / W if fix == "left" else 1 - x / W if fix == "right" else np.sin(np.pi * x / W) if fix == "both" else 1
            d = int(round(amp * min(1, f * 1.6) * np.sin(2 * np.pi * (x / length - k / n)))); sh = 1 + .10 * np.cos(2 * np.pi * (x / length - k / n)) * min(1, f * 1.6)
            ys = np.nonzero(m[:, x])[0]
            if len(ys): o[ys + p + d, x, :3] = np.clip(r[ys, x] * sh, 0, 255); o[ys + p + d, x, 3] = 255
        F.append(o)
    nm = "%s_%s%d.png" % (s, name, x0); save(np.concatenate(F, 0), nm); return dict(file=nm, x=x0, y=y0 - p, w=W, h=y1 - y0 + 2 * p, n=n, fps=8.0)


def glow(s, a, mask, name, lo, hi, period, add=1.0, jit=0., soft=1.2):
    m = ni.gaussian_filter(mask.astype(float), soft)[..., None]; ys, xs = np.nonzero(m[..., 0] > .02); x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    c = a.astype(float) * m * add; o = np.dstack([np.clip(c, 0, 255), np.full(c.shape[:2], 255)])[y0:y1, x0:x1]; nm = "%s_glow%s.png" % (s, name); save(o, nm)
    return dict(file=nm, x=int(x0), y=int(y0), w=int(x1 - x0), h=int(y1 - y0), lo=lo, hi=hi, period=period, flicker=jit)


def sparks(pts, col, every, size=1): return dict(pts=[[int(x), int(y)] for x, y in pts], col=col, every=every, size=size)
def pick(mask, n):
    ys, xs = np.nonzero(mask); i = rng.choice(len(ys), min(n, len(ys)), replace=False); return list(zip(xs[i], ys[i]))
def top_blob(mask, seeds):   # the part of the mask joined to the seeds (the sky has no holes through a tree)
    l, _ = ni.label(mask); keep = {l[y, x] for x, y in seeds} - {0}; return np.isin(l, list(keep))
def box(x0, y0, x1, y1): m = np.zeros((360, 640), bool); m[y0:y1, x0:x1] = 1; return m


SCENES = {}
def scene(f): SCENES[f.__name__[1:]] = f; return f


def skyish(a, red=1.02, dark=90):
    """blue of any depth, and the white and lavender of clouds: never more red or green than blue, and not dark"""
    r, g, b = [a[..., i].astype(int) for i in range(3)]; return (b >= dark) & (b * 1.0 >= r * red) & (b >= g * .99) & ~((r > 60) & (g < r * .72) & (b < 200))


def poly(pts):
    from PIL import ImageDraw
    im = Image.new("1", (640, 360)); ImageDraw.Draw(im).polygon(pts, fill=1); return np.array(im)


def solid(m, n=1): return ni.binary_opening(m, np.ones((2, 2)), iterations=n)


@scene
def _01_opening_day(a):
    P = poly([(62, 0), (639, 0), (639, 158), (600, 172), (560, 178), (470, 178), (380, 188), (330, 200), (262, 196), (270, 168), (268, 160)]); m = top_blob(skyish(a) & P, [(300, 20), (420, 60), (560, 30)])
    c = box(0, 120, 640, 290) & ~skyish(a, dark=150) & (lum(a) > 25); l = (lum(a) > 190) & (hsv(a)[..., 0] < 60) & poly([(0, 0), (80, 0), (262, 150), (240, 175), (0, 80)])
    return dict(sky=sky("01_opening_day", a, m, 70.), anims=[crowd("01_opening_day", a, (0, 118, 640, 290), c)], glows=[glow("01_opening_day", a, ni.binary_dilation(l, iterations=3), "a", .0, .35, 5.)],
                sparks=[sparks([(x, y) for x, y in pick(c & box(0, 190, 640, 285), 60)], [255, 255, 255], 1.1, 2)])


@scene
def _02_floodlight_night(a):
    L = lum(a); f = box(545, 5, 640, 95) & (L > 120); beam = poly([(560, 60), (560, 24), (400, 84), (430, 150), (500, 140), (590, 80)])
    c = box(0, 235, 640, 310) & (L > 18); st = box(0, 0, 420, 190) & (L < 30)
    lamps = box(60, 225, 560, 250) & (L > 150)
    return dict(anims=[crowd("02_floodlight_night", a, (0, 240, 560, 308), c)], glows=[glow("02_floodlight_night", a, f, "a", .0, .45, 6.), glow("02_floodlight_night", a, beam, "b", .0, .8, 7., soft=16), glow("02_floodlight_night", a, ni.binary_dilation(lamps, iterations=2), "c", .0, .5, 4.)],
                sparks=[sparks(pick(c, 90), [255, 250, 220], .35, 2), sparks(pick(st, 24), [170, 190, 255], 1.6, 1)])


@scene
def _03_marseille_twilight(a):
    L = lum(a); r, g, b = [a[..., i].astype(int) for i in range(3)]; sea = poly([(400, 178), (639, 178), (639, 228), (480, 228), (440, 205)]) & (L > 60) & (r > 120); c = box(150, 222, 640, 322) & (L > 25); lamps = box(150, 195, 640, 245) & (L > 190)
    P = poly([(182, 0), (639, 0), (639, 165), (560, 166), (420, 168), (360, 170), (330, 150), (262, 132), (240, 100), (225, 96), (190, 125), (190, 60)]); m = top_blob(P & ~((r < 70) & (g < 60) & (b < 80)), [(400, 30)])
    return dict(sky=sky("03_marseille_twilight", a, m & P, 90.), anims=[crowd("03_marseille_twilight", a, (150, 222, 640, 320), c)], glows=[glow("03_marseille_twilight", a, ni.binary_dilation(lamps, iterations=2), "a", .0, .5, 5.)],
                sparks=[sparks(pick(sea, 60), [255, 220, 130], .16, 2), sparks(pick(c, 50), [255, 255, 255], 1.2, 2)])


@scene
def _05_tunnel_glow(a):
    L = lum(a); lamp = poly([(40, 0), (160, 0), (300, 170), (250, 180), (40, 60)]) & (L > 170); wet = box(120, 285, 560, 360) & (L > 105); c = box(310, 200, 505, 262) & (L > 30)
    return dict(anims=[crowd("05_tunnel_glow", a, (314, 200, 500, 258), c)], glows=[glow("05_tunnel_glow", a, ni.binary_dilation(lamp, iterations=4), "a", .0, .55, 3.4, jit=.35), glow("05_tunnel_glow", a, wet, "b", .0, .6, 2.6), glow("05_tunnel_glow", a, box(312, 157, 503, 283), "c", .0, .18, 6., soft=.5)],
                sparks=[sparks(pick(wet, 40), [190, 255, 255], .3, 1), sparks(pick(c, 20), [255, 255, 255], .9, 1)])


@scene
def _08_tricolor_boulevard(a):
    P = poly([(100, 0), (639, 0), (639, 92), (520, 102), (520, 230), (420, 270), (300, 280), (270, 215), (190, 130), (120, 50)]); m = top_blob(skyish(a) & P, [(350, 50)]); m[230:] = 0
    h, s, v = [hsv(a)[..., i] for i in range(3)]; an = []; pl = a.copy()
    for x0, y0, x1, y1, pole in ((0, 110, 42, 270, 0), (103, 183, 134, 286, 1), (219, 234, 238, 296, 1), (300, 259, 313, 300, 1)):
        k = poly({0: [(0, 113), (42, 109), (41, 264), (0, 269)], 103: [(104, 186), (133, 183), (131, 281), (104, 285)], 219: [(219, 235), (237, 234), (236, 293), (219, 295)], 300: [(301, 260), (313, 259), (312, 297), (301, 299)]}[x0]); g = a[min(350, y1 + 2):min(356, y1 + 14), x0:x1].reshape(-1, 3); pl[k] = [28, 38, 34]
        an.append(hang("08_tricolor_boulevard", a, (x0, y0, x1, y1), k, pl))
    return dict(sky=sky("08_tricolor_boulevard", a, m, 76.), anims=an, glows=[glow("08_tricolor_boulevard", a, box(45, 90, 90, 130) & (lum(a) > 140) | box(150, 190, 170, 215) & (lum(a) > 130), "a", .0, .4, 4., jit=.2)])


def hang(s, a, b, mask, plate, n=8, amp=2.4):
    """a banner hung from its top edge: each row swings sideways, more towards the foot"""
    x0, y0, x1, y1 = b; p = 4; r, m = a[y0:y1, x0:x1], mask[y0:y1, x0:x1]; H = y1 - y0; W = x1 - x0; amp = amp * min(1, W / 30 + .25); F = []
    X0 = max(0, x0 - p); px = x0 - X0
    for k in range(n):
        o = np.zeros((H, W + p + px, 4), int); o[:, px:px + W][m] = np.concatenate([plate[y0:y1, x0:x1][m], np.full((m.sum(), 1), 255)], 1)
        for y in range(H):
            f = y / H; d = int(round(amp * f * np.sin(2 * np.pi * (f * 1.1 - k / n)))); sh = 1 + .10 * f * np.cos(2 * np.pi * (f * 1.1 - k / n)); xs = np.nonzero(m[y])[0]; xt = xs + px + d; ok = (xt >= 0) & (xt < o.shape[1])
            o[y, xt[ok], :3] = np.clip(r[y, xs[ok]] * sh, 0, 255); o[y, xt[ok], 3] = 255
        F.append(o)
    nm = "%s_flag%d.png" % (s, x0); save(np.concatenate(F, 0), nm); return dict(file=nm, x=X0, y=y0, w=F[0].shape[1], h=H, n=n, fps=6.0)


@scene
def _12_bunting_square(a):
    r, g, b = [a[..., i].astype(int) for i in range(3)]; P = poly([(0, 0), (585, 0), (585, 100), (560, 118), (470, 160), (420, 170), (330, 180), (220, 180), (170, 170), (110, 140), (0, 130)])
    line = poly([(95, 148), (130, 150), (260, 150), (350, 135), (450, 100), (520, 60), (580, 20), (600, 0), (560, -8), (500, 40), (400, 90), (330, 116), (240, 130), (130, 128)])
    sk = (b > 185) & (r < 150) & (g > 50) & (g < 190); cloth = ni.binary_dilation(line & ~sk) & line
    m = top_blob((skyish(a) | (line & box(110, 0, 585, 160))) & P, [(330, 30)]) & ~cloth; pl = a.copy()
    for y in range(160):
        for x in np.nonzero(cloth[y])[0]: k = np.nonzero(m[y])[0]; pl[y, x] = a[y, k[np.abs(k - x).argmin()]] if len(k) else a[y, x]
    res = dict(sky=sky("12_bunting_square", pl, m | (cloth & P), 76.)); res["anims"] = [wave("12_bunting_square", a, (95, 0, 600, 156), cloth, pl, 2.0, fix="both", length=90., name="line")]
    # (the sky runs behind the line, so its drawings carry no plate)
    nm = res["anims"][0]["file"]; q = np.array(Image.open(os.path.join(O, nm))); H = q.shape[0] // 8; keep = np.zeros(q.shape[:2], bool)
    for k in range(8): keep[k * H:(k + 1) * H] = (np.abs(q[k * H:(k + 1) * H, :, :3].astype(int) - np.pad(pl[0:156, 95:600], ((4, 4), (0, 0), (0, 0)), mode="edge").astype(int)).sum(-1) > 8)
    q[..., 3] = np.where(keep, q[..., 3], 0); Image.fromarray(q).save(os.path.join(O, nm), optimize=True)
    res["glows"] = [glow("12_bunting_square", a, box(580, 30, 640, 100) & (lum(a) > 140), "a", .0, .35, 4., jit=.2)]; return res


@scene
def _13_cobalt_broadcast(a):
    L = lum(a); gl = poly([(420, 0), (640, 0), (640, 290), (540, 290), (420, 200)]) & (L > 35); fl = box(170, 290, 640, 360) & (L > 45); lamps = box(0, 0, 160, 70) & (L > 170)
    return dict(glows=[glow("13_cobalt_broadcast", a, gl, "a", .0, .55, 7.), glow("13_cobalt_broadcast", a, fl, "b", .0, .6, 5.), glow("13_cobalt_broadcast", a, ni.binary_dilation(lamps, iterations=2), "c", .0, .35, 6.)], sparks=[sparks(pick(gl & (L > 60), 60), [170, 210, 255], .22, 1)])


@scene
def _15_tactics_blue(a):
    L = lum(a); ln = (L > 55) & box(0, 190, 640, 360); return dict(glows=[glow("15_tactics_blue", a, ln, "a", .0, .6, 6.)], moves="tactics")


@scene
def _18_world_desk(a):
    L = lum(a); land = box(165, 75, 622, 225) & (L > 22); lamps = box(0, 0, 640, 60) & (L > 180); fl = box(170, 270, 640, 360) & (L > 30)
    towns = [(268, 118), (285, 205), (310, 200), (392, 105), (398, 112), (405, 100), (412, 118), (380, 122), (418, 190), (430, 235), (470, 120), (520, 150), (565, 130), (590, 120), (600, 215), (250, 130), (225, 120)]
    return dict(glows=[glow("18_world_desk", a, land, "a", .0, .8, 8., soft=9), glow("18_world_desk", a, fl, "b", .0, .6, 5.), glow("18_world_desk", a, ni.binary_dilation(lamps, iterations=2), "c", .0, .4, 6.)], sparks=[sparks([t for t in towns if land[max(0, t[1] - 3):t[1] + 4, max(0, t[0] - 3):t[0] + 4].any()], [255, 226, 140], .5, 2)])


@scene
def _20_rouge_locker(a):
    L = lum(a); lamp = poly([(380, 0), (520, 0), (520, 20), (400, 60), (380, 40)]) & (L > 110); wall = box(330, 0, 640, 130)
    return dict(glows=[glow("20_rouge_locker", a, ni.binary_dilation(lamp, iterations=3), "a", .0, .5, 3.1, jit=.4), glow("20_rouge_locker", a, wall, "b", .0, .5, 5.3, jit=.1, soft=22)])


@scene
def _25_france_relief(a):
    L = lum(a); h = hsv(a); sea = (h[..., 0] > 135) & (h[..., 0] < 185) & (L > 60); return dict(sparks=[sparks(pick(sea, 150), [190, 225, 255], .07, 1)], glows=[glow("25_france_relief", a, sea, "a", .0, .45, 4.5)])


@scene
def _26_tricolor_grandstand(a):
    P = poly([(0, 0), (560, 0), (470, 60), (380, 185), (420, 190), (380, 240), (300, 265), (0, 345)]); m = top_blob(skyish(a, dark=70) & P, [(100, 60)]); L = lum(a); s = "26_tricolor_grandstand"
    c = poly([(390, 250), (560, 170), (640, 150), (640, 360), (200, 360), (200, 320)]) & ~skyish(a, dark=200) & (L > 14); pl = a.copy()
    flags = {"a": [(453, 318), (575, 258), (636, 230), (632, 345), (565, 354), (505, 360), (448, 360)], "b": [(519, 210), (560, 205), (583, 195), (580, 241), (545, 241), (508, 261)], "c": [(457, 247), (478, 246), (476, 265), (455, 269)]}
    an = [crowd(s, a, (260, 160, 640, 360), c)]
    for k, p in flags.items():
        q = poly(p); ys, xs = np.nonzero(q); b = (max(0, xs.min() - 1), ys.min(), min(640, xs.max() + 2), min(356, ys.max() + 2)); q[356:] = 0; an.append(wave(s, a, b, q, a, {"a": 3., "b": 1.8, "c": 1.}[k], length={"a": 120., "b": 46., "c": 24.}[k], name="flag" + k))
    return dict(sky=sky(s, a, m, 70., True), anims=an, sparks=[sparks(pick(c, 40), [255, 255, 255], 1.4, 2)])


@scene
def _28_france_globe(a):
    L = lum(a); r, g, b = [a[..., i].astype(int) for i in range(3)]; fr = (r > 130) & (g > 110) & (b < 140); rim = poly([(265, 359), (300, 260), (380, 140), (480, 70), (639, 30), (639, 44), (500, 84), (395, 155), (315, 270), (285, 359)]) & (L > 40); st = box(0, 0, 400, 220) & (L < 26)
    return dict(glows=[glow("28_france_globe", a, ni.binary_dilation(fr, iterations=3), "a", .0, .5, 3.2), glow("28_france_globe", a, rim, "b", .0, .6, 6.)], sparks=[sparks(pick(st, 40), [190, 205, 255], .5, 1)])


@scene
def _29_training_ground(a):
    r, g, b = [a[..., i].astype(int) for i in range(3)]; L = lum(a); P = poly([(0, 0), (639, 0), (639, 255), (430, 262), (310, 262), (270, 230), (110, 200), (0, 130)]); dk = (L < 70) & (b < 112) | (g > r * 1.05) & (g > b) | (np.abs(r - b) < 26) & (L < 84) & (b < 100)
    mast = box(584, 116, 624, 262) & ((g > 150) & (b > 110) | (b > r * .8) & (r < 150)); hull = poly([(34, 4), (98, 28), (94, 62), (76, 72), (72, 205), (42, 205), (48, 70), (30, 44)]) | poly([(574, 100), (632, 100), (632, 146), (609, 146), (613, 262), (597, 262), (600, 146), (584, 146)]); m = top_blob(P & ~dk & ~mast & ~hull, [(300, 40), (500, 60)]); m[228:] = 0; lamps = (box(25, 5, 105, 65) | box(580, 115, 632, 145)) & (L > 150)
    return dict(sky=sky("29_training_ground", a, m, 90.), glows=[glow("29_training_ground", a, ni.binary_dilation(lamps, iterations=3), "a", .0, .5, 4.), glow("29_training_ground", a, poly([(330, 225), (500, 225), (470, 262), (360, 262)]) & (L > 120), "b", .0, .25, 7.)], birds=True)


def film(s, n=24):
    """a small film of a scene as the game lays it, to look at"""
    J = json.load(open(os.path.join(O, "life.json")))["scenes"][s]; a = np.dstack([load(s), np.full((360, 640), 255)]); im = lambda f: Image.open(os.path.join(O, f)).convert("RGBA"); out = []
    for t in range(n):
        T = t / 6.; f = Image.fromarray(a.astype(np.uint8), "RGBA")
        if "sky" in J:
            k = J["sky"]; d = int(round(k["m"] * np.sin(2 * np.pi * T / k["period"]))); S = im(k["sky"]); f.paste(S, (-k["m"] + d, 0)); g = im(k["fg"]); f.alpha_composite(g, (0, 0))
        for q in J.get("anims", []): g = im(q["file"]).crop((0, (int(T * q["fps"]) % q["n"]) * q["h"], q["w"], (int(T * q["fps"]) % q["n"] + 1) * q["h"])); f.alpha_composite(g, (q["x"], max(0, q["y"])), (0, max(0, -q["y"])))
        F = np.array(f)[..., :3].astype(float)
        for q in J.get("glows", []): g = np.array(im(q["file"]))[..., :3] * (q["lo"] + (q["hi"] - q["lo"]) * (.5 - .5 * np.cos(2 * np.pi * T / q["period"]))); F[q["y"]:q["y"] + q["h"], q["x"]:q["x"] + q["w"]] += g
        out.append(Image.fromarray(np.clip(F, 0, 255).astype(np.uint8)))
    return out


if __name__ == "__main__":
    os.makedirs(O, exist_ok=True); p = os.path.join(O, "life.json"); J = json.load(open(p)) if os.path.exists(p) else {"scenes": {}}
    for s in sys.argv[1:] or list(SCENES):
        J["scenes"][s] = SCENES[s](load(s)); print(s, {k: len(v) if isinstance(v, list) else v for k, v in J["scenes"][s].items()}, flush=True)
    json.dump(J, open(p, "w"), separators=(",", ":"), default=int)
