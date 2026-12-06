#!/usr/bin/env python3
"""COUPE 98 - the CARD STORE art (v0.15).

A 2.5D side-scrolling pixel shop, "LE COIN DES CARTES - chez Marcel", a 1998 French tabac-presse crossed with a
collector's card shop.  Everything is drawn here by hand in numpy/PIL, nothing is downloaded or generated elsewhere.

Writes GameData/UI/store/:
  far.png   (parallax 0.50, 1920 x 540)  the street outside, seen through the windows and the door
  room.png  (parallax 1.00, 2880 x 540)  the shop; the window/door glass is transparent so far.png shows through
  near.png  (parallax 1.25, 3360 x 540)  foreground props that pass in front of your man (transparent elsewhere)
  keeper_idle_NN.png / keeper_talk_NN.png  Marcel behind the counter (76 x 70, bottom row = his hands on the zinc)
  fan_NN / neon_NN / steam_NN / pendulum_NN / tv_NN .png  ambient loops
  store.json
and the preview ArtWork/coupe/store_v015/preview.png (+ crops).

How it is painted: every pixel holds a material (a 9-step hue-shifted ramp made from one base colour), a shade
offset (bevels, grain, folds) and the scene's light field (lamp pools, window light, shadows) is added on top; the
sum is quantised to the ramp with a 4x4 Bayer ordered dither.  So the palette stays small and warm and the light
pools fall across everything consistently.  The 2.5D cue is an oblique projection: depth shifts things right and
up, so the floor tiles lean, recesses show their left inner side, and everything below the eye line (y 290) shows
its top surface while shelves above it show their underside.

Run:  python Tools/coupe/store_art.py
"""
import os, json, math, colorsys
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(ROOT, 'GameData', 'UI', 'store')
PREV = os.path.join(ROOT, 'ArtWork', 'coupe', 'store_v015')

SW, SH = 2880, 540          # the shop
VIEW = 960                  # shop pixels across one screen
FLOOR_Y = 470               # your man's feet
HORIZON = 290               # the eye line (oblique 2.5D)
WALL_BASE = 400             # back wall meets the floor
OBL = 0.42                  # oblique shift: x moves -OBL per pixel toward the viewer

# ----------------------------------------------------------------------------------------------- palette & ramps
P = dict(
    ink='#24160f', wdk='#4a2a1a', wood='#6c3f26', wmd='#875231', oak='#a66e3c', pine='#c48c52',
    brass='#c49a45', gold='#e2ba4c', wall='#b0803f', cream='#e9d8ae', paper='#e4d9bd', white='#f1ebdb',
    terra='#8a432e', tile='#bb9c74', grout='#4e3828',
    red='#c2352f', blue='#30519f', navy='#202c5a', green='#3e7449', bottle='#2e5b3d', burg='#7a2532',
    skin='#e0a47b', grey='#8b8478', slate='#4b4a52', black='#2c2422', yellow='#e8c248', orange='#d7792f',
    pink='#d8707d', teal='#3b8987', sky='#b9d2d8', sky2='#f2cf98', glass='#9fb9ae', baize='#3a6843',
    velr='#6c1f2b', velb='#1d285a', zinc='#a49f95', felt='#27325e', bluegrey='#41536f', ochre='#a9792b',
    lamp='#ffe7a2', neon='#ff4f86', stone='#dccaa6', stone2='#d2b89a', stone3='#e3d3b8', shutter='#5d7f8c',
    shutter2='#6f8a5e', awn='#b8302a', leaf='#4d7a38', pot='#b05a34', road='#6a6670', asphalt='#5b5862',
    hair='#5e4e44', apron='#283a78', shirt='#efe6d2', mous='#4f4038', lips='#9a3a36', felt2='#2f2a48',
    pinkskin='#e8907c', ginger='#d98a3c', sepia='#a88a62', mauve='#8a6a8a', olive='#7a7a3a', cobalt='#2a6ab0',
)

RAMP_N, MID = 9, 4
_MATS, _RAMPS = {}, []


def hx(h):
    h = h.lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def _toward(h, t, a):
    d = ((t - h + 0.5) % 1.0) - 0.5
    return (h + d * a) % 1.0


def make_ramp(rgb):
    r, g, b = [v / 255 for v in rgb]
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    out = []
    for k in range(-MID, RAMP_N - MID):
        if k < 0:
            t = -k / MID
            l2 = l - (l - 0.045) * t * 0.9
            h2 = _toward(h, 0.97, 0.20 * t) if s > 0.06 else h
            s2 = min(1.0, s + 0.12 * t) if s > 0.06 else s
        elif k > 0:
            t = k / (RAMP_N - 1 - MID)
            l2 = l + (0.97 - l) * t * 0.82
            h2 = _toward(h, 0.13, 0.25 * t) if s > 0.06 else h
            s2 = s * (1 - 0.22 * t)
        else:
            l2, h2, s2 = l, h, s
        out.append(tuple(int(round(v * 255)) for v in colorsys.hls_to_rgb(h2, max(0, min(1, l2)), max(0, min(1, s2)))))
    return out


def M(col):
    key = P.get(col, col)
    if key not in _MATS:
        _MATS[key] = len(_RAMPS)
        _RAMPS.append(np.array(make_ramp(hx(key)), np.uint8))
    return _MATS[key]


B4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) + 0.5) / 16.0

# ----------------------------------------------------------------------------------------------- fonts
F5SRC = """A 01110 10001 10001 11111 10001 10001 10001
B 11110 10001 10001 11110 10001 10001 11110
C 01110 10001 10000 10000 10000 10001 01110
D 11110 10001 10001 10001 10001 10001 11110
E 11111 10000 10000 11110 10000 10000 11111
F 11111 10000 10000 11110 10000 10000 10000
G 01110 10001 10000 10111 10001 10001 01111
H 10001 10001 10001 11111 10001 10001 10001
I 01110 00100 00100 00100 00100 00100 01110
J 00111 00010 00010 00010 00010 10010 01100
K 10001 10010 10100 11000 10100 10010 10001
L 10000 10000 10000 10000 10000 10000 11111
M 10001 11011 10101 10101 10001 10001 10001
N 10001 10001 11001 10101 10011 10001 10001
O 01110 10001 10001 10001 10001 10001 01110
P 11110 10001 10001 11110 10000 10000 10000
Q 01110 10001 10001 10001 10101 10010 01101
R 11110 10001 10001 11110 10100 10010 10001
S 01111 10000 10000 01110 00001 00001 11110
T 11111 00100 00100 00100 00100 00100 00100
U 10001 10001 10001 10001 10001 10001 01110
V 10001 10001 10001 10001 10001 01010 00100
W 10001 10001 10001 10101 10101 10101 01010
X 10001 10001 01010 00100 01010 10001 10001
Y 10001 10001 10001 01010 00100 00100 00100
Z 11111 00001 00010 00100 01000 10000 11111
0 01110 10001 10011 10101 11001 10001 01110
1 00100 01100 00100 00100 00100 00100 01110
2 01110 10001 00001 00010 00100 01000 11111
3 11111 00010 00100 00010 00001 10001 01110
4 00010 00110 01010 10010 11111 00010 00010
5 11111 10000 11110 00001 00001 10001 01110
6 00110 01000 10000 11110 10001 10001 01110
7 11111 00001 00010 00100 01000 01000 01000
8 01110 10001 10001 01110 10001 10001 01110
9 01110 10001 10001 01111 00001 00010 01100
! 00100 00100 00100 00100 00100 00000 00100
. 00000 00000 00000 00000 00000 01100 01100
- 00000 00000 00000 01110 00000 00000 00000
' 00100 00100 01000 00000 00000 00000 00000
: 00000 01100 01100 00000 01100 01100 00000
& 01100 10010 10100 01000 10101 10010 01101"""
F3SRC = """A 010 101 111 101 101
B 110 101 110 101 110
C 011 100 100 100 011
D 110 101 101 101 110
E 111 100 110 100 111
F 111 100 110 100 100
G 011 100 101 101 011
H 101 101 111 101 101
I 111 010 010 010 111
J 001 001 001 101 010
K 101 101 110 101 101
L 100 100 100 100 111
M 101 111 111 101 101
N 110 101 101 101 101
O 010 101 101 101 010
P 110 101 110 100 100
Q 010 101 101 110 011
R 110 101 110 101 101
S 011 100 010 001 110
T 111 010 010 010 010
U 101 101 101 101 111
V 101 101 101 101 010
W 101 101 111 111 101
X 101 101 010 101 101
Y 101 101 010 010 010
Z 111 001 010 100 111
0 111 101 101 101 111
1 010 110 010 010 111
2 110 001 010 100 111
3 110 001 010 001 110
4 101 101 111 001 001
5 111 100 110 001 110
6 011 100 111 101 111
7 111 001 010 010 010
8 111 101 111 101 111
9 111 101 111 001 110
! 010 010 010 000 010
. 000 000 000 000 010
- 000 000 111 000 000
' 010 010 000 000 000
: 000 010 000 010 000
/ 001 001 010 100 100
& 010 101 010 101 011"""


def _font(src):
    f = {}
    for ln in src.splitlines():
        p = ln.split()
        f[p[0]] = np.array([[ch == '1' for ch in row] for row in p[1:]], bool)
    return f


F5, F3 = _font(F5SRC), _font(F3SRC)


def text_mask(s, font=F5, sc=1, gap=1):
    gw = next(iter(font.values())).shape[1]
    gh = next(iter(font.values())).shape[0]
    w = max(1, len(s) * (gw + gap) - gap)
    m = np.zeros((gh, w), bool)
    for i, ch in enumerate(s.upper()):
        g = font.get(ch)
        if g is not None:
            m[:, i * (gw + gap):i * (gw + gap) + gw] = g
    if sc > 1:
        m = np.kron(m, np.ones((sc, sc), bool))
    return m


def tw(s, font=F5, sc=1, gap=1):
    return text_mask(s, font, sc, gap).shape[1]


# ----------------------------------------------------------------------------------------------- noise helpers
def vnoise(w, h, cell, seed):
    rng = np.random.default_rng(seed)
    gw, gh = w // cell + 2, h // cell + 2
    g = rng.random((gh, gw)).astype(np.float32)
    im = Image.fromarray((g * 255).astype(np.uint8)).resize((gw * cell, gh * cell), Image.BILINEAR)
    return np.asarray(im, np.float32)[:h, :w] / 255.0


def grain(w, h, seed, horiz=True, period=4.6, amp=1.0):
    """wood grain: discrete dark streaks and a few light ones along the board, a little wobble, the odd knot"""
    if not horiz:
        return grain(h, w, seed, True, period, amp).T
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    ph = rng.random() * 20
    wob = 2.0 * np.sin(xx / 41.0 + ph) + 0.9 * np.sin(xx / 13.0 + ph * 1.7) + 0.5 * np.sin(xx / 5.3 + ph * 2.3)
    g = np.sin((yy + wob) * 2 * np.pi / period + ph)
    out = np.where(g > 0.80, -0.75, np.where(g < -0.90, 0.40, 0.0)).astype(np.float32)
    out += (vnoise(w, h, 23, seed + 7) - 0.5) * 0.5
    for _ in range(max(0, int(w * h / 9000))):
        kx, ky = rng.integers(0, max(1, w)), rng.integers(0, max(1, h))
        d = np.sqrt(((xx - kx) / 3.2) ** 2 + ((yy - ky) / 1.6) ** 2)
        out[(d > 0.8) & (d < 1.6)] = -0.9
        out[d <= 0.8] = -1.4
    return out * amp


# ----------------------------------------------------------------------------------------------- the canvas
class Cv:
    def __init__(s, W, H, amb=0.0):
        s.W, s.H = W, H
        s.m = np.full((H, W), -1, np.int32)
        s.sh = np.zeros((H, W), np.float32)
        s.em = np.zeros((H, W), bool)
        s.al = np.full((H, W), 255, np.uint8)
        s.L = np.full((H, W), amb, np.float32)

    def _r(s, x0, y0, x1, y1):
        return int(max(0, x0)), int(max(0, y0)), int(min(s.W, x1)), int(min(s.H, y1))

    def rect(s, x0, y0, x1, y1, col, sh=0.0, em=False, al=255):
        ox, oy = int(x0), int(y0)
        X0, Y0, X1, Y1 = s._r(x0, y0, x1, y1)
        if X1 <= X0 or Y1 <= Y0:
            return
        s.m[Y0:Y1, X0:X1] = M(col)
        s.sh[Y0:Y1, X0:X1] = sh[Y0 - oy:Y1 - oy, X0 - ox:X1 - ox] if np.ndim(sh) else sh
        s.em[Y0:Y1, X0:X1] = em
        s.al[Y0:Y1, X0:X1] = al

    def put(s, x0, y0, msk, col, sh=0.0, em=False, al=255):
        x0, y0 = int(x0), int(y0)
        h, w = msk.shape
        X0, Y0, X1, Y1 = s._r(x0, y0, x0 + w, y0 + h)
        if X1 <= X0 or Y1 <= Y0:
            return
        mk = msk[Y0 - y0:Y1 - y0, X0 - x0:X1 - x0]
        sl = (slice(Y0, Y1), slice(X0, X1))
        s.m[sl][mk] = M(col)
        s.sh[sl][mk] = sh[Y0 - y0:Y1 - y0, X0 - x0:X1 - x0][mk] if np.ndim(sh) else sh
        s.em[sl][mk] = em
        s.al[sl][mk] = al

    def px(s, x, y, col, sh=0.0, em=False, al=255):
        x, y = int(x), int(y)
        if 0 <= x < s.W and 0 <= y < s.H:
            s.m[y, x] = M(col); s.sh[y, x] = sh; s.em[y, x] = em; s.al[y, x] = al

    def add(s, x0, y0, x1, y1, d):
        X0, Y0, X1, Y1 = s._r(x0, y0, x1, y1)
        if X1 > X0 and Y1 > Y0:
            s.sh[Y0:Y1, X0:X1] += d

    def addm(s, x0, y0, msk, d):
        x0, y0 = int(x0), int(y0)
        h, w = msk.shape
        X0, Y0, X1, Y1 = s._r(x0, y0, x0 + w, y0 + h)
        if X1 > X0 and Y1 > Y0:
            mk = msk[Y0 - y0:Y1 - y0, X0 - x0:X1 - x0]
            s.sh[Y0:Y1, X0:X1][mk] += d

    def _pmask(s, pts):
        xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
        bx0, by0 = int(math.floor(min(xs))), int(math.floor(min(ys)))
        bx1, by1 = int(math.ceil(max(xs))) + 1, int(math.ceil(max(ys))) + 1
        im = Image.new('1', (bx1 - bx0, by1 - by0), 0)
        ImageDraw.Draw(im).polygon([(x - bx0, y - by0) for x, y in pts], fill=1)
        return bx0, by0, np.array(im, bool)

    def poly(s, pts, col, sh=0.0, em=False, al=255):
        bx, by, mk = s._pmask(pts)
        s.put(bx, by, mk, col, sh, em, al)

    def ellm(s, cx, cy, rx, ry):
        x0, y0 = int(math.floor(cx - rx)), int(math.floor(cy - ry))
        x1, y1 = int(math.ceil(cx + rx)) + 1, int(math.ceil(cy + ry)) + 1
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        mk = ((xx + 0.5 - cx) / max(rx, 0.5)) ** 2 + ((yy + 0.5 - cy) / max(ry, 0.5)) ** 2 <= 1.0
        return x0, y0, mk

    def ell(s, cx, cy, rx, ry, col, sh=0.0, em=False, al=255):
        x0, y0, mk = s.ellm(cx, cy, rx, ry)
        s.put(x0, y0, mk, col, sh, em, al)

    def line(s, x0, y0, x1, y1, col, sh=0.0, em=False, al=255, w=1):
        bx0, by0 = int(min(x0, x1)) - w, int(min(y0, y1)) - w
        bx1, by1 = int(max(x0, x1)) + w + 1, int(max(y0, y1)) + w + 1
        im = Image.new('1', (bx1 - bx0, by1 - by0), 0)
        ImageDraw.Draw(im).line([(x0 - bx0, y0 - by0), (x1 - bx0, y1 - by0)], fill=1, width=w)
        s.put(bx0, by0, np.array(im, bool), col, sh, em, al)

    def text(s, x, y, st, col, font=F5, sc=1, sh=0.0, em=False, gap=1, shadow=None, center=False):
        mk = text_mask(st, font, sc, gap)
        if center:
            x = int(round(x - mk.shape[1] / 2))
        if shadow is not None:
            s.put(x + sc, y + sc, mk, shadow[0], shadow[1], em)
        s.put(x, y, mk, col, sh, em)
        return mk.shape[1]

    def erase(s, x0, y0, x1, y1):
        X0, Y0, X1, Y1 = s._r(x0, y0, x1, y1)
        s.m[Y0:Y1, X0:X1] = -1

    def light(s, cx, cy, rx, ry, amt, p=1.6):
        X0, Y0, X1, Y1 = s._r(cx - rx, cy - ry, cx + rx + 1, cy + ry + 1)
        if X1 <= X0 or Y1 <= Y0:
            return
        yy, xx = np.mgrid[Y0:Y1, X0:X1].astype(np.float32)
        d = np.sqrt(((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2)
        s.L[Y0:Y1, X0:X1] += amt * np.clip(1 - d, 0, 1) ** p

    def lrect(s, x0, y0, x1, y1, amt, soft=0):
        X0, Y0, X1, Y1 = s._r(x0 - soft, y0 - soft, x1 + soft, y1 + soft)
        if X1 <= X0 or Y1 <= Y0:
            return
        if soft <= 0:
            s.L[Y0:Y1, X0:X1] += amt
            return
        yy, xx = np.mgrid[Y0:Y1, X0:X1].astype(np.float32)
        dx = np.maximum(np.maximum(x0 - xx, xx - (x1 - 1)), 0)
        dy = np.maximum(np.maximum(y0 - yy, yy - (y1 - 1)), 0)
        f = np.clip(1 - np.sqrt(dx * dx + dy * dy) / soft, 0, 1)
        s.L[Y0:Y1, X0:X1] += amt * f

    def lgrad(s, x0, y0, x1, y1, a0, a1, vertical=True):
        X0, Y0, X1, Y1 = s._r(x0, y0, x1, y1)
        if X1 <= X0 or Y1 <= Y0:
            return
        if vertical:
            t = (np.arange(Y0, Y1, dtype=np.float32) - y0) / max(1, (y1 - y0 - 1))
            s.L[Y0:Y1, X0:X1] += (a0 + (a1 - a0) * t)[:, None]
        else:
            t = (np.arange(X0, X1, dtype=np.float32) - x0) / max(1, (x1 - x0 - 1))
            s.L[Y0:Y1, X0:X1] += (a0 + (a1 - a0) * t)[None, :]

    def lpoly(s, pts, amt, soft=3):
        bx, by, mk = s._pmask(pts)
        f = mk.astype(np.float32)
        if soft > 0:  # a blurred edge so the dither ramps across it
            im = Image.fromarray((f * 255).astype(np.uint8)).filter(__import__('PIL.ImageFilter', fromlist=['x']).BoxBlur(soft))
            f = np.asarray(im, np.float32) / 255.0
        h, w = f.shape
        X0, Y0, X1, Y1 = s._r(bx, by, bx + w, by + h)
        if X1 > X0 and Y1 > Y0:
            s.L[Y0:Y1, X0:X1] += amt * f[Y0 - by:Y1 - by, X0 - bx:X1 - bx]

    def render(s, D=0.62):
        H, W = s.H, s.W
        lvl = MID + s.sh + np.where(s.em, 0.0, s.L)
        by = B4[np.arange(H)[:, None] % 4, np.arange(W)[None, :] % 4]
        t = 0.5 + (by - 0.5) * D
        idx = np.clip(np.floor(lvl + t), 0, RAMP_N - 1).astype(np.int32)
        R = np.stack(_RAMPS)
        rgb = R[np.clip(s.m, 0, None), idx]
        a = np.where(s.m >= 0, s.al, 0).astype(np.uint8)
        return np.dstack([rgb, a]).astype(np.uint8)


def save(arr, name):
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray(arr, 'RGBA').save(os.path.join(OUT, name), optimize=True)


# ----------------------------------------------------------------------------------------------- props (shared)
def bevel(c, x0, y0, x1, y1, col, sh=0.0, hi=0.9, lo=-1.2, grain_arr=None):
    c.rect(x0, y0, x1, y1, col, sh if grain_arr is None else grain_arr + sh)
    c.add(x0, y0, x1, y0 + 1, hi); c.add(x0, y0 + 1, x0 + 1, y1, hi * 0.6)
    c.add(x0, y1 - 1, x1, y1, lo); c.add(x1 - 1, y0 + 1, x1, y1 - 1, lo * 0.7)


def board(c, x0, x1, y, col='oak', depth=5, seed=0, rail=False):
    """a shelf board whose front face top is at y; below the eye line its top shows, above it its underside"""
    w = x1 - x0
    g = grain(w, 4, seed, True, period=3.1, amp=0.8)
    if y >= HORIZON:
        c.rect(x0 + 2, y - 3, x1 + 2, y, col, 0.9 + g[:3])          # top surface, shifted right (deeper)
        c.rect(x0, y, x1, y + 4, col, g)
        c.add(x0, y, x1, y + 1, 0.7); c.add(x0, y + 3, x1, y + 4, -1.3)
    else:
        c.rect(x0, y, x1, y + 4, col, g)
        c.add(x0, y, x1, y + 1, 0.8); c.add(x0, y + 3, x1, y + 4, -0.6)
        c.rect(x0 + 1, y + 4, x1 + 1, y + 4 + max(1, depth // 2), col, -2.0)  # underside
        c.lrect(x0, y + 4, x1 + 2, y + 16, -0.6, soft=4)                     # its shadow on the wall
    if rail:
        c.rect(x0, y + 1, x1, y + 2, 'brass', 0.6)


def books(c, rng, x0, x1, ybot, hmin, hmax, cols, binders=False):
    x = x0
    while x < x1 - 3:
        w = int(rng.integers(6, 10) if binders else rng.integers(3, 7))
        if x + w > x1:
            break
        if rng.random() < 0.07:
            x += int(rng.integers(2, 4)); continue
        h = int(rng.integers(hmin, hmax + 1))
        col = cols[int(rng.integers(len(cols)))]
        top = ybot - h
        c.rect(x, top, x + w, ybot, col, float(rng.uniform(-0.3, 0.3)))
        c.add(x, top, x + 1, ybot, 0.7); c.add(x + w - 1, top, x + w, ybot, -1.3); c.add(x, top, x + w, top + 1, 1.0)
        if binders:
            c.rect(x + 1, top + h // 3, x + w - 1, top + h // 3 + 5, 'paper', 0.3)
            c.px(x + w // 2, top + h // 3 + 2, 'ink', -1)
            c.ell(x + w / 2, ybot - 5, 1.2, 1.2, 'ink', -1)
        else:
            if h > 9:
                c.rect(x + 1, top + 2, x + w - 1, top + 3, 'gold', 0.4)
            if h > 13 and rng.random() < 0.6:
                c.rect(x + 1, ybot - 4, x + w - 1, ybot - 3, 'gold', 0.0)
            if w >= 5 and h > 14 and rng.random() < 0.5:
                c.rect(x + 2, top + 5, x + w - 2, top + h // 2, 'cream', -0.4)
        x += w
    return x


def jar(c, rng, x, ybot, w, h, cols, lid='red'):
    top = ybot - h
    c.rect(x + 1, top, x + w - 1, top + 3, lid, 0.2); c.add(x + 1, top, x + w - 1, top + 1, 1.0); c.add(x + 1, top + 2, x + w - 1, top + 3, -1.0)
    c.rect(x + 2, top + 3, x + w - 2, top + 4, 'glass', -0.8)
    body = (top + 4, ybot)
    c.rect(x, body[0] + 1, x + w, ybot, 'glass', -0.3)
    c.rect(x + 1, body[0], x + w - 1, body[0] + 1, 'glass', 0.2)
    fill = body[0] + int((ybot - body[0]) * rng.uniform(0.15, 0.4))
    for yy in range(fill, ybot - 1):
        for xx in range(x + 1, x + w - 1):
            if rng.random() < 0.9:
                c.px(xx, yy, cols[int(rng.integers(len(cols)))], float(rng.uniform(-0.6, 0.9)))
    c.add(x, body[0] + 1, x + 1, ybot, -1.6); c.add(x + w - 1, body[0] + 1, x + w, ybot, -1.6)
    c.rect(x + 2, body[0] + 2, x + 3, ybot - 3, 'white', 1.2)
    c.rect(x + 1, ybot - 1, x + w - 1, ybot, 'glass', -1.8)


def ball(c, cx, cy, r, sh=0.0):
    x0, y0, mk = c.ellm(cx, cy, r, r)
    h, w = mk.shape
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx, ny = (xx + x0 + 0.5 - cx) / r, (yy + y0 + 0.5 - cy) / r
    shade = 0.9 - 1.2 * (nx * 0.5 + ny * 0.85 + 0.3) + sh
    c.put(x0, y0, mk, 'white', shade.astype(np.float32))
    pts = [(0, 0), (0.0, -0.78), (0.75, -0.25), (0.48, 0.66), (-0.48, 0.66), (-0.75, -0.25)]
    pm = np.zeros_like(mk)
    for px_, py_ in pts:
        pm |= ((nx - px_) ** 2 + (ny - py_) ** 2) < ((0.12 if r > 6 else 0.2) if (px_, py_) == (0, 0) else (0.04 if r > 6 else 0.07))
    c.put(x0, y0, pm & mk, 'black', (shade * 0.4).astype(np.float32))
    edge = mk & ~np.pad(mk, 1)[2:, 1:-1] | mk & ~np.pad(mk, 1)[1:-1, 2:]
    c.addm(x0, y0, edge, -1.0)


def trophy(c, x, ybot, h=22):
    cx = x + 7
    c.rect(cx - 6, ybot - 3, cx + 7, ybot, 'wdk', 0.0); c.add(cx - 6, ybot - 3, cx + 7, ybot - 2, 0.8)
    c.rect(cx - 4, ybot - 6, cx + 5, ybot - 3, 'brass', -0.3)
    c.rect(cx, ybot - h + 10, cx + 1, ybot - 6, 'brass', 0.3)
    c.ell(cx + 0.5, ybot - h + 6, 5.5, 6, 'brass', 0.0)
    c.rect(cx - 5, ybot - h, cx + 6, ybot - h + 5, 'brass', 0.2)
    c.add(cx - 4, ybot - h + 1, cx - 2, ybot - h + 9, 1.5); c.add(cx + 3, ybot - h + 2, cx + 6, ybot - h + 10, -1.2)
    c.px(cx - 7, ybot - h + 2, 'brass', 0); c.px(cx - 7, ybot - h + 3, 'brass', 0); c.px(cx - 6, ybot - h + 4, 'brass', -0.5)
    c.px(cx + 7, ybot - h + 2, 'brass', -0.5); c.px(cx + 7, ybot - h + 3, 'brass', -0.5); c.px(cx + 6, ybot - h + 4, 'brass', -1)
    c.rect(cx - 5, ybot - h, cx + 6, ybot - h + 1, 'brass', 1.3)


def scarf(c, x, ytop, length, cols, w=7):
    c.rect(x, ytop - 2, x + w, ytop + 2, cols[0], 0.6)  # over the rail
    y = ytop + 2; i = 0
    while y < ytop + length:
        hh = min(4, ytop + length - y)
        c.rect(x, y, x + w, y + hh, cols[i % len(cols)], 0.0)
        y += hh; i += 1
    c.add(x, ytop, x + 1, ytop + length, 0.6); c.add(x + w - 1, ytop, x + w, ytop + length, -1.0)
    for k in range(w):
        if k % 2 == 0:
            c.rect(x + k, ytop + length, x + k + 1, ytop + length + 3, cols[0], -0.3)
    c.text(x + 2, ytop + length // 2 - 2, 'I', 'white', F3, sh=0.5) if length > 30 and w > 5 else None


def magazine(c, rng, x, y, w, h, base, title, art='player'):
    c.rect(x, y, x + w, y + h, base, 0.2)
    c.rect(x, y, x + w, y + 7, 'white', 0.5)
    c.text(x + 1, y + 1, title[:max(1, (w - 1) // 4)], base, F3, sh=-1.4)
    if art == 'player':
        cx = x + w // 2 + int(rng.integers(-2, 3))
        c.ell(cx, y + 11, 2, 2, 'skin', 0.3)
        c.rect(cx - 3, y + 13, cx + 4, y + 20, 'white' if base not in ('white', 'cream') else 'blue', 0.2)
        c.rect(cx - 3, y + 20, cx + 4, y + 23, 'navy', 0)
    elif art == 'ball':
        ball(c, x + w / 2, y + 15, 4.5)
    else:
        c.rect(x + 2, y + 9, x + w - 2, y + h - 8, 'green', -0.4)
        c.rect(x + w // 2, y + 9, x + w // 2 + 1, y + h - 8, 'white', 0.2)
    for k in range(2):
        c.rect(x + 2, y + h - 6 + k * 3, x + w - 2 - 3 * k, y + h - 5 + k * 3, 'ink' if base in ('white', 'cream', 'yellow') else 'white', -0.5)
    c.add(x, y, x + 1, y + h, 0.6); c.add(x + w - 1, y, x + w, y + h, -1.2); c.add(x, y + h - 1, x + w, y + h, -1.0)


def newspaper(c, rng, x, y, w, h, title):
    c.rect(x, y, x + w, y + h, 'paper', 0.2)
    c.text(x + w // 2, y + 2, title, 'ink', F3, sh=-1.0, center=True)
    c.rect(x + 2, y + 8, x + w - 2, y + 9, 'ink', -0.6)
    c.rect(x + 2, y + 11, x + w - 2, y + 13, 'ink', -0.2)   # headline
    c.rect(x + 2, y + 14, x + w - 8, y + 16, 'ink', -0.2)
    ph = int(rng.integers(0, 2))
    c.rect(x + 2 + ph * (w // 2 - 2), y + 18, x + 2 + ph * (w // 2 - 2) + w // 2 - 2, y + h - 3, 'grey', 0.0)
    if rng.random() < 0.5:
        c.rect(x + 2 + ph * (w // 2 - 2), y + 18, x + 2 + ph * (w // 2 - 2) + w // 2 - 2, y + 20, 'blue', 0.3)
    for yy in range(y + 18, y + h - 2, 2):
        xs = x + 2 + (1 - ph) * (w // 2)
        c.rect(xs, yy, xs + w // 2 - 4, yy + 1, 'grey', -0.6)
    c.add(x, y, x + w, y + 1, 0.6); c.add(x + w - 1, y, x + w, y + h, -1.0)
    c.rect(x, y + h - 1, x + w, y + h, 'paper', -1.2)


def pennant(c, x, y, cols, w=10, h=14):
    for k, col in enumerate(cols):
        pass
    c.poly([(x, y), (x + w, y + 3), (x, y + 6)], cols[0], 0.2)
    c.poly([(x, y + 2), (x + w * 0.7, y + 3.5), (x, y + 5)], cols[1 % len(cols)], 0.2)


def bunting(c, x0, x1, y, sag=10, step=12, cols=('blue', 'white', 'red')):
    n = int((x1 - x0) / step)
    pts = []
    for i in range(n + 1):
        t = i / n
        pts.append((x0 + (x1 - x0) * t, y + sag * 4 * t * (1 - t)))
    for i in range(n):
        c.line(pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], 'ink', -0.5)
    for i in range(n):
        ax, ay = pts[i][0] + 2, pts[i][1] + 1 + sag * 0.15
        col = cols[i % len(cols)]
        c.poly([(ax, ay), (ax + 7, ay), (ax + 3.5, ay + 8)], col, 0.3)
        c.px(ax + 1, ay + 1, col, 1.2)


def pendant(c, cx, ybot, top=0):
    cx = int(cx)
    c.rect(cx, top, cx + 1, ybot - 11, 'ink', -0.5)
    c.rect(cx - 1, ybot - 12, cx + 2, ybot - 9, 'brass', 0.3)
    c.poly([(cx - 3, ybot - 9), (cx + 4, ybot - 9), (cx + 12, ybot - 1), (cx - 11, ybot - 1)], 'bottle', 0.0)
    c.add(cx - 3, ybot - 9, cx + 1, ybot - 7, 1.3)
    c.poly([(cx - 4, ybot - 7), (cx - 1, ybot - 7), (cx - 7, ybot - 2), (cx - 9, ybot - 2)], 'bottle', 1.3)
    c.rect(cx - 12, ybot - 1, cx + 13, ybot + 1, 'cream', 0.8, em=True)
    c.ell(cx + 0.5, ybot + 1.5, 4, 2.5, 'lamp', 1.8, em=True)


def wainscot(c, x0, x1, y0=304, y1=388, seed=0):
    g = grain(x1 - x0, y1 - y0, seed, False, period=3.7, amp=0.8)
    c.rect(x0, y0, x1, y1, 'wmd', g)
    pw = 64
    for px0 in range(x0 - (x0 % pw), x1, pw):
        a, b = max(x0, px0 + 12), min(x1, px0 + pw - 4)
        if b - a < 10:
            continue
        c.rect(a, y0 + 8, b, y1 - 8, 'wmd', 0.3 + g[8:y1 - y0 - 8, a - x0:b - x0])
        c.add(a, y0 + 8, b, y0 + 10, 1.0); c.add(a, y0 + 10, a + 2, y1 - 8, 0.6)
        c.add(a, y1 - 10, b, y1 - 8, -1.4); c.add(b - 2, y0 + 10, b, y1 - 10, -1.0)
        c.add(a + 4, y0 + 13, b - 4, y0 + 14, -0.8); c.add(a + 4, y1 - 14, b - 4, y1 - 13, 0.5)


# ----------------------------------------------------------------------------------------------- THE ROOM
PACK_CX = [547, 681, 815, 949, 1083]
PACK_Y, PACK_W, PACK_H = 222, 70, 98
NAT_X0, NAT_Y0, NAT_W, NAT_H, NAT_DX, NAT_DY = 1404, 100, 44, 62, 52, 68
COUNTER = (2356, 2868, 362)        # x0, x1, top back edge y
KEEPER = (2544, 300, 76, 70)       # x, y, w, h  (his hands on the zinc at the bottom rows)


def room_shell(c):
    W = c.W
    # ceiling: boards seen from below, oblique beams, a cornice with dentils
    ys = [0, 10, 19, 27, 34, 40, 45, 49]
    for i in range(len(ys) - 1):
        y0, y1 = ys[i], ys[i + 1]
        c.rect(0, y0, W, y1, 'wood', grain(W, y1 - y0, 10 + i, True, 3.3, 0.8) - 0.3 + 0.2 * (i % 2))
        c.add(0, y1 - 1, W, y1, -1.6)
    for bx in range(120, W + 80, 290):
        c.poly([(bx, 49), (bx + 14, 49), (bx + 14 - 26, 0), (bx - 26, 0)], 'wdk', 0.0)
        c.poly([(bx + 14, 49), (bx + 17, 49), (bx + 17 - 26, 0), (bx + 14 - 26, 0)], 'wdk', -1.5)
    c.rect(0, 49, W, 51, 'wdk', -1)
    c.rect(0, 51, W, 54, 'oak', 0.6); c.add(0, 51, W, 52, 0.8)
    for x in range(0, W, 6):
        c.rect(x, 54, x + 4, 57, 'oak', 0.1); c.add(x, 54, x + 4, 55, 0.6); c.rect(x + 4, 54, x + 6, 57, 'wdk', -1.5)
    c.rect(0, 57, W, 59, 'wmd', 0.0); c.rect(0, 59, W, 60, 'ink', 0.0)
    # wallpaper: ochre stripes with a small damask diamond, aged
    h = 296 - 60
    yy, xx = np.mgrid[0:h, 0:W]
    sx, sy = xx % 18, (yy + 60) % 22
    shv = np.zeros((h, W), np.float32)
    shv[sx < 2] -= 0.75
    shv[sx == 2] += 0.3
    dmd = (np.abs(sx - 10) + np.abs(sy - 11)) == 3
    shv[dmd] += 0.6
    shv[(sx == 10) & (sy == 11)] += 0.7
    shv[(sx == 10) & ((sy == 1) | (sy == 21))] += 0.5
    shv += (vnoise(W, h, 37, 3) - 0.5) * 0.55
    c.rect(0, 60, W, 296, 'wall', shv)
    # dado rail, wainscot, skirting
    c.rect(0, 294, W, 296, 'wdk', -1.2)
    c.rect(0, 296, W, 297, 'oak', 1.5); c.rect(0, 297, W, 300, 'oak', 0.3); c.rect(0, 300, W, 302, 'wmd', -0.8); c.rect(0, 302, W, 304, 'wood', -2.0)
    wainscot(c, 0, W, 304, 388, 5)
    c.rect(0, 388, W, 400, 'wdk', grain(W, 12, 6, True, 3, 0.7)); c.add(0, 388, W, 389, 1.0); c.add(0, 389, W, 390, 0.4); c.rect(0, 399, W, 400, 'ink', 0)


def floor(c, x0=0, x1=None, y0=WALL_BASE):
    x1 = c.W if x1 is None else x1
    ys = [y0]; hh = 7.0
    while ys[-1] < c.H:
        ys.append(int(round(ys[-1] + hh))); hh *= 1.14
    Y = np.arange(y0, c.H)
    X = np.arange(x0, x1)
    rowi = np.searchsorted(np.array(ys), Y, side='right') - 1
    TWD = 28.0
    xs = X[None, :] + (Y[:, None] - y0) * OBL
    col = np.floor(xs / TWD).astype(np.int64)
    chk = (col + rowi[:, None]) % 2
    rng = np.random.default_rng(11)
    jit = rng.uniform(-0.35, 0.35, size=4096).astype(np.float32)
    shv = jit[(col * 31 + rowi[:, None] * 17) % 4096]
    fx = xs - np.floor(xs / TWD) * TWD
    rowstart = np.isin(Y, ys)[:, None]
    grout = (fx < 1.0) | rowstart
    hi = np.isin(Y, [v + 1 for v in ys])[:, None] & ~grout
    shv = shv + np.where(hi, 0.6, 0.0) + np.where((fx >= 1.0) & (fx < 2.0) & ~rowstart, 0.35, 0.0)
    wear = (vnoise(len(X), len(Y), 19, 9) - 0.5) * 0.6
    shv = (shv + wear).astype(np.float32)
    mats = np.where(grout, M('grout'), np.where(chk == 1, M('tile'), M('terra')))
    c.m[y0:, x0:x1] = mats
    c.sh[y0:, x0:x1] = np.where(grout, -0.6, shv)
    c.em[y0:, x0:x1] = False


def window(c, x0, y0, x1, y1, vbars, hbars, frame=7, sill=True, seed=0):
    """an interior window: oak frame, left and top reveals (oblique), glass cut out later"""
    holes = []
    # reveal: the left inner side and the underside of the head show (deeper = right/up)
    c.rect(x0 - 3, y0 - 3, x1 + 3, y1 + 3, 'oak', grain(x1 - x0 + 6, y1 - y0 + 6, seed, False, 4, 0.7))
    c.add(x0 - 3, y0 - 3, x1 + 3, y0 - 2, 1.0); c.add(x0 - 3, y0 - 2, x0 - 2, y1 + 3, 0.7); c.add(x1 + 2, y0 - 2, x1 + 3, y1 + 3, -1.2)
    gx0, gy0, gx1, gy1 = x0 + frame, y0 + frame, x1 - frame, y1 - frame
    c.rect(gx0 - 1, gy0 - 1, gx1 + 1, gy1 + 1, 'wdk', -1.5)
    holes.append((gx0, gy0, gx1, gy1))
    return holes, (gx0, gy0, gx1, gy1)


def cut_glass(c, holes, vbars, hbars, gx0, gy0, gx1, gy1, barw=4, seed=0):
    for (a, b, cc, d) in holes:
        c.erase(a, b, cc, d)
    for vx in vbars:
        c.rect(vx - barw // 2, gy0, vx + barw - barw // 2, gy1, 'wood', -0.3)
        c.add(vx - barw // 2, gy0, vx - barw // 2 + 1, gy1, 0.9); c.add(vx + barw - barw // 2 - 1, gy0, vx + barw - barw // 2, gy1, -1.2)
    for hy in hbars:
        c.rect(gx0, hy - barw // 2, gx1, hy + barw - barw // 2, 'wood', -0.3)
        c.add(gx0, hy - barw // 2, gx1, hy - barw // 2 + 1, 0.9); c.add(gx0, hy + barw - barw // 2 - 1, gx1, hy + barw - barw // 2, -1.3)
    # the left reveal of each pane: a thin dark putty line, and glints on the glass (translucent)
    rng = np.random.default_rng(seed)
    for k in range(int((gx1 - gx0) / 40) + 1):
        sx = gx0 + 6 + k * 40 + int(rng.integers(0, 14))
        for t in range(0, min(70, gy1 - gy0 - 4)):
            xx, yy = sx + t // 2, gy0 + 4 + t
            if gx0 < xx < gx1 - 1 and c.m[yy, xx] < 0:
                c.px(xx, yy, 'white', 1.5, em=True, al=46)
                if t % 3 and c.m[yy, xx + 1] < 0:
                    c.px(xx + 1, yy, 'white', 1.5, em=True, al=28)


def pack_cabinet(c, rng):
    X0, X1, top = 470, 1160, 64
    gw = X1 - X0
    # carcass + crown
    c.rect(X0, top + 6, X1, 400, 'wood', grain(gw, 400 - top - 6, 21, False, 4.2, 0.7))
    c.rect(X0 - 6, top, X1 + 6, top + 6, 'wdk', grain(gw + 12, 6, 22, True, 3, 0.6)); c.add(X0 - 6, top, X1 + 6, top + 1, 1.2); c.add(X0 - 6, top + 5, X1 + 6, top + 6, -1.0)
    c.rect(X0 - 3, top + 6, X1 + 3, top + 9, 'oak', 0.5); c.add(X0 - 3, top + 8, X1 + 3, top + 9, -1.2)
    # the frieze sign
    c.rect(X0 + 4, top + 10, X1 - 4, top + 30, 'burg', grain(gw - 8, 20, 23, True, 5, 0.3))
    c.rect(X0 + 6, top + 12, X1 - 6, top + 13, 'gold', 0.2); c.rect(X0 + 6, top + 27, X1 - 6, top + 28, 'gold', -0.3)
    c.add(X0 + 4, top + 10, X1 - 4, top + 11, 0.8); c.add(X0 + 4, top + 29, X1 - 4, top + 30, -1.2)
    lab = 'PAQUETS  .  IMAGES  .  ALBUMS  .  POCHETTES'
    c.text((X0 + X1) // 2, top + 16, lab, 'gold', F5, sh=0.4, center=True, shadow=('ink', -1.0))
    # two upper shelves full of stuff
    sh1, sh2 = top + 80, top + 134           # shelf board front tops (144, 198)
    inner0, inner1 = X0 + 8, X1 - 8
    c.rect(inner0, top + 30, inner1, sh2 + 4, 'wdk', grain(inner1 - inner0, sh2 + 4 - top - 30, 24, True, 3.5, 0.5) - 0.8)
    c.lrect(inner0, top + 30, inner1, top + 40, -0.6, soft=6)
    c.rect(inner0, top + 30, inner0 + 5, sh2 + 4, 'wood', -1.6)      # left inner side (oblique)
    fill_shelf(c, rng, inner0 + 6, inner1 - 2, sh1, 46, 'upper1')
    board(c, inner0, inner1, sh1, 'oak', seed=31)
    fill_shelf(c, rng, inner0 + 6, inner1 - 2, sh2, 46, 'upper2')
    board(c, inner0 - 2, inner1 + 2, sh2, 'oak', seed=32, rail=True)
    # alcoves
    pil = 12
    alc_top, alc_bot = sh2 + 6, PACK_Y + PACK_H + 4     # 204 .. 324
    backs = ['baize', 'bluegrey', 'ochre', 'velr', 'velb']
    for k, cx in enumerate(PACK_CX):
        a0, a1 = cx - 61, cx + 61
        bh = alc_bot - alc_top
        yy, xx = np.mgrid[0:bh, 0:a1 - a0].astype(np.float32)
        if k == 0:
            shv = (np.sin(xx * 1.7) > 0.7) * -0.4 + (vnoise(a1 - a0, bh, 9, 40) - 0.5) * 0.5
        elif k == 1:
            shv = np.where(xx % 6 == 0, 0.6, 0.0) + (vnoise(a1 - a0, bh, 13, 41) - 0.5) * 0.3
        elif k == 2:
            ang = np.arctan2(yy - bh * 0.45, xx - (a1 - a0) / 2)
            shv = np.where(np.sin(ang * 14) > 0, 0.55, -0.35)
        elif k == 3:
            shv = 0.8 * np.sin(xx / 3.1) * (0.6 + 0.4 * np.sin(yy / 17.0)) - 0.2
        else:
            shv = (vnoise(a1 - a0, bh, 7, 43) - 0.5) * 0.4 - 0.1
        c.rect(a0, alc_top, a1, alc_bot, backs[k], shv.astype(np.float32))
        if k == 4:
            for _ in range(26):
                sx, sy = int(rng.integers(a0 + 4, a1 - 4)), int(rng.integers(alc_top + 4, alc_bot - 6))
                c.px(sx, sy, 'gold', 1.0); c.px(sx + 1, sy, 'gold', 0.2); c.px(sx - 1, sy, 'gold', 0.2); c.px(sx, sy - 1, 'gold', 0.2); c.px(sx, sy + 1, 'gold', 0.2)
        # oblique: left inner side and the underside of the top
        c.poly([(a0, alc_top), (a0 + 7, alc_top + 4), (a0 + 7, alc_bot - 3), (a0, alc_bot)], 'wood', -1.0)
        c.add(a0, alc_top, a0 + 1, alc_bot, -1.0)
        c.rect(a0, alc_top, a1, alc_top + 4, 'wood', -2.2)
        # the floor of the alcove (below the eye line: its top shows)
        c.rect(a0, alc_bot - 3, a1, alc_bot, 'oak', 0.6)
        # the pack's shadow on the backdrop, and the little easel peeking out
        x = cx - PACK_W // 2
        c.add(x + 5, PACK_Y + 5, x + PACK_W + 5, PACK_Y + PACK_H + 1, -1.6)
        c.add(x + 3, PACK_Y + 3, x + PACK_W + 3, PACK_Y + PACK_H, -0.8)
        c.rect(cx - 2, PACK_Y + PACK_H - 2, cx + 3, alc_bot - 3, 'wdk', 0.0)
        # picture lamp: brass hood on an arm
        c.rect(cx - 1, alc_top + 2, cx + 1, alc_top + 9, 'brass', -0.6)
        c.poly([(cx - 13, alc_top + 9), (cx + 14, alc_top + 9), (cx + 12, alc_top + 13), (cx - 11, alc_top + 13)], 'brass', 0.4)
        c.add(cx - 13, alc_top + 9, cx + 14, alc_top + 10, 1.2)
        c.rect(cx - 10, alc_top + 13, cx + 11, alc_top + 14, 'lamp', 1.6, em=True)
        # stars on the alcove's top: one to five
        n = k + 1
        sx0 = cx - (n * 7 - 2) // 2
        for i in range(n):
            st = sx0 + i * 7
            c.px(st + 2, alc_top + 15, 'gold', 1.0); c.rect(st, alc_top + 16, st + 5, alc_top + 17, 'gold', 0.8); c.rect(st + 1, alc_top + 17, st + 4, alc_top + 18, 'gold', 0.4); c.px(st, alc_top + 18, 'gold', 0); c.px(st + 4, alc_top + 18, 'gold', 0)
        # a few loose sticker packets leaning in the corners
        for side in (-1, 1):
            bx = cx + side * 48 - (6 if side > 0 else 0)
            col = ['red', 'blue', 'yellow', 'green', 'orange', 'white'][int(rng.integers(6))]
            for j in range(3):
                c.rect(bx + j * 2 * side, alc_bot - 3 - 14 + j, bx + 8 + j * 2 * side, alc_bot - 3, col, -0.3 + j * 0.3)
                c.add(bx + j * 2 * side, alc_bot - 17 + j, bx + 8 + j * 2 * side, alc_bot - 16 + j, 1.0)
            c.rect(bx + 2, alc_bot - 12, bx + 6, alc_bot - 10, 'white', 0.5)
        # light in the alcove
        c.light(cx + 2, PACK_Y + 30, 62, 90, 1.7, 1.3)
    # pilasters with fluting and capitals
    for k in range(6):
        px0 = (PACK_CX[0] - 61 - pil) + k * 134
        c.rect(px0, alc_top - 4, px0 + pil, 400, 'oak', grain(pil, 400 - alc_top + 4, 50 + k, False, 3.5, 0.6))
        for f in (3, 6, 9):
            c.add(px0 + f, alc_top + 8, px0 + f + 1, 345, -1.0)
        c.add(px0, alc_top - 4, px0 + 1, 400, 0.9); c.add(px0 + pil - 1, alc_top - 4, px0 + pil, 400, -1.2)
        c.rect(px0 - 2, alc_top - 2, px0 + pil + 2, alc_top + 3, 'oak', 0.6); c.add(px0 - 2, alc_top + 2, px0 + pil + 2, alc_top + 3, -1.2)
        c.rect(px0 + 3, alc_top + 4, px0 + pil - 3, alc_top + 6, 'brass', 0.5)
    # the shelf lip under the packs (the game pins the price tag at pack bottom + 10)
    lip0 = alc_bot
    c.rect(X0, lip0, X1, lip0 + 26, 'oak', grain(gw, 26, 60, True, 3.4, 0.8))
    c.rect(X0 + 2, lip0 - 3, X1 + 2, lip0, 'oak', 1.0)     # its top (below eye line)
    c.add(X0, lip0, X1, lip0 + 1, 1.2); c.add(X0, lip0 + 25, X1, lip0 + 26, -1.5)
    c.rect(X0, lip0 + 3, X1, lip0 + 4, 'brass', 0.8); c.rect(X0, lip0 + 22, X1, lip0 + 23, 'brass', 0.2)
    for cx in PACK_CX:   # brass tag holders either side of where the tag goes
        for sx in (cx - 30, cx + 29):
            c.rect(sx, lip0 + 8, sx + 2, lip0 + 21, 'brass', 0.4); c.add(sx + 1, lip0 + 8, sx + 2, lip0 + 21, -1.0)
    # lower cabinet: drawers and doors
    ly0 = lip0 + 26
    for k, cx in enumerate(PACK_CX):
        a0, a1 = cx - 61, cx + 61
        bevel(c, a0 + 2, ly0 + 2, a1 - 2, ly0 + 22, 'wmd', 0.0, grain_arr=grain(a1 - a0 - 4, 20, 70 + k, True, 3.6, 0.6))
        c.rect(cx - 9, ly0 + 9, cx + 10, ly0 + 15, 'paper', 0.1); c.add(cx - 9, ly0 + 9, cx + 10, ly0 + 10, 0.7)
        c.rect(cx - 6, ly0 + 11, cx + 7, ly0 + 12, 'ink', -0.3)
        for hx_ in (a0 + 14, a1 - 20):
            c.rect(hx_, ly0 + 10, hx_ + 6, ly0 + 13, 'brass', 0.5); c.add(hx_, ly0 + 12, hx_ + 6, ly0 + 13, -1.0)
        bevel(c, a0 + 2, ly0 + 24, a1 - 2, 396, 'wood', 0.0, grain_arr=grain(a1 - a0 - 4, 396 - ly0 - 24, 80 + k, False, 3.6, 0.6))
        c.add(a0 + 6, ly0 + 28, a1 - 6, ly0 + 29, -1.0); c.add(a0 + 6, 391, a1 - 6, 392, 0.6)
    c.rect(X0, 396, X1, 400, 'wdk', -0.5)
    # light from the shop's pendants onto the cabinet is added with the global light
    return dict(x0=X0, x1=X1)


def fill_shelf(c, rng, x0, x1, ybot, hmax, kind):
    x = x0
    cols_b = ['red', 'blue', 'green', 'burg', 'navy', 'ochre', 'bottle', 'cream', 'slate']
    seq = {
        'upper1': ['binders', 'jar', 'books', 'ball', 'albums', 'trophy', 'boxes', 'books', 'jar', 'pennant', 'binders', 'books', 'trophy', 'jar', 'boxes', 'books', 'ball', 'binders'],
        'upper2': ['albums', 'books', 'boxes', 'jar', 'binders', 'books', 'trophy', 'albums', 'jar', 'books', 'boxes', 'binders', 'ball', 'albums', 'books', 'jar', 'binders', 'books'],
    }.get(kind, ['books'])
    i = 0
    while x < x1 - 10:
        what = seq[i % len(seq)]; i += 1
        if what == 'books':
            x = books(c, rng, x, min(x1, x + int(rng.integers(22, 44))), ybot, hmax - 22, hmax - 8, cols_b) + 2
        elif what == 'binders':
            x = books(c, rng, x, min(x1, x + int(rng.integers(26, 40))), ybot, hmax - 14, hmax - 6, ['navy', 'red', 'green', 'blue', 'burg'], binders=True) + 2
        elif what == 'jar':
            w = int(rng.integers(11, 15))
            if x + w > x1: break
            jar(c, rng, x, ybot, w, int(rng.integers(20, 27)), ['red', 'yellow', 'pink', 'white', 'green', 'orange'], lid=['red', 'brass', 'blue'][int(rng.integers(3))])
            x += w + 3
        elif what == 'ball':
            if x + 14 > x1: break
            c.rect(x + 1, ybot - 3, x + 13, ybot, 'brass', 0.0); c.add(x + 1, ybot - 3, x + 13, ybot - 2, 1.0)
            ball(c, x + 7, ybot - 9, 6)
            # a glass dome over it
            c.line(x, ybot - 3, x, ybot - 14, 'glass', 1.0, em=False, al=255)
            c.line(x + 14, ybot - 3, x + 14, ybot - 14, 'glass', -0.5)
            c.poly([(x, ybot - 14), (x + 3, ybot - 18), (x + 11, ybot - 18), (x + 14, ybot - 14), (x + 13, ybot - 14), (x + 10, ybot - 17), (x + 4, ybot - 17), (x + 1, ybot - 14)], 'glass', 0.8)
            c.px(x + 3, ybot - 15, 'white', 1.6, em=True)
            x += 18
        elif what == 'albums':
            # sticker albums standing face-out, slightly overlapping
            for j in range(int(rng.integers(2, 4))):
                w, h = 20, int(rng.integers(hmax - 14, hmax - 6))
                if x + w > x1: break
                col = ['blue', 'red', 'green', 'navy', 'yellow'][int(rng.integers(5))]
                y = ybot - h
                c.rect(x, y, x + w, ybot, col, 0.1)
                c.rect(x + 2, y + 3, x + w - 2, y + 9, 'white', 0.4)
                c.text(x + 3, y + 4, '98', col, F3, sh=-0.8)
                c.rect(x + 11, y + 4, x + 17, y + 8, 'red', 0.2); c.rect(x + 13, y + 4, x + 15, y + 8, 'white', 0.6)
                ball(c, x + w / 2, y + 17, 4)
                c.rect(x + 2, ybot - 6, x + w - 2, ybot - 5, 'gold', 0.4)
                c.add(x, y, x + 1, ybot, 0.8); c.add(x + w - 1, y, x + w, ybot, -1.3); c.add(x, y, x + w, y + 1, 1.0)
                x += w - 3
            x += 6
        elif what == 'trophy':
            if x + 16 > x1: break
            trophy(c, x, ybot, int(rng.integers(20, 27)))
            x += 18
        elif what == 'boxes':
            w = int(rng.integers(22, 30))
            if x + w > x1: break
            y = ybot
            for j in range(int(rng.integers(2, 4))):
                h = int(rng.integers(7, 10))
                col = ['red', 'yellow', 'blue', 'green', 'orange'][int(rng.integers(5))]
                off = int(rng.integers(-2, 3))
                c.rect(x + off, y - h, x + w + off, y, col, -0.1)
                c.add(x + off, y - h, x + w + off, y - h + 1, 1.0); c.add(x + w + off - 1, y - h, x + w + off, y, -1.2); c.add(x + off, y - 1, x + w + off, y, -1.0)
                c.rect(x + off + 3, y - h + 2, x + off + 9, y - 2, 'white', 0.3)
                c.text(x + off + 11, y - h + 2, 'X50', 'white', F3, sh=0.2) if h >= 8 and w >= 26 else None
                y -= h
            x += w + 4
        elif what == 'pennant':
            # a little club pennant hung from the shelf above
            c.rect(x + 5, ybot - hmax + 2, x + 6, ybot - hmax + 6, 'ink', 0)
            c.poly([(x, ybot - hmax + 6), (x + 12, ybot - hmax + 6), (x + 6, ybot - hmax + 30)], ['blue', 'red', 'green'][int(rng.integers(3))], 0.2)
            c.rect(x, ybot - hmax + 6, x + 12, ybot - hmax + 8, 'gold', 0.4)
            c.ell(x + 6, ybot - hmax + 14, 2, 2, 'white', 0.5)
            x += 15


def nations_wall(c, rng):
    X0, X1, top = 1386, 1830, 64
    W_ = X1 - X0
    c.rect(X0, top + 6, X1, 400, 'wood', grain(W_, 400 - top - 6, 90, False, 4, 0.7))
    c.rect(X0 - 6, top, X1 + 6, top + 6, 'wdk', grain(W_ + 12, 6, 91, True, 3, 0.6)); c.add(X0 - 6, top, X1 + 6, top + 1, 1.2); c.add(X0 - 6, top + 5, X1 + 6, top + 6, -1.0)
    # header: navy board, tricolour ends, gold letters
    c.rect(X0 + 4, top + 8, X1 - 4, top + 30, 'navy', grain(W_ - 8, 22, 92, True, 5, 0.3))
    for i, col in enumerate(['blue', 'white', 'red']):
        c.rect(X0 + 8 + i * 6, top + 11, X0 + 14 + i * 6, top + 27, col, 0.2)
        c.rect(X1 - 26 + i * 6, top + 11, X1 - 20 + i * 6, top + 27, col, 0.2)
    c.text((X0 + X1) // 2, top + 13, 'LES 32 NATIONS', 'gold', F5, sc=2, gap=1, sh=0.3, center=True, shadow=('ink', -1.2))
    c.add(X0 + 4, top + 8, X1 - 4, top + 9, 0.9); c.add(X0 + 4, top + 29, X1 - 4, top + 30, -1.2)
    # felt pegboard back
    bx0, by0, bx1, by1 = X0 + 8, top + 32, X1 - 8, 374
    yy, xx = np.mgrid[by0:by1, bx0:bx1]
    shv = np.where(((xx % 6) == 3) & ((yy % 6) == 3), -1.6, 0.0) + (vnoise(bx1 - bx0, by1 - by0, 11, 93) - 0.5) * 0.4
    c.rect(bx0, by0, bx1, by1, 'felt', shv.astype(np.float32))
    c.poly([(bx0, by0), (bx0 + 6, by0 + 3), (bx0 + 6, by1), (bx0, by1)], 'wood', -1.4)
    c.rect(bx0, by0, bx1, by0 + 3, 'wood', -2.2)
    # strip light under the header
    c.rect(X0 + 10, top + 31, X1 - 10, top + 34, 'brass', 0.5); c.add(X0 + 10, top + 33, X1 - 10, top + 34, -1.0)
    c.rect(X0 + 12, top + 34, X1 - 12, top + 35, 'lamp', 1.5, em=True)
    for j in range(4):
        y = NAT_Y0 + j * NAT_DY
        for i in range(8):
            x = NAT_X0 + i * NAT_DX
            # shadow of the pack on the felt, its hook
            c.add(x + 3, y + 3, x + NAT_W + 3, y + NAT_H + 3, -1.4)
            c.rect(x + NAT_W // 2 - 1, y - 5, x + NAT_W // 2 + 1, y + 1, 'brass', 0.6)
            c.px(x + NAT_W // 2, y - 5, 'brass', 1.4)
        # a thin shelf strip under each row with a brass edge
        sy = y + NAT_H + 1
        if j < 3:
            c.rect(bx0, sy, bx1, sy + 4, 'oak', grain(bx1 - bx0, 4, 94 + j, True, 3, 0.6))
            if sy >= HORIZON:
                c.add(bx0, sy, bx1, sy + 1, 1.0)
            else:
                c.add(bx0, sy + 3, bx1, sy + 4, -1.4); c.add(bx0, sy, bx1, sy + 1, 0.8)
            c.rect(bx0, sy + 1, bx1, sy + 2, 'brass', 0.3)
    # base cabinet
    c.rect(X0, 374, X1, 400, 'wmd', grain(W_, 26, 95, True, 3.3, 0.6))
    c.rect(X0 + 2, 371, X1 + 2, 374, 'oak', 1.0); c.add(X0, 374, X1, 375, 1.0)
    for i in range(4):
        a = X0 + 6 + i * (W_ - 12) // 4
        b = X0 + 6 + (i + 1) * (W_ - 12) // 4 - 4
        bevel(c, a, 378, b, 396, 'wmd', 0.2, grain_arr=grain(b - a, 18, 96 + i, True, 3.4, 0.6))
        m = (a + b) // 2
        c.rect(m - 4, 385, m + 5, 388, 'brass', 0.6); c.add(m - 4, 387, m + 5, 388, -1.0)
    c.light((X0 + X1) / 2, top + 40, (X1 - X0) * 0.62, 150, 1.5, 1.1)


def presse(c, rng):
    # pendulum clock (the pendulum and the window are an ambient loop)
    x0, y0 = 1846, 98
    c.poly([(x0 - 2, y0 + 10), (x0 + 19, y0), (x0 + 40, y0 + 10)], 'wdk', 0.2)
    c.add(x0 + 10, y0 + 3, x0 + 28, y0 + 5, 0.8)
    c.rect(x0, y0 + 10, x0 + 38, y0 + 114, 'wood', grain(38, 104, 120, False, 3.4, 0.7))
    c.add(x0, y0 + 10, x0 + 1, y0 + 114, 0.9); c.add(x0 + 37, y0 + 10, x0 + 38, y0 + 114, -1.3)
    c.lrect(x0 + 38, y0 + 12, x0 + 42, y0 + 118, -0.9, soft=2)
    c.ell(x0 + 19, y0 + 28, 14, 14, 'brass', 0.2); c.ell(x0 + 19, y0 + 28, 12, 12, 'cream', 0.6)
    for a in range(12):
        ang = a / 12 * 2 * math.pi
        c.px(x0 + 19 + round(10 * math.sin(ang)), y0 + 28 - round(10 * math.cos(ang)), 'ink', -1.0)
    c.line(x0 + 19, y0 + 28, x0 + 19 + 5, y0 + 28 + 4, 'ink', -1.0)       # hour: twenty to six
    c.line(x0 + 19, y0 + 28, x0 + 13, y0 + 21, 'ink', -1.0)
    c.px(x0 + 19, y0 + 28, 'brass', 1.0)
    c.rect(x0 + 6, y0 + 46, x0 + 32, y0 + 96, 'wdk', -1.0)      # pendulum window (ambient draws over)
    c.rect(x0 + 4, y0 + 100, x0 + 34, y0 + 104, 'oak', 0.4)
    c.poly([(x0 + 10, y0 + 114), (x0 + 28, y0 + 114), (x0 + 19, y0 + 124)], 'wdk', 0.0)
    # poster: ALLEZ LES BLEUS
    poster(c, rng, 1896, 102, 58, 84, 'allez')
    # magazine wall shelves
    mx0, mx1 = 1962, 2200
    for t, (ytop, ybot) in enumerate([(104, 140), (148, 184)]):
        c.rect(mx0 - 4, ytop - 6, mx1 + 4, ybot + 6, 'wdk', -0.6)
        c.add(mx0 - 4, ytop - 6, mx1 + 4, ytop - 5, 0.8)
        x = mx0
        titles = ['FOOT', 'BUTS!', 'STADE', 'CRACK', 'MAXI', 'BALLE', 'GOAL!', 'CLUB', 'MATCH', 'FOOT']
        bases = ['red', 'blue', 'yellow', 'green', 'white', 'navy', 'orange', 'burg', 'teal', 'blue']
        i = t * 3
        while x + 24 <= mx1:
            off = int(rng.integers(0, 3))
            magazine(c, rng, x, ytop + off, 22, ybot - ytop - 2, bases[i % len(bases)], titles[i % len(titles)], ['player', 'ball', 'pitch'][i % 3])
            x += 24; i += 1
        board(c, mx0 - 4, mx1 + 4, ybot, 'oak', seed=130 + t)
        c.rect(mx0 - 4, ybot - 5, mx1 + 4, ybot - 4, 'brass', 0.4)
    # the carotte-shaped PRESSE plate
    cxp, cyp = 2072, 206
    c.poly([(cxp - 30, cyp), (cxp, cyp - 11), (cxp + 30, cyp), (cxp, cyp + 11)], 'red', 0.2)
    c.poly([(cxp - 27, cyp), (cxp, cyp - 9), (cxp + 27, cyp), (cxp, cyp + 9)], 'red', -0.3)
    c.add(cxp - 30, cyp - 1, cxp + 30, cyp, 0.6)
    c.text(cxp, cyp - 2, 'PRESSE', 'white', F3, sh=0.6, center=True)
    c.rect(cxp - 1, cyp - 22, cxp + 1, cyp - 11, 'ink', -0.5)
    # the newspaper rack: three slanted tiers on a stand
    rx0, rx1 = 1944, 2200
    c.rect(rx0, 224, rx1, 400, 'wood', grain(rx1 - rx0, 176, 140, False, 4, 0.7))
    c.rect(rx0 - 3, 222, rx1 + 3, 226, 'oak', 0.6); c.add(rx0 - 3, 222, rx1 + 3, 223, 1.0)
    titles = ['LE BUT', 'SPORT SOIR', 'LE CRAMPON', 'MIDI BALLE', 'LE STADE', 'L ECHO', 'LA GAZETTE', 'PARIS SOIR', 'LE BUT', 'SUD BALLE', 'COUP FRANC', 'SPORT SOIR']
    k = 0
    for t, ty in enumerate([228, 284, 340]):
        c.rect(rx0 + 4, ty, rx1 - 4, ty + 52, 'wdk', -1.2)
        x = rx0 + 8
        while x + 40 <= rx1 - 6:
            newspaper(c, rng, x, ty + 3 + (k % 2), 39, 44, titles[k % len(titles)])
            x += 41; k += 1
        # the slanted rail holding them (its top shows below the eye line)
        c.rect(rx0 + 2, ty + 40, rx1 - 2, ty + 48, 'oak', grain(rx1 - rx0 - 4, 8, 150 + t, True, 3, 0.6))
        c.add(rx0 + 2, ty + 40, rx1 - 2, ty + 41, 1.1); c.add(rx0 + 2, ty + 47, rx1 - 2, ty + 48, -1.4)
        c.rect(rx0 + 2, ty + 42, rx1 - 2, ty + 43, 'brass', 0.5)
    for sx in (rx0, rx1 - 6):
        c.rect(sx, 222, sx + 6, 400, 'oak', grain(6, 178, 160, False, 3, 0.5)); c.add(sx, 222, sx + 1, 400, 0.9); c.add(sx + 5, 222, sx + 6, 400, -1.2)
    # scarves + sweet jars unit
    ux0, ux1 = 2210, 2346
    c.rect(ux0, 92, ux1, 400, 'wood', grain(ux1 - ux0, 308, 170, False, 4, 0.7))
    c.add(ux0, 92, ux0 + 1, 400, 0.9); c.add(ux1 - 1, 92, ux1, 400, -1.3)
    c.rect(ux0 - 3, 88, ux1 + 3, 93, 'wdk', 0.2); c.add(ux0 - 3, 88, ux1 + 3, 89, 1.1)
    c.rect(ux0 + 5, 96, ux1 - 5, 198, 'wdk', -1.4)
    c.rect(ux0 + 5, 100, ux1 - 5, 102, 'brass', 0.8); c.add(ux0 + 5, 101, ux1 - 5, 102, -0.8)
    sc_cols = [('blue', 'white', 'red'), ('red', 'white'), ('yellow', 'blue'), ('green', 'white', 'red'), ('orange', 'white'), ('navy', 'white'), ('blue', 'white', 'red'), ('red', 'yellow')]
    for i, cols in enumerate(sc_cols):
        scarf(c, ux0 + 10 + i * 16, 101, int(rng.integers(64, 88)), cols, w=8)
    board(c, ux0 + 3, ux1 - 3, 198, 'oak', seed=171)
    c.rect(ux0 + 5, 204, ux1 - 5, 302, 'wdk', -1.2)
    x = ux0 + 9
    for j in range(4):
        w = 28
        jar(c, rng, x, 250, w - 4, 40, [['red', 'white'], ['yellow', 'orange'], ['pink', 'white', 'green'], ['black', 'red']][j], lid=['brass', 'red', 'brass', 'blue'][j])
        x += w + 4
    board(c, ux0 + 3, ux1 - 3, 250, 'oak', seed=172)
    x = ux0 + 9
    for j in range(5):
        jar(c, rng, x, 300, 20, 36, [['orange', 'yellow'], ['green', 'white'], ['red', 'pink'], ['blue', 'white'], ['yellow', 'red']][j], lid=['red', 'brass', 'blue', 'red', 'brass'][j])
        x += 25
    board(c, ux0 + 3, ux1 - 3, 302, 'oak', seed=173)
    c.rect(ux0 + 6, 312, ux1 - 6, 396, 'wmd', grain(ux1 - ux0 - 12, 84, 174, False, 3.6, 0.6))
    c.add(ux0 + 6, 312, ux1 - 6, 313, 0.9); c.add(ux0 + 6, 395, ux1 - 6, 396, -1.2)
    c.rect(ux0 + 24, 320, ux1 - 24, 344, 'cream', 0.2)
    c.add(ux0 + 24, 343, ux1 - 24, 344, -1.0)
    c.text((ux0 + ux1) // 2, 323, 'BONBONS', 'red', F5, sh=0.0, center=True)
    c.text((ux0 + ux1) // 2, 334, 'A LA PIECE 10 C', 'ink', F3, sh=-0.5, center=True)
    c.rect((ux0 + ux1) // 2 - 1, 364, (ux0 + ux1) // 2 + 1, 376, 'brass', 0.4)


def poster(c, rng, x, y, w, h, kind):
    c.lrect(x + 2, y + 2, x + w + 3, y + h + 3, -0.9, soft=2)
    c.rect(x, y, x + w, y + h, 'paper', 0.3)
    ix0, iy0, ix1, iy1 = x + 3, y + 3, x + w - 3, y + h - 3
    if kind == 'allez':
        third = (ix1 - ix0) // 3
        for i, col in enumerate(['blue', 'white', 'red']):
            c.rect(ix0 + i * third, iy0, ix0 + (i + 1) * third if i < 2 else ix1, iy1 - 16, col, 0.0)
        # a footballer volleying, in navy silhouette
        cx, cy = (ix0 + ix1) // 2, iy0 + 30
        c.ell(cx - 2, cy - 14, 3.5, 3.5, 'navy', 0)
        c.poly([(cx - 6, cy - 10), (cx + 3, cy - 10), (cx + 4, cy + 4), (cx - 5, cy + 4)], 'navy', 0)
        c.poly([(cx - 5, cy + 3), (cx - 1, cy + 3), (cx - 9, cy + 18), (cx - 12, cy + 16)], 'navy', 0)
        c.poly([(cx, cy + 2), (cx + 4, cy + 4), (cx + 16, cy - 2), (cx + 15, cy - 5)], 'navy', 0)
        c.poly([(cx - 6, cy - 9), (cx - 4, cy - 6), (cx - 14, cy - 14), (cx - 15, cy - 12)], 'navy', 0)
        c.poly([(cx + 2, cy - 9), (cx + 4, cy - 7), (cx + 12, cy - 16), (cx + 10, cy - 17)], 'navy', 0)
        ball(c, cx + 19, cy - 8, 3.5)
        c.rect(ix0, iy1 - 16, ix1, iy1, 'navy', 0)
        c.text((ix0 + ix1) // 2, iy1 - 14, 'ALLEZ', 'white', F5, center=True, sh=0.6)
        c.text((ix0 + ix1) // 2, iy1 - 6, 'LES BLEUS!', 'gold', F3, center=True, sh=0.6)
    elif kind == 'album':
        c.rect(ix0, iy0, ix1, iy1, 'yellow', -0.2)
        c.text((ix0 + ix1) // 2, iy0 + 2, 'LE GRAND', 'red', F3, center=True)
        c.text((ix0 + ix1) // 2, iy0 + 8, 'ALBUM 98', 'red', F5, center=True, sh=-0.2)
        for j in range(3):
            for i in range(4):
                cx0 = ix0 + 3 + i * ((ix1 - ix0 - 6) // 4)
                cy0 = iy0 + 18 + j * 14
                c.rect(cx0, cy0, cx0 + 9, cy0 + 12, 'white', 0.3)
                c.rect(cx0 + 1, cy0 + 1, cx0 + 8, cy0 + 8, ['blue', 'green', 'red', 'orange'][(i + j) % 4], -0.2)
                c.ell(cx0 + 4.5, cy0 + 4, 1.6, 1.8, 'skin', 0.2)
        c.rect(ix0, iy1 - 12, ix1, iy1, 'blue', 0)
        c.text((ix0 + ix1) // 2, iy1 - 9, '600 IMAGES', 'white', F3, center=True, sh=0.5)
    elif kind == 'finale':
        c.rect(ix0, iy0, ix1, iy1, 'navy', 0.0)
        yy, xx = np.mgrid[iy0:iy1, ix0:ix1]
        ang = np.arctan2(yy - (iy0 + 30), xx - (ix0 + ix1) / 2)
        c.addm(ix0, iy0, (np.sin(ang * 10) > 0.3), 0.9)
        ball(c, (ix0 + ix1) / 2, iy0 + 30, 9)
        c.rect(ix0, iy1 - 22, ix1, iy1, 'red', -0.1)
        c.text((ix0 + ix1) // 2, iy1 - 20, 'FINALE', 'white', F5, center=True, sh=0.6)
        c.text((ix0 + ix1) // 2, iy1 - 10, '12 JUILLET', 'gold', F3, center=True, sh=0.4)
        c.text((ix0 + ix1) // 2, iy0 + 3, 'COUPE 98', 'gold', F3, center=True, sh=0.4)
    elif kind == 'photo':
        c.rect(ix0, iy0, ix1, iy1, 'sepia', -0.2)
        for r, n in ((0, 6), (1, 7)):
            for i in range(n):
                px_ = ix0 + 3 + i * ((ix1 - ix0 - 6) // n) + r * 2
                py_ = iy0 + 6 + r * 9
                c.ell(px_ + 2, py_ + 1, 1.5, 1.5, 'sepia', 1.0)
                c.rect(px_, py_ + 3, px_ + 4, py_ + 9, 'sepia', -1.0 if r else 0.7)
        c.rect(ix0, iy1 - 4, ix1, iy1, 'sepia', -1.4)
    # pins and a curl
    c.px(x + 2, y + 2, 'red', 1.0); c.px(x + w - 3, y + 2, 'red', 1.0)
    c.poly([(x + w - 6, y + h), (x + w, y + h - 6), (x + w, y + h)], 'wall', -1.0)
    c.poly([(x + w - 6, y + h - 1), (x + w - 1, y + h - 6), (x + w - 6, y + h - 6)], 'paper', -0.6)


def counter_area(c, rng):
    cx0, cx1, ctop = COUNTER
    # the back wall shelving and the shop's sign
    bx0, bx1 = 2374, 2792
    c.rect(bx0, 62, bx1, 362, 'wood', grain(bx1 - bx0, 300, 200, False, 4, 0.7))
    c.rect(bx0 - 6, 60, bx1 + 6, 66, 'wdk', 0.2); c.add(bx0 - 6, 60, bx1 + 6, 61, 1.2)
    # sign board
    c.rect(bx0 + 4, 68, bx1 - 4, 102, 'burg', grain(bx1 - bx0 - 8, 34, 201, True, 6, 0.3))
    c.rect(bx0 + 7, 71, bx1 - 7, 72, 'gold', 0.6); c.rect(bx0 + 7, 98, bx1 - 7, 99, 'gold', 0.0)
    c.add(bx0 + 4, 68, bx1 - 4, 69, 1.0); c.add(bx0 + 4, 101, bx1 - 4, 102, -1.4)
    mid = (bx0 + bx1) // 2
    c.text(mid, 75, 'LE COIN DES CARTES', 'gold', F5, sc=2, gap=1, sh=0.5, center=True, shadow=('ink', -1.0))
    c.text(mid, 92, 'CHEZ MARCEL  -  TABAC  .  PRESSE  .  CARTES  -  DEPUIS 1962', 'cream', F3, sh=0.2, center=True)
    for ex in (bx0 + 14, bx1 - 22):
        c.ell(ex + 4, 85, 5, 5, 'gold', 0.3); c.ell(ex + 4, 85, 3, 3, 'burg', -0.3); c.px(ex + 4, 85, 'gold', 1)
    # TV on a bracket at the left (screen is an ambient loop)
    tx, ty = 2384, 112
    c.rect(tx + 22, ty + 46, tx + 26, ty + 56, 'slate', -0.5); c.rect(tx + 8, ty + 54, tx + 42, ty + 58, 'slate', 0.0)
    c.rect(tx, ty, tx + 50, ty + 46, 'slate', 0.0); c.add(tx, ty, tx + 50, ty + 1, 1.0); c.add(tx + 49, ty, tx + 50, ty + 46, -1.2); c.add(tx, ty + 45, tx + 50, ty + 46, -1.2)
    c.rect(tx + 4, ty + 4, tx + 38, ty + 30, 'black', -1.0)
    c.rect(tx + 41, ty + 6, tx + 47, ty + 40, 'slate', -0.6)
    for k in range(3):
        c.ell(tx + 44, ty + 10 + k * 7, 1.8, 1.8, 'grey', 0.6)
    for k in range(4):
        c.rect(tx + 4, ty + 34 + k * 2, tx + 38, ty + 35 + k * 2, 'slate', -1.2)
    c.line(tx + 20, ty, tx + 8, ty - 14, 'grey', 0.8); c.line(tx + 26, ty, tx + 38, ty - 16, 'grey', 0.8)
    # shelves behind the counter
    sx0 = 2444
    c.rect(sx0, 106, bx1 - 4, 254, 'wdk', -1.2)
    rows = [(110, 152), (158, 204), (210, 254)]
    for r, (ya, yb) in enumerate(rows):
        x = sx0 + 4
        if r == 0:   # display boxes of sticker packets, lids up
            while x + 34 < bx1 - 8:
                col = ['red', 'blue', 'yellow', 'green', 'orange', 'navy'][int(rng.integers(6))]
                c.poly([(x, yb - 22), (x + 30, yb - 22), (x + 32, yb - 38), (x + 2, yb - 38)], col, 0.4)
                c.text(x + 6, yb - 34, 'X100', 'white', F3, sh=0.4)
                c.rect(x, yb - 22, x + 30, yb, col, -0.4)
                for i in range(6):
                    pc = ['red', 'white', 'yellow', 'blue', 'green'][(i + x) % 5]
                    c.rect(x + 2 + i * 5, yb - 20, x + 6 + i * 5, yb - 10, pc, 0.3)
                    c.add(x + 2 + i * 5, yb - 20, x + 6 + i * 5, yb - 19, 1.0)
                c.rect(x + 2, yb - 7, x + 28, yb - 5, 'white', 0.2)
                c.add(x + 29, yb - 22, x + 30, yb, -1.2)
                x += 36
        elif r == 1:
            x = books(c, rng, x, x + 60, yb, 30, 42, ['navy', 'red', 'green', 'blue', 'burg'], binders=True) + 4
            trophy(c, x, yb, 34); x += 22
            # framed team photo
            c.rect(x, yb - 34, x + 44, yb, 'wdk', 0.2); c.add(x, yb - 34, x + 44, yb - 33, 1.0)
            poster(c, rng, x + 3, yb - 31, 38, 28, 'photo'); x += 50
            fill_shelf(c, rng, x, bx1 - 8, yb, 44, 'upper2')
        else:
            fill_shelf(c, rng, x, bx1 - 8, yb, 42, 'upper1')
        board(c, sx0, bx1 - 4, yb, 'oak', seed=210 + r)
    # the panel behind Marcel: calm, warm, a sconce, a calendar, his photo
    c.rect(bx0, 260, bx1, 362, 'wmd', grain(bx1 - bx0, 102, 220, False, 5.0, 0.35) - 0.2)
    for pa, pb in ((bx0 + 6, 2530), (2530, 2634), (2634, bx1 - 6)):
        c.add(pa + 2, 266, pb - 2, 267, 0.9); c.add(pa + 2, 266, pa + 3, 360, 0.6); c.add(pb - 3, 266, pb - 2, 360, -1.0)
    # calendar
    cx_, cy_ = 2662, 270
    c.rect(cx_, cy_, cx_ + 32, cy_ + 42, 'paper', 0.4)
    c.rect(cx_, cy_, cx_ + 32, cy_ + 14, 'blue', 0.0)
    ball(c, cx_ + 8, cy_ + 7, 4); c.text(cx_ + 14, cy_ + 2, '98', 'white', F3, sh=0.6); c.text(cx_ + 14, cy_ + 8, 'JUIL', 'white', F3, sh=0.4)
    for j in range(5):
        for i in range(7):
            if j * 7 + i < 31:
                c.px(cx_ + 3 + i * 4, cy_ + 18 + j * 5, 'red' if (j * 7 + i) == 11 else 'ink', 0.0 if (j * 7 + i) != 11 else 1.0)
    c.ell(cx_ + 3 + 4 * 4 + 0.5, cy_ + 18 + 5 + 0.5, 2.5, 2.5, 'red', 0.4)
    c.px(cx_ + 3 + 4 * 4, cy_ + 18 + 5, 'paper', 0.3)
    c.px(cx_ + 16, cy_ - 1, 'ink', 0)
    c.lrect(cx_ + 32, cy_ + 2, cx_ + 34, cy_ + 44, -0.8)
    # the small photo of the 1958 team on a nail and a key board
    c.rect(2466, 274, 2506, 304, 'wdk', 0.2); c.add(2466, 274, 2506, 275, 1.0)
    poster(c, rng, 2469, 277, 34, 24, 'photo')
    c.rect(2470, 312, 2504, 318, 'oak', 0.4); c.add(2470, 317, 2504, 318, -1.0)
    for i in range(5):
        c.px(2474 + i * 7, 319, 'brass', 0.8); c.rect(2473 + i * 7, 320, 2476 + i * 7, 326, 'brass', 0.1 - 0.2 * i)
    # wall sconce behind him (left) that rims him with warm light
    c.rect(2524, 278, 2528, 290, 'brass', 0.4)
    c.rect(2522, 288, 2531, 294, 'brass', 0.2); c.add(2522, 288, 2531, 289, 1.0)
    c.poly([(2519, 268), (2534, 268), (2530, 279), (2523, 279)], 'cream', 1.2, em=True)
    c.rect(2519, 268, 2534, 269, 'lamp', 2.0, em=True)
    c.light(2527, 262, 46, 34, 1.3, 1.2)
    c.light(2582, 300, 120, 90, 1.5, 1.2)
    # the back door with a bead curtain
    dx0, dx1 = 2800, 2866
    c.rect(dx0 - 6, 196, dx1 + 6, 362, 'oak', grain(dx1 - dx0 + 12, 166, 230, False, 4, 0.6))
    c.add(dx0 - 6, 196, dx1 + 6, 197, 1.0)
    c.rect(dx0, 202, dx1, 362, 'black', -0.6)
    c.poly([(dx0, 202), (dx0 + 8, 206), (dx0 + 8, 362), (dx0, 362)], 'wdk', -1.0)
    beads = ['red', 'cream', 'blue', 'gold', 'cream']
    for i, bxx in enumerate(range(dx0 + 3, dx1 - 1, 4)):
        sway = int(round(2 * math.sin(i * 0.7)))
        for j, byy in enumerate(range(204, 360, 3)):
            col = beads[(j // 3 + i) % len(beads)]
            c.px(bxx + (sway if byy > 300 else 0), byy, col, 0.4 if j % 2 == 0 else -0.6)
    c.rect(dx0 + 14, 186, dx1 - 14, 194, 'paper', 0.3); c.text((dx0 + dx1) // 2, 188, 'PRIVE', 'ink', F3, sh=-0.5, center=True)
    # the counter: zinc top, wood front, a glass case of stickers, a brass foot rail
    c.rect(cx0 - 2, ctop, cx1 + 2, ctop + 10, 'zinc', 0.0)
    zz = np.zeros((10, cx1 - cx0 + 4), np.float32)
    zz[0, :] = -1.6; zz[1, :] = -0.6; zz[8, :] = 1.4; zz[9, :] = 0.2
    zz += (vnoise(cx1 - cx0 + 4, 10, 7, 240) - 0.5) * 0.7
    c.rect(cx0 - 2, ctop, cx1 + 2, ctop + 10, 'zinc', zz)
    c.lrect(cx0, ctop + 10, cx1, ctop + 16, -0.8, soft=3)
    fy0, fy1 = ctop + 10, 438
    c.rect(cx0, fy0, cx1, fy1, 'wmd', grain(cx1 - cx0, fy1 - fy0, 241, True, 3.8, 0.7))
    c.add(cx0, fy0, cx1, fy0 + 2, -1.4)
    # glass case
    gx0, gx1 = 2372, 2532
    c.rect(gx0, fy0 + 6, gx1, fy1 - 14, 'wdk', -0.6)
    c.rect(gx0 + 4, fy0 + 10, gx1 - 4, fy1 - 18, 'felt2', -0.5)
    for j in range(2):
        for i in range(12):
            x = gx0 + 8 + i * 12 + (j % 2) * 4
            y = fy0 + 13 + j * 22
            col = ['red', 'blue', 'yellow', 'green', 'orange', 'white', 'navy'][(i * 3 + j) % 7]
            c.rect(x, y, x + 9, y + 13, col, 0.2)
            c.add(x, y, x + 9, y + 1, 1.0); c.add(x + 8, y, x + 9, y + 13, -1.0)
            c.rect(x + 2, y + 3, x + 7, y + 8, 'white' if col != 'white' else 'red', 0.3)
    c.add(gx0 + 4, fy0 + 10, gx1 - 4, fy0 + 12, 1.0)
    for k in range(5):
        sx = gx0 + 10 + k * 34
        for t in range(0, 34):
            c.add(sx + t // 2, fy0 + 10 + t, sx + t // 2 + 1, fy0 + 11 + t, 1.2)
    c.rect(gx0, fy0 + 6, gx1, fy0 + 8, 'brass', 0.5)
    # raised panels on the rest
    for pa, pb in ((2540, 2690), (2698, 2858)):
        bevel(c, pa, fy0 + 8, pb, fy1 - 16, 'wmd', 0.2, grain_arr=grain(pb - pa, fy1 - 16 - fy0 - 8, 242 + pa, True, 3.8, 0.6))
        c.add(pa + 6, fy0 + 14, pb - 6, fy0 + 15, -0.9); c.add(pa + 6, fy1 - 22, pb - 6, fy1 - 21, 0.6)
    # the shop's monogram on the middle panel
    c.ell(2615, 402, 11, 11, 'gold', 0.2); c.ell(2615, 402, 9, 9, 'burg', -0.2)
    c.text(2615, 399, 'CM', 'gold', F3, sh=0.8, center=True)
    # foot rail and kick plate
    c.rect(cx0, fy1 - 10, cx1, fy1 - 7, 'brass', 0.6); c.add(cx0, fy1 - 10, cx1, fy1 - 9, 1.2); c.add(cx0, fy1 - 8, cx1, fy1 - 7, -1.0)
    for bxx in range(cx0 + 20, cx1, 90):
        c.rect(bxx, fy1 - 10, bxx + 3, fy1 - 2, 'brass', -0.2)
    c.rect(cx0, fy1, cx1, fy1 + 8, 'wdk', -0.4); c.add(cx0, fy1, cx1, fy1 + 1, 0.8)
    c.rect(cx0 + 4, fy1 + 8, cx1 + 3, fy1 + 10, 'ink', 0.0)
    # things on the counter (Marcel's hands rest between 2560 and 2604)
    zt = ctop + 6          # where things stand on the zinc
    # the till
    tx0 = 2690
    c.rect(tx0, zt - 30, tx0 + 64, zt, 'brass', grain(64, 30, 250, True, 4, 0.5))
    c.add(tx0, zt - 30, tx0 + 64, zt - 29, 1.2); c.add(tx0 + 63, zt - 30, tx0 + 64, zt, -1.4)
    for i in range(4):
        for j in range(3):
            c.ell(tx0 + 8 + i * 8, zt - 24 + j * 6, 2, 2, 'cream', 0.6 - j * 0.3)
            c.px(tx0 + 8 + i * 8, zt - 25 + j * 6, 'ink', -0.5)
    c.rect(tx0 + 2, zt - 8, tx0 + 62, zt - 2, 'brass', -0.6); c.add(tx0 + 2, zt - 8, tx0 + 62, zt - 7, 0.8)
    c.rect(tx0 + 28, zt - 6, tx0 + 36, zt - 4, 'brass', 1.0)
    c.poly([(tx0 + 4, zt - 30), (tx0 + 60, zt - 30), (tx0 + 54, zt - 50), (tx0 + 10, zt - 50)], 'brass', 0.2)
    c.rect(tx0 + 14, zt - 48, tx0 + 50, zt - 38, 'black', -0.8)
    c.text(tx0 + 16, zt - 46, '12.50', 'yellow', F3, sh=1.2, em=True)
    for i in range(5):
        c.add(tx0 + 12 + i * 9, zt - 36, tx0 + 16 + i * 9, zt - 32, 0.9)
    c.rect(tx0 + 64, zt - 22, tx0 + 70, zt - 18, 'brass', 0.2); c.ell(tx0 + 71, zt - 20, 2.5, 2.5, 'black', 0.2)
    # coffee cup and saucer (steam is an ambient loop)
    c.rect(2640, zt - 1, 2656, zt + 1, 'white', 0.2)
    c.rect(2643, zt - 8, 2653, zt - 1, 'white', 0.4); c.add(2652, zt - 8, 2653, zt - 1, -1.2); c.rect(2644, zt - 8, 2652, zt - 7, 'wdk', -1.0)
    c.rect(2653, zt - 6, 2656, zt - 3, 'white', -0.4); c.px(2654, zt - 5, 'wdk', -1)
    # service bell
    c.ell(2476, zt - 4, 7, 5, 'brass', 0.2); c.rect(2468, zt - 2, 2485, zt + 1, 'wdk', 0.0)
    c.add(2471, zt - 8, 2475, zt - 6, 1.6); c.rect(2476, zt - 11, 2477, zt - 8, 'brass', 1.0)
    # a folded newspaper and a coin dish
    c.poly([(2400, zt), (2446, zt), (2442, zt - 4), (2404, zt - 4)], 'paper', 0.6)
    c.text(2408, zt - 5, 'LE BUT', 'ink', F3, sh=-0.8) if False else None
    c.rect(2408, zt - 3, 2430, zt - 2, 'ink', -0.6)
    c.ell(2624, zt, 6, 2, 'zinc', 0.8); c.px(2622, zt - 1, 'gold', 1.0); c.px(2625, zt - 1, 'gold', 0.4); c.px(2627, zt, 'grey', 1.0)
    # lollipop stand
    lx = 2380
    c.rect(lx, zt - 3, lx + 14, zt, 'wdk', 0.2); c.rect(lx + 6, zt - 30, lx + 8, zt - 3, 'oak', 0.4)
    for i, (ox, oy, col) in enumerate([(-5, -30, 'red'), (5, -32, 'yellow'), (-4, -22, 'green'), (6, -22, 'pink'), (0, -38, 'orange')]):
        c.line(lx + 7, zt - 24, lx + 7 + ox, zt + oy + 4, 'white', 0.5)
        c.ell(lx + 7 + ox, zt + oy, 3, 3, col, 0.4); c.px(lx + 6 + ox, zt + oy - 1, 'white', 1.6)
    # glass jar of free sweets near the bell
    jar(c, rng, 2440, zt, 14, 22, ['red', 'yellow', 'white'], lid='brass')


def window_dressing(c, rng):
    # front window sill: a potted geranium, a football, a stack of albums from behind
    sy = 370
    c.rect(150, sy - 4, 474, sy, 'oak', 1.0)
    c.rect(150, sy, 474, sy + 10, 'oak', grain(324, 10, 300, True, 3, 0.6)); c.add(150, sy, 474, sy + 1, 1.1); c.add(150, sy + 9, 474, sy + 10, -1.4)
    geranium(c, rng, 176, sy - 2)
    ball(c, 236, sy - 9, 7)
    c.rect(226, sy - 3, 246, sy - 1, 'brass', 0.4)
    for j in range(5):
        c.rect(380 + (j % 2) * 2, sy - 6 - j * 6, 430 + (j % 2) * 2, sy - 2 - j * 6, ['blue', 'red', 'cream', 'blue', 'red'][j], -0.2)
        c.add(380 + (j % 2) * 2, sy - 6 - j * 6, 430 + (j % 2) * 2, sy - 5 - j * 6, 0.8)
    geranium(c, rng, 448, sy - 2)
    # a cardboard standee seen from behind (brown back and its easel)
    c.poly([(290, sy - 2), (296, sy - 64), (322, sy - 70), (330, sy - 2)], 'ochre', -0.6)
    c.line(300, sy - 2, 312, sy - 40, 'ochre', -1.2)
    c.rect(296, sy - 66, 324, sy - 64, 'ochre', 0.2)
    # neon chains (the sign itself is an ambient loop)
    for chx in (204, 270):
        for y in range(158, 168, 2):
            c.px(chx, y, 'grey', 0.6); c.px(chx, y + 1, 'grey', -0.6)


def geranium(c, rng, x, ybot):
    c.poly([(x - 7, ybot - 11), (x + 7, ybot - 11), (x + 5, ybot), (x - 5, ybot)], 'pot', 0.0)
    c.rect(x - 8, ybot - 13, x + 8, ybot - 10, 'pot', 0.6)
    c.add(x - 7, ybot - 11, x - 5, ybot, 0.8); c.add(x + 3, ybot - 11, x + 6, ybot, -1.0)
    for _ in range(36):
        lx_, ly_ = x + int(rng.integers(-11, 12)), ybot - 13 - int(rng.integers(0, 14))
        c.ell(lx_, ly_, 2.2, 1.6, 'leaf', float(rng.uniform(-0.8, 0.8)))
    for _ in range(7):
        fx_, fy_ = x + int(rng.integers(-8, 9)), ybot - 18 - int(rng.integers(0, 12))
        c.ell(fx_, fy_, 2.4, 2.2, 'red', 0.3); c.px(fx_ - 1, fy_ - 1, 'pink', 1.0)


def radiator(c, x0, x1, y0, y1):
    c.rect(x0, y0, x1, y1, 'cream', -0.8)
    for x in range(x0 + 1, x1 - 4, 6):
        c.rect(x, y0 + 2, x + 5, y1 - 2, 'cream', 0.0)
        c.add(x, y0 + 2, x + 1, y1 - 2, 0.8); c.add(x + 4, y0 + 2, x + 5, y1 - 2, -1.3)
        c.ell(x + 2.5, y0 + 3, 2.5, 2, 'cream', 0.5)
    c.rect(x0 - 2, y1 - 4, x0 + 3, y1 + 4, 'brass', 0.0)
    c.lrect(x0, y0 - 2, x1, y0, -0.5)


def build_room():
    c = Cv(SW, SH, amb=-1.45)
    rng = np.random.default_rng(1998)
    room_shell(c)
    floor(c)
    holes = []
    # ---- entrance: wall end, the door with its transom, the mat
    c.rect(0, 60, 14, 400, 'wdk', grain(14, 340, 400, False, 3, 0.6)); c.add(13, 60, 14, 400, -1.3); c.add(0, 60, 1, 400, 0.8)
    dX0, dX1 = 22, 134
    c.rect(dX0 - 4, 140, dX1 + 4, 400, 'oak', grain(dX1 - dX0 + 8, 260, 401, False, 4, 0.7))
    c.add(dX0 - 4, 140, dX1 + 4, 141, 1.2); c.add(dX0 - 4, 141, dX0 - 3, 400, 0.8); c.add(dX1 + 3, 141, dX1 + 4, 400, -1.3)
    c.rect(dX0 + 2, 146, dX1 - 2, 176, 'wdk', -1.3); holes.append((dX0 + 4, 148, dX1 - 4, 174))       # transom
    c.rect(dX0, 178, dX1, 400, 'wmd', grain(dX1 - dX0, 222, 402, False, 3.6, 0.7))                     # the leaf
    c.add(dX0, 178, dX1, 179, 1.0); c.add(dX0, 179, dX0 + 1, 400, 0.8); c.add(dX1 - 1, 179, dX1, 400, -1.2)
    c.rect(dX0 + 9, 187, dX1 - 9, 315, 'wdk', -1.4); holes.append((dX0 + 11, 189, dX1 - 11, 313))
    bevel(c, dX0 + 10, 326, dX1 - 10, 390, 'wmd', 0.3, grain_arr=grain(dX1 - dX0 - 20, 64, 403, False, 3.6, 0.6))
    c.add(dX0 + 16, 332, dX1 - 16, 333, -1.0); c.add(dX0 + 16, 383, dX1 - 16, 384, 0.7)
    c.rect(dX1 - 16, 290, dX1 - 11, 306, 'brass', 0.2); c.rect(dX1 - 22, 294, dX1 - 11, 297, 'brass', 0.8); c.add(dX1 - 22, 296, dX1 - 11, 297, -1.0)
    c.rect(dX1 - 15, 300, dX1 - 12, 304, 'ink', -0.5)
    # bell on its spring
    c.line(dX1 - 2, 168, dX1 + 6, 162, 'ink', -0.4)
    c.ell(dX1 + 7, 166, 4, 4, 'brass', 0.5); c.rect(dX1 + 3, 167, dX1 + 12, 170, 'brass', 0.0); c.px(dX1 + 6, 164, 'white', 1.6)
    # door mat (oblique)
    c.poly([(dX0 + 2, 404), (dX1 + 10, 404), (dX1 + 10 - OBL * 26, 430), (dX0 + 2 - OBL * 26, 430)], 'ochre', -0.4)
    for k in range(4):
        c.poly([(dX0 + 6, 408 + k * 5), (dX1 + 6, 408 + k * 5), (dX1 + 5, 410 + k * 5), (dX0 + 5, 410 + k * 5)], 'ochre', 0.4)
    # ---- the front window
    window(c, 150, 104, 474, 372, [], [], frame=8, seed=410)
    holes.append((158, 112, 466, 364))
    # ---- wall bits around: a poster and pennants between door and window? (the door frame and window are close)
    # ---- packs cabinet
    pack_cabinet(c, rng)
    # ---- second window with a radiator under it
    window(c, 1196, 106, 1346, 334, [], [], frame=7, seed=420)
    holes.append((1203, 113, 1339, 327))
    c.rect(1190, 334, 1352, 344, 'oak', grain(162, 10, 421, True, 3, 0.6)); c.rect(1192, 330, 1354, 334, 'oak', 1.0); c.add(1190, 334, 1352, 335, 1.1); c.add(1190, 343, 1352, 344, -1.4)
    geranium(c, rng, 1222, 332)
    geranium(c, rng, 1318, 332)
    radiator(c, 1210, 1334, 350, 394)
    # posters on the walls
    poster(c, rng, 1168, 110, 22, 60, 'allez') if False else None
    poster(c, rng, 1354, 108, 26, 40, 'album') if False else None
    nations_wall(c, rng)
    presse(c, rng)
    counter_area(c, rng)
    window_dressing(c, rng)
    # wall clock is the pendulum; a second small poster between the window and the nations
    poster(c, rng, 1352, 120, 30, 46, 'finale') if False else None
    # poster between door and window? the album ad high on the wall above the door
    poster(c, rng, 26, 70, 100, 64, 'album_wide') if False else None
    # ---- bunting along the top of the wall
    bunting(c, 14, 470, 64, sag=14, step=12)
    bunting(c, 1160, 1386, 64, sag=10, step=12)
    bunting(c, 1836, 2370, 64, sag=14, step=12)
    # ---- pendant lamps
    lamps = [300, 640, 1010, 1270, 1500, 1720, 2080, 2470, 2720]
    for lx in lamps:
        yb = 214 if lx in (2470, 2720) else (66 if lx in (1500, 1720) else 96)
        pendant(c, lx, yb, top=0)
        c.light(lx, yb + 6, 34, 22, 2.4, 1.0)
        c.light(lx, yb + 110, 170, 240, 1.55, 1.25)
        c.light(lx - 10, 446, 130, 40, 1.7, 1.1)
    # ---- the light: dark ceiling, AO at the wall base, windows, shadow under the counter
    c.lgrad(0, 0, SW, 60, -0.9, -0.5)
    c.lgrad(0, 60, SW, 120, -0.5, 0.0)
    c.lgrad(0, WALL_BASE, SW, WALL_BASE + 12, -1.0, 0.0)
    c.lrect(150, 104, 474, 372, 0.9, soft=70)
    c.lrect(1196, 106, 1346, 334, 0.8, soft=60)
    # a plaque over the door, so the wall there is not bare
    c.rect(34, 96, 122, 124, 'wdk', 0.2); c.add(34, 96, 122, 97, 1.0); c.add(34, 123, 122, 124, -1.2)
    c.rect(37, 99, 119, 121, 'cream', 0.3)
    c.text(78, 102, 'ENTREE', 'navy', F5, center=True, sh=-0.2)
    c.text(78, 112, 'LIBRE', 'red', F5, center=True, sh=-0.2)
    c.lrect(22, 140, 134, 400, 0.4, soft=30)
    # sunlight through the windows onto the floor (oblique patches with the bar shadows)
    for (a, b) in ((160, 464), (1205, 1338)):
        c.lpoly([(a, 401), (b, 401), (b - OBL * 70 - 30, 470), (a - OBL * 70 - 30, 470)], 1.15, soft=4)
    c.lpoly([(dX0 + 12, 401), (dX1 - 12, 401), (dX1 - 12 - OBL * 50 - 20, 450), (dX0 + 12 - OBL * 50 - 20, 450)], 0.8, soft=3)
    c.lrect(COUNTER[0] - 6, 448, COUNTER[1] + 2, 462, -1.0, soft=6)
    c.lrect(470, 400, 1160, 408, -0.8, soft=4)
    c.lrect(1386, 400, 1830, 408, -0.8, soft=4)
    # ---- cut the glass
    for h in holes:
        c.erase(*h)
    # the front window's bars: a transom and a centre mullion, small panes up top
    for (gx0, gy0, gx1, gy1, vb, hb) in ((158, 112, 466, 364, [312], [152]), (1203, 113, 1339, 327, [1271], [178, 250])):
        cut_glass(c, [], vb, hb, gx0, gy0, gx1, gy1, barw=5, seed=gx0)
    for vx in (235, 389):
        c.rect(vx - 1, 112, vx + 2, 152, 'wood', -0.3); c.add(vx - 1, 112, vx, 152, 0.8)
    cut_glass(c, [], [], [], dX0 + 11, 189, dX1 - 11, 313, seed=7)
    cut_glass(c, [], [78], [], dX0 + 4, 148, dX1 - 4, 174, barw=3, seed=8)
    # the OUVERT card hanging in the door glass
    c.line(60, 189, 66, 198, 'ink', 0); c.line(96, 189, 90, 198, 'ink', 0)
    c.rect(58, 198, 98, 214, 'cream', 0.4); c.add(58, 213, 98, 214, -1.0); c.add(58, 198, 98, 199, 1.0)
    c.text(78, 203, 'OUVERT', 'red', F3, sh=0.0, center=True)
    # the floor darkens toward the camera
    c.lgrad(0, 470, SW, SH, 0.0, -0.9)
    return c


# ----------------------------------------------------------------------------------------------- THE STREET (far)
def build_far(clock_x=300, gala_col='white'):
    """v0.18 store_tiles (far2.png): clock_x 345 keeps the street clock's pole off the BOULANGERIE sign, gala_col 'ink' reads on
    the yellow poster; the defaults make far.png"""
    W, H = 1920, 540
    c = Cv(W, H, amb=0.2)
    rng = np.random.default_rng(77)
    # sky: pale summer blue to warm haze
    yy = np.arange(0, 150)[:, None] * np.ones((1, W))
    c.rect(0, 0, W, 150, 'sky', (1.0 - yy / 150 * 0.8).astype(np.float32), em=True)
    c.rect(0, 120, W, 150, 'sky2', 0.8, em=True)
    for k in range(9):   # a few soft clouds
        cx, cy = int(rng.integers(0, W)), int(rng.integers(20, 90))
        for j in range(5):
            c.ell(cx + j * 9 - 18, cy + abs(j - 2) * 2, 12 - abs(j - 2) * 2, 5, 'white', 1.0, em=True)
    # facades across the street
    x = -20
    stones = ['stone', 'stone2', 'stone3', 'stone', 'stone3']
    shops = ['CAFE DU STADE', 'BOULANGERIE', 'PHARMACIE', 'FLEURS', 'BAR TABAC', 'CORDONNERIE', 'LIBRAIRIE', 'BOUCHERIE']
    bi = 0
    while x < W:
        bw = int(rng.integers(190, 250))
        facade(c, rng, x, bw, stones[bi % len(stones)], shops[bi % len(shops)], bi)
        x += bw; bi += 1
    # pavement across, the road, our pavement
    c.rect(0, 372, W, 386, 'stone', 0.2)
    c.rect(0, 386, W, 390, 'stone', -1.2)
    yy, xx = np.mgrid[390:440, 0:W]
    cob = np.where(((xx + (yy // 5) * 4) % 9 == 0) | (yy % 5 == 0), -0.8, 0.0) + (vnoise(W, 50, 9, 78) - 0.5) * 0.6
    c.rect(0, 390, W, 440, 'road', cob.astype(np.float32))
    for x0 in range(30, W, 120):
        c.rect(x0, 412, x0 + 46, 414, 'white', 0.5)
    c.rect(0, 440, W, 446, 'stone', 0.8); c.rect(0, 446, W, H, 'stone2', 0.3)
    # street furniture and people
    morris(c, 380, 386, gala_col)
    street_clock(c, clock_x, 386)
    for lx in (150, 640, 1110, 1580):
        lamppost(c, lx, 386)
    plane_tree(c, 860, 386)
    plane_tree(c, 1420, 386)
    car(c, 980, 404, 'red'); car(c, 1240, 404, 'cream'); car(c, 520, 404, 'blue')
    moped(c, 704, 384)
    people = [(60, 'baguette', 1), (250, 'flag', 0), (448, 'pram', 0), (720, 'ball', 1), (900, 'walk', 0), (1050, 'flag', 1), (1180, 'walk', 1), (1500, 'baguette', 0), (1700, 'walk', 0), (1820, 'flag', 1)]
    for px_, kind, near in people:
        person(c, rng, px_, 384 if not near else 440, kind, near)
    # bunting across the street, high
    bunting(c, 0, 460, 130, sag=30, step=12)
    bunting(c, 560, 1180, 126, sag=34, step=12)
    bunting(c, 1240, 1920, 128, sag=30, step=12)
    # evening: the sun is low, the upper floors are golden, our side of the street throws a long diagonal shadow
    # across the lower floors and the pavement
    c.lgrad(0, 150, W, 372, 0.25, -0.15)
    for x0 in range(-400, W + 400, 400):
        c.lpoly([(x0, 372), (x0 + 400, 372), (x0 + 400, 250 + (x0 // 400 % 3) * 14), (x0 + 200, 236 + (x0 // 400 % 2) * 20), (x0, 246)], -1.0, soft=3)
    c.lrect(0, 372, W, 446, -0.9)
    c.lrect(0, 0, W, 200, 0.35)
    return c


def facade(c, rng, x0, bw, stone, shop, bi):
    x1 = x0 + bw
    top = int(rng.integers(30, 70))
    # mansard roof: zinc grey-blue with dormers
    c.rect(x0, top - 26, x1, top, 'bluegrey', 0.6)
    for xx in range(x0, x1, 4):
        c.add(xx, top - 26, xx + 1, top, -0.5)
    for dx in range(x0 + 24, x1 - 30, 60):
        c.rect(dx, top - 22, dx + 18, top, 'stone3', 0.6); c.rect(dx + 4, top - 18, dx + 14, top - 2, 'slate', -0.4)
        c.poly([(dx - 2, top - 22), (dx + 9, top - 30), (dx + 20, top - 22)], 'bluegrey', 0.2)
    c.rect(x0, top - 30, x1, top - 26, 'slate', 0.0)
    for chx in (x0 + 12, x1 - 26):
        c.rect(chx, top - 42, chx + 12, top - 26, 'terra', 0.4); c.rect(chx - 1, top - 44, chx + 13, top - 41, 'stone', 0.4)
        for k in range(3):
            c.rect(chx + 1 + k * 4, top - 47, chx + 3 + k * 4, top - 44, 'terra', 0.0)
    shv = (vnoise(bw, 372 - top, 17, 80 + bi) - 0.5) * 0.5
    yyy = np.arange(372 - top)[:, None]
    shv = shv + np.where(yyy % 9 == 0, -0.5, 0.0)
    c.rect(x0, top, x1, 372, stone, shv.astype(np.float32))
    c.rect(x0, top, x0 + 2, 372, stone, -1.2)
    # cornice
    c.rect(x0, top, x1, top + 5, stone, 0.9); c.add(x0, top + 4, x1, top + 6, -1.6)
    # floors of windows
    ncol = max(3, bw // 52)
    step = bw / ncol
    for fl, (wy0, wy1) in enumerate([(top + 14, top + 58), (top + 76, top + 124), (top + 142, top + 190)]):
        if wy1 > 290:
            break
        for i in range(ncol):
            wx = int(x0 + step * i + step / 2 - 10)
            c.rect(wx - 2, wy0 - 3, wx + 22, wy0, stone, 1.0)          # lintel
            c.rect(wx, wy0, wx + 20, wy1, 'slate', -0.8)
            c.rect(wx + 9, wy0, wx + 11, wy1, 'stone3', 0.4)
            c.rect(wx, wy0 + (wy1 - wy0) // 2, wx + 20, wy0 + (wy1 - wy0) // 2 + 1, 'stone3', 0.2)
            c.add(wx, wy0, wx + 20, wy0 + 4, 1.0)                     # sky reflection
            sh_col = 'shutter' if bi % 2 == 0 else 'shutter2'
            if (i + fl + bi) % 3 != 0:
                for sx in (wx - 9, wx + 21):
                    c.rect(sx, wy0, sx + 8, wy1, sh_col, 0.2)
                    for yy in range(wy0 + 2, wy1, 3):
                        c.add(sx + 1, yy, sx + 7, yy + 1, -0.9)
            else:
                c.rect(wx, wy0, wx + 20, wy1, sh_col, 0.0)
                for yy in range(wy0 + 2, wy1, 3):
                    c.add(wx + 1, yy, wx + 19, yy + 1, -0.9)
            # wrought-iron balcony rail with geraniums / a flag
            by = wy1 - 10
            c.rect(wx - 4, by, wx + 24, by + 1, 'ink', 0.0); c.rect(wx - 4, wy1, wx + 24, wy1 + 2, stone, 0.4)
            for k in range(wx - 4, wx + 24, 3):
                c.rect(k, by, k + 1, wy1, 'ink', 0.0)
            if (i * 7 + fl * 3 + bi) % 5 == 1:
                for k in range(3):
                    c.rect(wx - 2 + k * 6, by + 1, wx + 4 + k * 6, by + 12, ['blue', 'white', 'red'][k], 0.3)
            elif (i + fl) % 2 == 0:
                for k in range(8):
                    c.ell(wx - 2 + k * 3 + 1, by - 1, 1.6, 1.6, 'leaf', 0.2)
                    if k % 2:
                        c.px(wx - 2 + k * 3 + 1, by - 2, 'red', 0.6)
            c.lrect(wx - 4, wy1 + 2, wx + 24, wy1 + 7, -0.9)
    # ground floor shop
    gy0 = 290
    c.rect(x0 + 4, gy0, x1 - 4, 372, 'burg' if bi % 3 == 0 else ('bottle' if bi % 3 == 1 else 'navy'), -0.4)
    c.rect(x0 + 10, gy0 + 22, x1 - 10, 366, 'slate', -0.6)
    for k in range(x0 + 10, x1 - 10, 30):
        c.rect(k, gy0 + 22, k + 2, 366, 'burg' if bi % 3 == 0 else ('bottle' if bi % 3 == 1 else 'navy'), -0.2)
    c.add(x0 + 10, gy0 + 22, x1 - 10, gy0 + 40, 0.8)
    c.text((x0 + x1) // 2, gy0 + 5, shop, 'gold', F5, sh=0.4, center=True)
    if shop == 'PHARMACIE':
        c.rect(x1 - 30, gy0 - 22, x1 - 18, gy0 - 2, 'green', 1.0, em=True); c.rect(x1 - 34, gy0 - 16, x1 - 14, gy0 - 8, 'green', 1.0, em=True)
    if shop == 'BAR TABAC':
        c.poly([(x0 + 30, gy0 - 14), (x0 + 36, gy0 - 30), (x0 + 42, gy0 - 14), (x0 + 36, gy0 + 2)], 'red', 0.6)
    # awning
    if bi % 2 == 0:
        aw = 'awn' if bi % 4 == 0 else 'green'
        ax0, ax1 = x0 + 8, x1 - 8
        for k in range(ax0, ax1, 8):
            c.poly([(k, gy0 + 16), (k + 8, gy0 + 16), (k + 8 - 6, gy0 + 34), (k - 6, gy0 + 34)], aw if (k // 8) % 2 == 0 else 'white', 0.3)
        for k in range(ax0 - 6, ax1 - 6, 8):
            c.poly([(k, gy0 + 34), (k + 8, gy0 + 34), (k + 4, gy0 + 38)], aw if (k // 8) % 2 == 0 else 'white', -0.2)
        c.lrect(ax0 - 6, gy0 + 38, ax1, 386, -0.7)
        if shop.startswith('CAFE') or shop.startswith('BAR'):
            for tx in range(ax0 + 10, ax1 - 20, 46):
                c.ell(tx + 8, 360, 8, 2, 'white', 0.4); c.rect(tx + 7, 360, tx + 9, 384, 'ink', 0)
                for chx in (tx - 4, tx + 18):
                    c.rect(chx, 366, chx + 6, 368, 'awn', 0.2); c.rect(chx, 356, chx + 1, 384, 'awn', -0.6); c.rect(chx + 5, 368, chx + 6, 384, 'awn', -0.6)
    # the shop's door in the middle
    dxm = (x0 + x1) // 2 - 10
    c.rect(dxm, gy0 + 30, dxm + 20, 372, 'wdk', -0.4); c.rect(dxm + 3, gy0 + 34, dxm + 17, 350, 'slate', 0.3)


def morris(c, x, ybot, txt='white'):
    c.rect(x - 14, ybot - 110, x + 14, ybot, 'bottle', 0.0)
    for i, (py, ph, col) in enumerate([(ybot - 100, 30, 'yellow'), (ybot - 66, 28, 'red'), (ybot - 34, 26, 'blue')]):
        c.rect(x - 11, py, x + 11, py + ph, 'paper', 0.4)
        c.rect(x - 9, py + 2, x + 9, py + 9, col, 0.2)
        c.rect(x - 9, py + 12, x + 4, py + 14, 'ink', -0.4); c.rect(x - 9, py + 17, x + 7, py + 19, 'ink', -0.4)
    c.text(x, ybot - 98, 'GALA', txt, F3, center=True, sh=0.6)
    c.add(x - 14, ybot - 110, x - 10, ybot, 0.9); c.add(x + 8, ybot - 110, x + 14, ybot, -1.0)
    c.ell(x, ybot - 114, 16, 7, 'bottle', 0.2); c.add(x - 14, ybot - 120, x, ybot - 114, 0.9)
    c.rect(x - 17, ybot - 112, x + 17, ybot - 108, 'bottle', -0.5)
    c.ell(x, ybot - 122, 3, 4, 'bottle', 0.6)
    c.rect(x - 16, ybot - 6, x + 16, ybot, 'bottle', -0.6)


def street_clock(c, x, ybot):
    c.rect(x - 1, ybot - 200, x + 2, ybot, 'bottle', 0.0); c.add(x - 1, ybot - 200, x, ybot, 0.8)
    c.rect(x - 4, ybot - 8, x + 5, ybot, 'bottle', 0.2)
    cy = ybot - 210
    c.ell(x + 0.5, cy, 12, 12, 'bottle', 0.4); c.ell(x + 0.5, cy, 10, 10, 'white', 0.6, em=True)
    for a in range(12):
        ang = a / 12 * 2 * math.pi
        c.px(x + round(8 * math.sin(ang)), cy - round(8 * math.cos(ang)), 'ink', -1.0, em=True)
    c.line(x, cy, x + 4, cy + 3, 'ink', -1.5, em=True); c.line(x, cy, x - 5, cy - 6, 'ink', -1.5, em=True)
    c.ell(x + 0.5, cy - 14, 3, 3, 'gold', 0.4)


def lamppost(c, x, ybot):
    c.rect(x - 1, ybot - 150, x + 2, ybot, 'ink', 0.4)
    c.rect(x - 3, ybot - 10, x + 4, ybot, 'ink', 0.2)
    c.rect(x - 4, ybot - 70, x + 5, ybot - 66, 'ink', 0.3)
    c.poly([(x - 6, ybot - 150), (x + 7, ybot - 150), (x + 5, ybot - 166), (x - 4, ybot - 166)], 'cream', 0.6)
    c.rect(x - 7, ybot - 168, x + 8, ybot - 165, 'ink', 0.2); c.rect(x - 7, ybot - 151, x + 8, ybot - 149, 'ink', 0.2)
    c.poly([(x - 5, ybot - 168), (x + 6, ybot - 168), (x + 0.5, ybot - 174)], 'ink', 0.2)


def plane_tree(c, x, ybot):
    c.poly([(x - 5, ybot), (x + 6, ybot), (x + 4, ybot - 130), (x - 3, ybot - 130)], 'stone2', -0.4)
    for k in range(6):
        c.ell(x - 2 + (k % 3) * 2, ybot - 20 - k * 18, 2.5, 4, 'olive', -0.2)
    rng = np.random.default_rng(x)
    for _ in range(80):
        lx, ly = x + int(rng.normal(0, 30)), ybot - 160 + int(rng.normal(0, 24))
        c.ell(lx, ly, float(rng.uniform(4, 9)), float(rng.uniform(3, 6)), 'leaf', float(rng.uniform(-0.8, 1.0)))
    c.rect(x - 14, ybot - 2, x + 15, ybot, 'ink', -0.2)


def car(c, x, ybot, col):
    c.poly([(x, ybot - 10), (x + 6, ybot - 18), (x + 20, ybot - 26), (x + 52, ybot - 26), (x + 62, ybot - 16), (x + 72, ybot - 14), (x + 72, ybot - 4), (x, ybot - 4)], col, 0.2)
    c.poly([(x + 22, ybot - 24), (x + 36, ybot - 24), (x + 36, ybot - 17), (x + 14, ybot - 17)], 'sky', 0.4, em=True)
    c.poly([(x + 39, ybot - 24), (x + 51, ybot - 24), (x + 59, ybot - 17), (x + 39, ybot - 17)], 'sky', 0.2, em=True)
    c.add(x + 2, ybot - 14, x + 72, ybot - 13, 1.0)
    c.rect(x, ybot - 6, x + 72, ybot - 4, 'grey', 0.6)
    for wx in (x + 14, x + 58):
        c.ell(wx, ybot - 3, 6, 6, 'black', 0.0); c.ell(wx, ybot - 3, 2.5, 2.5, 'grey', 0.6)
    c.rect(x + 68, ybot - 13, x + 71, ybot - 10, 'yellow', 1.4, em=True)


def moped(c, x, ybot):
    for wx in (x, x + 26):
        c.ell(wx, ybot - 6, 6, 6, 'black', 0); c.ell(wx, ybot - 6, 3.5, 3.5, 'stone', 0.0)
    c.line(x, ybot - 6, x + 10, ybot - 18, 'blue', 0.3, w=2); c.line(x + 10, ybot - 14, x + 26, ybot - 6, 'blue', 0.3, w=2)
    c.rect(x + 6, ybot - 20, x + 14, ybot - 18, 'black', 0); c.line(x + 22, ybot - 6, x + 24, ybot - 24, 'grey', 0.4)
    c.rect(x + 20, ybot - 26, x + 28, ybot - 24, 'ink', 0)


def person(c, rng, x, ybot, kind, near):
    s = 1.0 if near else 0.62
    h = int(58 * s)
    top = ybot - h
    shirt = ['blue', 'red', 'cream', 'green', 'white', 'yellow'][int(rng.integers(6))]
    if kind == 'flag':
        shirt = 'blue'
    pants = ['navy', 'slate', 'grey', 'ochre'][int(rng.integers(4))]
    hd = max(2.0, 4.5 * s)
    cx = x
    c.ell(cx, top + hd, hd, hd + 0.5, 'skin', 0.0)
    c.rect(int(cx - hd), int(top), int(cx + hd) + 1, int(top + hd * 0.8), ['hair', 'black', 'ochre'][int(rng.integers(3))], 0.0)
    bw = int(10 * s) + 1
    c.rect(cx - bw // 2, int(top + hd * 2), cx + bw - bw // 2, int(top + h * 0.55), shirt, 0.0)
    c.add(cx + bw - bw // 2 - 2, int(top + hd * 2), cx + bw - bw // 2, int(top + h * 0.55), -1.0)
    lg = int(top + h * 0.55)
    c.poly([(cx - bw // 2, lg), (cx - 1, lg), (cx - 3 * s - 2, ybot), (cx - bw // 2 - 4 * s, ybot)], pants, 0.0)
    c.poly([(cx + 1, lg), (cx + bw - bw // 2, lg), (cx + bw // 2 + 4 * s, ybot), (cx + 2 * s, ybot)], pants, -0.6)
    c.rect(int(cx - bw // 2 - 4 * s), ybot - 2, int(cx - 1), ybot, 'black', 0); c.rect(int(cx + 2 * s), ybot - 2, int(cx + bw // 2 + 4 * s) + 1, ybot, 'black', 0)
    ay = int(top + hd * 2 + 1)
    if kind == 'flag':
        c.line(cx + bw // 2, ay, cx + bw // 2 + 4 * s, ay - 14 * s, 'skin', 0.0, w=max(1, int(2 * s)))
        fx, fy = int(cx + bw // 2 + 4 * s), int(ay - 14 * s)
        c.rect(fx, fy - int(26 * s), fx + 1, fy, 'ink', 0)
        for k, col in enumerate(['blue', 'white', 'red']):
            c.rect(fx + 1 + int(k * 6 * s), fy - int(26 * s), fx + 1 + int((k + 1) * 6 * s), fy - int(14 * s), col, 0.4)
    elif kind == 'baguette':
        c.line(cx - bw // 2 - 1, ay + 2, cx - bw // 2 + 6, ay - 12 * s, 'ochre', 0.6, w=max(1, int(2 * s)))
    elif kind == 'ball':
        ball(c, cx + bw, ybot - 4 * s, max(2.5, 4 * s))
    elif kind == 'pram':
        c.rect(int(cx + bw), int(ybot - 22 * s), int(cx + bw + 18 * s), int(ybot - 8 * s), 'navy', 0.2)
        c.ell(cx + bw + 3 * s, ybot - 4 * s, 3 * s, 3 * s, 'black', 0); c.ell(cx + bw + 15 * s, ybot - 4 * s, 3 * s, 3 * s, 'black', 0)
        c.line(cx + bw // 2, ay + 6, cx + bw, ybot - 20 * s, 'black', 0)


# ----------------------------------------------------------------------------------------------- THE NEAR LAYER
NEAR_W = 3360


def near_x(room_x):
    """where to put a near prop so it passes in front of room_x when your man stands there"""
    return int(round(1.25 * room_x - 120))


def build_near():
    c = Cv(NEAR_W, SH, amb=-1.25)
    rng = np.random.default_rng(2024)
    palm(c, rng, near_x(150), 540)
    basket_of_balls(c, rng, near_x(1180), 530)
    spinner(c, rng, near_x(1280), 540)
    bundles(c, rng, near_x(1846), 540)
    stool_cat(c, rng, near_x(2318), 540)
    crate(c, rng, 3230, 540)
    # rim light from the shop's lamps on the top edges
    c.lgrad(0, 300, NEAR_W, 540, 0.5, -0.6)
    return c


def palm(c, rng, x, ybot):
    # a big brass-banded pot and a kentia palm
    c.poly([(x - 26, ybot - 64), (x + 26, ybot - 64), (x + 20, ybot), (x - 20, ybot)], 'pot', 0.0)
    c.rect(x - 28, ybot - 70, x + 28, ybot - 62, 'pot', 0.8); c.add(x - 28, ybot - 70, x + 28, ybot - 69, 1.0)
    c.rect(x - 24, ybot - 40, x + 24, ybot - 36, 'brass', 0.6)
    c.add(x - 26, ybot - 62, x - 18, ybot, 0.8); c.add(x + 10, ybot - 62, x + 26, ybot, -1.0)
    for k in range(9):
        ang = -math.pi / 2 + (k - 4) * 0.32
        L = 90 + int(rng.integers(-15, 25))
        px_, py_ = x, ybot - 70
        pts = []
        for t in range(L):
            tt = t / L
            a = ang + (tt ** 2) * 1.2 * (1 if k >= 4 else -1)
            px_ += math.cos(a) * 1.0
            py_ += math.sin(a) * 1.0
            pts.append((px_, py_))
        for t, (qx, qy) in enumerate(pts):
            c.px(qx, qy, 'leaf', -0.5)
            if t > 10 and t % 2 == 0:
                ll = int(10 * math.sin(math.pi * t / L)) + 2
                for side in (-1, 1):
                    for u in range(ll):
                        c.px(qx + side * u * 0.7, qy + u * 0.8, 'leaf', 0.6 - u * 0.15 + (0.5 if side < 0 else -0.3))


def basket_of_balls(c, rng, x, ybot):
    """a wicker basket of footballs, 'BALLONS 49 F'"""
    for k, (bx, by) in enumerate([(-20, -50), (0, -54), (20, -50), (-10, -64), (10, -66)]):
        ball(c, x + bx, ybot + by, 11, sh=0.9)
    yy, xx = np.mgrid[0:44, 0:68]
    weave = np.where(((xx // 4 + yy // 4) % 2 == 0), 0.5, -0.5) + np.where(yy % 4 == 0, -0.8, 0) + np.where(xx % 4 == 0, -0.4, 0)
    c.put(x - 34, ybot - 44, c._pmask([(0, 0), (68, 0), (62, 44), (6, 44)])[2][:44, :68], 'ochre', weave.astype(np.float32))
    c.rect(x - 36, ybot - 48, x + 36, ybot - 42, 'ochre', 0.6); c.add(x - 36, ybot - 48, x + 36, ybot - 47, 1.2)
    c.add(x - 34, ybot - 42, x - 26, ybot, 0.6); c.add(x + 20, ybot - 42, x + 34, ybot, -1.0)
    c.rect(x - 16, ybot - 34, x + 17, ybot - 22, 'cream', 0.4); c.add(x - 16, ybot - 23, x + 17, ybot - 22, -1.0)
    c.text(x + 1, ybot - 32, 'BALLONS', 'red', F3, center=True)
    c.text(x + 1, ybot - 27, '49 F', 'ink', F3, center=True, sh=-0.5)


def spinner(c, rng, x, ybot):
    """a tall wire spinner rack of postcards and sticker packets: a cylinder of pockets, the front ones full width,
    the side ones foreshortened and in shade, wire rings between the tiers, a round sign on top"""
    top = ybot - 236
    c.rect(x - 1, top, x + 2, ybot, 'slate', 0.6)
    c.poly([(x - 26, ybot - 2), (x + 27, ybot - 2), (x + 20, ybot - 10), (x - 19, ybot - 10)], 'slate', 0.0)
    c.rect(x - 26, ybot - 2, x + 27, ybot, 'ink', 0.0)
    cols = [(-36, 9, -1.2), (-26, 13, -0.5), (-12, 12, 0.3), (1, 12, 0.6), (14, 13, 0.1), (28, 9, -0.9)]
    pal = ['red', 'blue', 'yellow', 'green', 'orange', 'white', 'pink', 'teal']
    for t in range(5):
        ty = top + 14 + t * 42
        for j, (ox, w, sh) in enumerate(cols):
            ph = int(30 - abs(ox + w / 2) // 10)
            y0 = ty + (34 - ph)
            # a postcard: white border, a picture (sky over a pitch, a ball, the tricolour, a sticker packet)
            kind = int(rng.integers(4))
            c.rect(x + ox, y0, x + ox + w, ty + 34, 'white', sh)
            px0, px1, py0, py1 = x + ox + 1, x + ox + w - 1, y0 + 1, ty + 30
            if kind == 0:
                c.rect(px0, py0, px1, py1, 'cobalt', sh + 0.6); c.rect(px0, (py0 + py1) // 2, px1, py1, 'green', sh)
                c.rect(px0, (py0 + py1) // 2, px1, (py0 + py1) // 2 + 1, 'white', sh + 0.5)
            elif kind == 1:
                c.rect(px0, py0, px1, py1, 'red', sh); ball(c, (px0 + px1) / 2, (py0 + py1) / 2, 3, sh=sh)
            elif kind == 2:
                tw_ = max(1, (px1 - px0) // 3)
                for k, cc in enumerate(['blue', 'white', 'red']):
                    c.rect(px0 + k * tw_, py0, px0 + (k + 1) * tw_ if k < 2 else px1, py1, cc, sh)
            else:
                cc = pal[int(rng.integers(len(pal)))]
                c.rect(px0, py0, px1, py1, cc, sh); c.rect(px0 + 1, py0 + 3, px1 - 1, py0 + 7, 'white', sh + 0.3)
            c.add(x + ox + w - 1, y0, x + ox + w, ty + 34, -0.9)
            # the wire pocket lip across the lower part
            c.rect(x + ox, ty + 26, x + ox + w, ty + 27, 'grey', sh + 0.8)
            c.rect(x + ox, ty + 27, x + ox + w, ty + 34, 'grey', sh - 1.2, al=150)
        # the wire ring under the tier: an ellipse edge, the front arc bright
        c.rect(x - 37, ty + 34, x + 38, ty + 36, 'grey', -0.4)
        c.add(x - 22, ty + 35, x + 24, ty + 36, 1.2)
        c.px(x - 38, ty + 33, 'grey', -0.8); c.px(x + 38, ty + 33, 'grey', -0.8)
    c.ell(x + 0.5, top - 6, 17, 10, 'red', 0.2)
    c.ell(x + 0.5, top - 6, 14.5, 7.5, 'cream', 0.4)
    c.text(x + 1, top - 9, 'CARTES', 'red', F3, sh=0.0, center=True)
    c.add(x - 12, top - 15, x + 8, top - 14, 1.0)


def bundles(c, rng, x, ybot):
    for j, (ox, w, h) in enumerate([(-40, 62, 22), (10, 56, 20), (-26, 58, 20)]):
        y = ybot - (h if j < 2 else 42)
        if j == 2:
            y = ybot - 22 - 20
        c.rect(x + ox, y, x + ox + w, y + h, 'paper', 0.3)
        for k in range(y + 2, y + h - 1, 2):
            c.add(x + ox + 1, k, x + ox + w - 1, k + 1, -0.6)
        c.add(x + ox, y, x + ox + w, y + 1, 1.0)
        c.rect(x + ox + w // 3, y, x + ox + w // 3 + 2, y + h, 'ochre', 0.0)
        c.rect(x + ox, y + h // 2, x + ox + w, y + h // 2 + 1, 'ochre', -0.3)
        c.text(x + ox + 4, y + 4, 'LE BUT', 'ink', F3, sh=-0.4) if j == 2 else None


def stool_cat(c, rng, x, ybot):
    # a bar stool with an orange tabby asleep on it
    seat = ybot - 76
    for lx in (x - 16, x + 12):
        c.rect(lx, seat + 4, lx + 4, ybot, 'wdk', 0.0); c.add(lx, seat + 4, lx + 1, ybot, 0.8)
    c.rect(x - 14, ybot - 30, x + 14, ybot - 27, 'brass', 0.4)
    c.ell(x, seat, 22, 5, 'burg', 0.2); c.add(x - 20, seat - 4, x + 10, seat - 2, 0.9)
    c.rect(x - 22, seat, x + 23, seat + 5, 'burg', -0.6)
    # cat loaf
    cy = seat - 9
    c.ell(x + 1, cy, 17, 9, 'ginger', 0.0)
    for k in range(-14, 16, 5):
        c.rect(x + k, cy - 8, x + k + 2, cy + 3, 'ginger', -0.9)
    c.add(x - 14, cy - 7, x + 6, cy - 5, 0.9)
    c.ell(x - 13, cy - 4, 7, 6, 'ginger', 0.3)                  # head
    c.poly([(x - 19, cy - 8), (x - 17, cy - 15), (x - 14, cy - 9)], 'ginger', 0.2)
    c.poly([(x - 12, cy - 9), (x - 9, cy - 15), (x - 7, cy - 7)], 'ginger', 0.0)
    c.px(x - 17, cy - 12, 'pink', 0.4); c.px(x - 9, cy - 12, 'pink', 0.2)
    c.rect(x - 17, cy - 4, x - 14, cy - 3, 'ink', -0.5); c.rect(x - 11, cy - 4, x - 8, cy - 3, 'ink', -0.5)   # asleep
    c.px(x - 13, cy - 1, 'pink', 0.6)
    c.ell(x - 13, cy + 1, 3, 1.5, 'white', 0.4)
    for wy in (-1, 1):
        c.line(x - 18, cy + wy, x - 23, cy + wy * 2, 'white', 0.6)
    # tail curled round the front, hanging over the edge
    c.poly([(x + 14, cy + 4), (x + 19, cy + 4), (x + 21, cy + 20), (x + 17, cy + 22)], 'ginger', -0.2)
    for k in range(3):
        c.rect(x + 16, cy + 8 + k * 5, x + 21, cy + 10 + k * 5, 'ginger', -1.0)
    c.ell(x - 3, cy + 6, 5, 3, 'white', 0.2)                    # a white paw


def crate(c, rng, x, ybot):
    c.rect(x, ybot - 46, x + 70, ybot, 'pine', grain(70, 46, 600, True, 4, 0.7))
    for yy in (ybot - 46, ybot - 31, ybot - 16):
        c.add(x, yy, x + 70, yy + 1, 1.0); c.add(x, yy + 13, x + 70, yy + 15, -1.2)
    c.rect(x + 2, ybot - 46, x + 6, ybot, 'pine', -0.6); c.rect(x + 64, ybot - 46, x + 68, ybot, 'pine', -0.8)
    c.text(x + 35, ybot - 26, 'LIVRAISON', 'ink', F3, sh=-0.6, center=True)
    for j in range(3):
        c.rect(x + 8 + j * 18, ybot - 58, x + 24 + j * 18, ybot - 46, ['paper', 'yellow', 'paper'][j], 0.2)
        c.add(x + 8 + j * 18, ybot - 58, x + 24 + j * 18, ybot - 57, 1.0)


# ----------------------------------------------------------------------------------------------- MARCEL
KW, KH = 76, 70
KCT = 62   # the counter's back edge in his frame: below it only his hands on the zinc


def keeper_frame(b=0, blink=False, mouth=0, brow=0, gesture=0, look=0):
    c = Cv(KW, KH, amb=0.0)
    cx = 38
    hb = b                            # head/shoulders rise on the in-breath
    # torso: shirt with an apron bib
    c.poly([(21, 27 + hb), (55, 27 + hb), (54, KCT), (22, KCT)], 'shirt', 0.0)
    c.ell(21, 30 + hb, 6, 5, 'shirt', 0.4); c.ell(55, 30 + hb, 6, 5, 'shirt', -0.4)
    c.add(48, 30 + hb, 56, KCT, -0.7)
    c.poly([(26, 37 + hb), (50, 37 + hb), (51, KCT), (25, KCT)], 'apron', 0.0)
    c.add(26, 37 + hb, 50, 38 + hb, 0.8); c.add(44, 38 + hb, 51, KCT, -0.8)
    c.line(27, 37 + hb, 31, 24 + hb, 'apron', -0.2, w=2); c.line(49, 37 + hb, 45, 24 + hb, 'apron', -0.6, w=2)
    c.rect(31, 50 + hb // 2, 45, 58, 'apron', -0.5); c.add(31, 50 + hb // 2, 45, 51 + hb // 2, 0.9)    # pocket
    c.rect(33, 46 + hb // 2, 34, 51 + hb // 2, 'yellow', 0.6); c.px(33, 45 + hb // 2, 'pink', 0.6)  # pencil
    c.px(38, 42 + hb, 'gold', 1.0); c.px(37, 43 + hb, 'gold', 0.3); c.px(39, 43 + hb, 'gold', 0.3); c.px(38, 44 + hb, 'gold', 0.0)  # embroidered star
    # arms: sleeves rolled to the elbow, forearms forward to the zinc
    for side in (-1, 1):
        sx = cx + side * 19
        if side == -1 and gesture:
            # his right hand comes up, open, as he talks
            c.poly([(sx - 5, 28 + hb), (sx + 4, 28 + hb), (sx + 4, 46), (sx - 5, 46)], 'shirt', 0.4)
            c.rect(sx - 6, 43, sx + 5, 47, 'shirt', -0.4)
            hy = 30 if gesture == 2 else 36
            c.poly([(sx - 4, 46), (sx + 3, 46), (sx - 3, hy + 6), (sx - 9, hy + 6)], 'skin', 0.0)
            c.ell(sx - 7, hy + 2, 4, 4.5, 'skin', 0.5)
            for f in range(4):
                c.rect(sx - 10 + f * 2, hy - 3, sx - 9 + f * 2, hy, 'skin', 0.6 - f * 0.2)
            c.rect(sx - 4, hy, sx - 2, hy + 3, 'skin', 0.0)
            continue
        c.poly([(sx - 5, 28 + hb), (sx + 4, 28 + hb), (sx + 4 + side, 46), (sx - 5 + side, 46)], 'shirt', 0.3 if side < 0 else -0.4)
        c.add(sx - 5 if side > 0 else sx + 3, 30 + hb, sx - 4 if side > 0 else sx + 4, 46, -0.6)   # the crease against the body
        c.rect(sx - 6 + side, 43, sx + 5 + side, 47, 'shirt', -0.2 if side < 0 else -0.6)
        c.add(sx - 6 + side, 46, sx + 5 + side, 47, -0.7)
        fx0 = sx - 4 + side
        c.poly([(fx0, 47), (fx0 + 8, 47), (fx0 + 8 - side * 3, KCT + 1), (fx0 - side * 3, KCT + 1)], 'skin', 0.1 if side < 0 else -0.3)
        c.px(fx0 + 3, 52, 'hair', 0.3); c.px(fx0 + 5, 56, 'hair', 0.3)
        # the hand flat on the zinc
        hx0 = fx0 - side * 3 - 2
        c.ell(hx0 + 6, KCT + 3, 7, 3.2, 'skin', 0.3 if side < 0 else 0.0)
        for f in range(4):
            c.px(hx0 + 2 + f * 3, KCT + 5, 'skin', -0.8)
        c.add(hx0, KCT + 1, hx0 + 12, KCT + 2, 0.7)
    # neck, collar, bow tie
    c.rect(34, 20 + hb, 43, 26 + hb, 'skin', -0.25)
    c.add(34, 20 + hb, 43, 21 + hb, -0.5)
    c.poly([(31, 23 + hb), (38, 27 + hb), (33, 29 + hb)], 'shirt', 0.8)
    c.poly([(45, 23 + hb), (38, 27 + hb), (43, 29 + hb)], 'shirt', 0.2)
    c.poly([(33, 25 + hb), (38, 27 + hb), (33, 30 + hb)], 'burg', 0.2)
    c.poly([(43, 25 + hb), (38, 27 + hb), (43, 30 + hb)], 'burg', -0.3)
    c.rect(37, 26 + hb, 40, 29 + hb, 'burg', 0.6)
    # head
    hy = 1 + hb
    c.ell(38.5, hy + 11, 9.5, 11, 'skin', 0.0)
    x0_, y0_, mk_ = c.ellm(38.5, hy + 11, 9.5, 11)
    yy_, xx_ = np.mgrid[0:mk_.shape[0], 0:mk_.shape[1]]
    c.addm(x0_, y0_, mk_ & (xx_ + x0_ >= 45), -0.35)            # the far cheek a touch darker
    c.addm(x0_, y0_, mk_ & (xx_ + x0_ <= 32) & (yy_ + y0_ < hy + 17), 0.3)
    # bald crown shine, grey-brown hair round the sides and back, clear of the brows
    c.rect(33, hy + 2, 36, hy + 3, 'skin', 1.4); c.px(34, hy + 4, 'skin', 1.0)
    c.poly([(29, hy + 6), (31, hy + 5), (32, hy + 7), (31, hy + 16), (29, hy + 16)], 'hair', 0.2)
    c.poly([(46, hy + 7), (47, hy + 5), (49, hy + 6), (49, hy + 16), (47, hy + 16)], 'hair', -0.3)
    c.px(30, hy + 8, 'grey', 1.0); c.px(30, hy + 12, 'grey', 0.8); c.px(48, hy + 9, 'grey', 0.6)
    # ears
    c.ell(28.0, hy + 12, 1.8, 2.6, 'skin', -0.1); c.ell(50.0, hy + 12, 1.8, 2.6, 'skin', -0.5)
    c.px(27, hy + 12, 'pinkskin', -0.4); c.px(50, hy + 12, 'pinkskin', -0.8)
    # brows, eyes
    by = hy + 8 - brow
    c.rect(32, by, 37, by + 2, 'mous', 0.0); c.rect(40, by, 45, by + 2, 'mous', -0.3)
    c.px(32, by + 1, 'mous', -0.6); c.px(44, by + 1, 'mous', -0.8)
    ey = hy + 11
    if blink:
        c.rect(33, ey + 1, 36, ey + 2, 'ink', 0.0); c.rect(41, ey + 1, 44, ey + 2, 'ink', 0.0)
    else:
        c.rect(33, ey, 36, ey + 2, 'white', 0.4); c.rect(41, ey, 44, ey + 2, 'white', 0.0)
        c.rect(34 + look, ey, 36 + look, ey + 2, 'ink', 0.0); c.rect(42 + look, ey, 44 + look, ey + 2, 'ink', 0.0)
        c.px(34 + look, ey, 'white', 1.6)
        c.rect(33, ey + 2, 36, ey + 3, 'skin', -0.8); c.rect(41, ey + 2, 44, ey + 3, 'skin', -1.0)
    # nose, cheeks
    c.rect(37, hy + 12, 40, hy + 16, 'skin', 0.2); c.rect(36, hy + 15, 41, hy + 17, 'pinkskin', 0.2)
    c.px(37, hy + 13, 'skin', 1.4); c.px(40, hy + 16, 'pinkskin', -0.8)
    c.rect(31, hy + 15, 34, hy + 17, 'pinkskin', 0.0); c.rect(43, hy + 15, 46, hy + 17, 'pinkskin', -0.4)
    # mouth (under the moustache)
    my = hy + 19
    if mouth == 0:
        c.rect(36, my, 41, my + 1, 'lips', -0.8); c.px(35, my - 1, 'lips', -0.6); c.px(41, my - 1, 'lips', -0.6)
    else:
        c.rect(36, my, 41, my + mouth, 'ink', 0.0)
        c.rect(37, my + mouth - 1, 40, my + mouth, 'lips', 0.2)
        if mouth >= 2:
            c.rect(37, my, 40, my + 1, 'white', 0.4)
        c.rect(36, my + mouth, 41, my + mouth + 1, 'skin', -0.4)
    # the moustache: big, grey-brown, drooping at the ends
    c.poly([(33, my - 2), (44, my - 2), (46, my + 1), (44, my + 1), (41, my - 0.5), (36, my - 0.5), (33, my + 1), (31, my + 1)], 'mous', 0.0)
    c.rect(34, my - 3, 43, my - 1, 'mous', 0.2)
    c.px(35, my - 3, 'grey', 1.2); c.px(38, my - 3, 'grey', 1.0); c.px(41, my - 2, 'grey', 0.4)
    c.px(31, my + 1, 'mous', -0.6); c.px(46, my + 1, 'mous', -0.8)
    # a pencil behind his ear
    c.line(26, hy + 7, 29, hy + 14, 'yellow', 0.6); c.px(26, hy + 7, 'pink', 0.6)
    # a selective dark outline (not along the counter edge)
    rgba = c.render(D=0.0)
    a = rgba[:, :, 3] > 0
    nb = np.zeros_like(a)
    nb[1:, :] |= a[:-1, :]; nb[:-1, :] |= a[1:, :]; nb[:, 1:] |= a[:, :-1]; nb[:, :-1] |= a[:, 1:]
    edge = nb & ~a
    edge[KCT - 1:, :] = False
    out = rgba.copy()
    out[edge] = (40, 22, 16, 255)
    # light: warm rim from the sconce on his left, darker right side
    return out


def build_keeper():
    idle, talk = [], []
    breath = [0, 0, 0, 0, -1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0]
    for i, b in enumerate(breath):
        idle.append(keeper_frame(b=b, blink=(i == 12), look=(1 if 6 <= i <= 9 else 0)))
    mouth = [1, 3, 2, 0, 2, 3, 1, 0]
    bob = [0, -1, -1, 0, 0, -1, 0, 0]
    brow = [0, 1, 1, 0, 0, 1, 1, 0]
    gest = [0, 1, 2, 2, 2, 1, 0, 0]
    for i in range(8):
        talk.append(keeper_frame(b=bob[i], mouth=mouth[i], brow=brow[i], gesture=gest[i]))
    return idle, talk


# ----------------------------------------------------------------------------------------------- AMBIENT LOOPS
def fan_frames():
    out = []
    W, H = 72, 22
    exts = [(30, 30), (22, 14), (12, 24), (26, 20)]
    for k, (l, r) in enumerate(exts):
        c = Cv(W, H, amb=-0.8)
        cx = W // 2
        c.rect(cx, 0, cx + 1, 9, 'ink', 0.0)
        c.rect(cx - 2, 0, cx + 3, 2, 'brass', 0.3)
        c.ell(cx + 0.5, 11, 6, 3.5, 'brass', 0.2); c.add(cx - 5, 8, cx + 1, 10, 1.2)
        c.rect(cx - l, 13, cx + r + 1, 15, 'wood', 0.3)
        c.add(cx - l, 13, cx + r + 1, 14, 0.9)
        c.rect(cx - 2, 13, cx + 3, 17, 'brass', -0.3)
        c.ell(cx + 0.5, 18, 2, 2, 'lamp', 1.2, em=True)
        if k % 2 == 1:   # motion smear
            c.rect(cx - 30, 14, cx + 31, 15, 'wood', -1.2, al=90)
            c.rect(cx - l, 13, cx + r + 1, 15, 'wood', 0.3)
        out.append(c.render(D=0.0))
    return out


def neon_frames():
    word = 'CARTES'
    mk = text_mask(word, F5, sc=2, gap=2)
    h, w = mk.shape
    pad = 4
    W, H = w + pad * 2, h + pad * 2 + 6
    big = np.zeros((H, W), bool); big[pad:pad + h, pad:pad + w] = mk
    glow = np.zeros_like(big)
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            if abs(dx) + abs(dy) <= 3:
                glow |= np.roll(np.roll(big, dy, 0), dx, 1)
    glow &= ~big
    core = big & ~np.roll(big, 1, 0)       # upper-left of each stroke is the hot core
    frames = []
    for state in ('on', 'dim', 'off'):
        c = Cv(W, H, amb=0.0)
        # a black backing board so the tubes read against the bright street, and the transformer box
        c.rect(1, 1, W - 1, H - 3, 'black', -1.4)
        c.rect(0, 2, W, H - 4, 'black', -1.4)
        c.add(1, 1, W - 1, 2, 1.0); c.add(0, 2, 1, H - 4, 0.6)
        if state == 'on':
            c.add(1, 2, W - 1, H - 4, 0.6)
        c.rect(2, H - 5, W - 2, H - 3, 'ink', 0.0)
        c.rect(W // 2 - 6, H - 7, W // 2 + 6, H - 2, 'slate', 0.2)
        if state == 'on':
            c.put(0, 0, glow & (c.m >= 0), 'neon', -1.6, em=True)
            c.put(0, 0, big, 'neon', 1.4, em=True)
            c.put(0, 0, core, 'neon', 3.2, em=True)
        elif state == 'dim':
            c.put(0, 0, glow, 'neon', -0.5, em=True, al=40)
            c.put(0, 0, big, 'neon', 0.2, em=True)
        else:
            c.put(0, 0, big, 'mauve', -0.8, em=True)
        frames.append(c.render(D=0.0))
    return frames


def steam_frames():
    W, H = 14, 26
    out = []
    for k in range(6):
        c = Cv(W, H, amb=0.0)
        for wisp in range(2):
            ph = k / 6 * 2 * math.pi + wisp * math.pi
            for y in range(H - 1, 0, -1):
                t = (H - y) / H
                yy = y - ((k * 4 + wisp * 12) % H)
                if yy < 0:
                    yy += H
                x = W / 2 + 3 * math.sin(t * 5 + ph) * t + (wisp - 0.5) * 3
                a = int(150 * (1 - t) * (0.5 + 0.5 * math.sin(t * 7 + ph)) + 30)
                if (y + k + wisp) % 2 == 0 or t < 0.4:
                    c.px(x, yy, 'white', 1.6, em=True, al=max(0, min(200, a)))
        out.append(c.render(D=0.0))
    return out


def pendulum_frames():
    W, H = 26, 50
    out = []
    for k in range(8):
        ang = 0.32 * math.sin(k / 8 * 2 * math.pi)
        c = Cv(W, H, amb=-0.6)
        c.rect(0, 0, W, H, 'wdk', -1.2)
        c.rect(1, 1, W - 1, H - 1, 'wdk', -0.6)
        c.add(1, 1, W - 1, 3, -0.6)
        px0, py0 = W / 2, -2
        L = 38
        bx, by = px0 + L * math.sin(ang), py0 + L * math.cos(ang)
        c.line(px0, py0, bx, by, 'brass', 0.4)
        c.ell(bx, by, 5.5, 5.5, 'brass', 0.4)
        c.add(int(bx) - 4, int(by) - 4, int(bx) - 1, int(by) - 1, 1.2)
        c.ell(bx, by, 2.5, 2.5, 'brass', 1.6)
        # the glass: a fixed glint
        for t in range(14):
            c.px(4 + t // 2, 6 + t, 'white', 1.6, em=True, al=60)
        out.append(c.render(D=0.0))
    return out


def tv_frames():
    W, H = 34, 26
    out = []
    for k in range(4):
        c = Cv(W, H, amb=0.0)
        yy, xx = np.mgrid[0:H, 0:W]
        stripes = np.where((xx // 5 + k) % 2 == 0, 0.3, -0.2)
        c.rect(0, 0, W, H, 'green', stripes.astype(np.float32), em=True)
        c.rect(16, 6, 17, H, 'white', 0.8, em=True)
        c.ell(16.5, 15, 5, 3, 'white', 0.6, em=True); c.ell(16.5, 15, 4, 2, 'green', 0.0, em=True)
        c.rect(0, 0, W, 7, 'navy', 0.0, em=True)
        c.text(1, 1, 'FRA 1-0', 'white', F3, sh=1.0, em=True)
        pl = [(6, 12), (10, 20), (22, 11), (26, 19), (14, 17), (20, 22)]
        for i, (x, y) in enumerate(pl):
            dx = [0, 1, 2, 1][(k + i) % 4] - 1
            col = 'blue' if i % 2 == 0 else 'red'
            c.rect(x + dx, y, x + dx + 2, y + 3, col, 0.8, em=True)
            c.px(x + dx, y - 1, 'skin', 0.6, em=True)
        c.px(12 + k * 2, 18 - (k % 2), 'white', 2.0, em=True)
        # scanlines and the curved glass glint
        for y in range(0, H, 2):
            c.add(0, y, W, y + 1, -0.5)
        c.px(2, 9, 'white', 2.0, em=True, al=120); c.px(3, 8, 'white', 2.0, em=True, al=120)
        out.append(c.render(D=0.0))
    return out


# ----------------------------------------------------------------------------------------------- JSON + PREVIEW
def pack_rects():
    return [[cx - PACK_W // 2, PACK_Y, PACK_W, PACK_H] for cx in PACK_CX]


def nat_rects():
    return [[NAT_X0 + (i % 8) * NAT_DX, NAT_Y0 + (i // 8) * NAT_DY, NAT_W, NAT_H] for i in range(32)]


def write_all():
    os.makedirs(OUT, exist_ok=True); os.makedirs(PREV, exist_ok=True)
    far = build_far().render(); save(far, 'far.png')
    room = build_room().render(D=0.55); save(room, 'room.png')
    near = build_near().render(); save(near, 'near.png')
    idle, talk = build_keeper()
    idle_n, talk_n = [], []
    for i, f in enumerate(idle):
        n = 'keeper_idle_%02d.png' % i; save(f, n); idle_n.append(n)
    for i, f in enumerate(talk):
        n = 'keeper_talk_%02d.png' % i; save(f, n); talk_n.append(n)
    amb = []
    def loop(prefix, frames, seq, dt, x, y, par=1.0):
        names = []
        for i, f in enumerate(frames):
            n = '%s_%02d.png' % (prefix, i); save(f, n); names.append(n)
        amb.append({'frames': [names[i] for i in seq], 'dt': dt, 'x': x, 'y': y, 'parallax': par})
    ff = fan_frames(); loop('fan', ff, [0, 1, 2, 3], 0.07, 840 - ff[0].shape[1] // 2, 40)
    nf = neon_frames()
    nseq = [0] * 22 + [1, 0, 2, 0, 1, 2, 0] + [0] * 12 + [1, 0]
    loop('neon', nf, nseq, 0.08, 236 - nf[0].shape[1] // 2, 166)
    sf = steam_frames(); loop('steam', sf, list(range(6)), 0.16, 2648 - sf[0].shape[1] // 2, 368 - 8 - sf[0].shape[0])
    pf = pendulum_frames(); loop('pendulum', pf, list(range(8)), 0.13, 1846 + 6, 98 + 46)
    tf = tv_frames(); loop('tv', tf, [0, 1, 2, 3], 0.22, 2384 + 4, 112 + 4)
    js = {
        'width': SW, 'floor_y': FLOOR_Y, 'walk': [60, 2820], 'counter_x': 2486,
        'layers': [
            {'tex': 'far.png', 'parallax': 0.5, 'x': 0, 'y': 0},
            {'tex': 'room.png', 'parallax': 1.0, 'x': 0, 'y': 0},
            {'tex': 'near.png', 'parallax': 1.25, 'x': 0, 'y': 0},
        ],
        'keeper': {'x': KEEPER[0], 'y': KEEPER[1], 'dt': 0.18, 'idle': idle_n, 'talk': talk_n},
        'ambient': amb,
        'packs': pack_rects(),
        'nations': nat_rects(),
    }
    with open(os.path.join(OUT, 'store.json'), 'w') as f:
        json.dump(js, f, indent=1)
    return js


def _img(name):
    return Image.open(os.path.join(OUT, name)).convert('RGBA')


def compose(js, cam, frame=0, talk=False, walker_x=None):
    scr = Image.new('RGBA', (VIEW, SH), (0x12, 0x0A, 0x08, 255))
    def layer(L):
        t = _img(L['tex'])
        u0 = max(0, int(cam * L['parallax'] - L['x']))
        u1 = min(t.width, u0 + VIEW)
        if u1 > u0:
            scr.alpha_composite(t.crop((u0, 0, u1, t.height)), (int(L['x'] + u0 - cam * L['parallax']), int(L['y'])))
    for L in js['layers']:
        if L['parallax'] <= 1:
            layer(L)
    for a in js['ambient']:
        im = _img(a['frames'][frame % len(a['frames'])])
        p = (int(a['x'] - cam * a['parallax']), int(a['y']))
        if -im.width < p[0] < VIEW:
            tmp = Image.new('RGBA', scr.size, (0, 0, 0, 0)); tmp.paste(im, p); scr.alpha_composite(tmp)
    k = js['keeper']
    kim = _img((k['talk'] if talk else k['idle'])[frame % len(k['talk' if talk else 'idle'])])
    tmp = Image.new('RGBA', scr.size, (0, 0, 0, 0)); tmp.paste(kim, (int(k['x'] - cam), int(k['y']))); scr.alpha_composite(tmp)
    d = ImageDraw.Draw(scr)
    for (x, y, w, h) in js['packs']:
        d.rectangle([x - cam, y, x - cam + w - 1, y + h - 1], fill=(150, 150, 150, 255), outline=(90, 90, 90, 255))
        tx = x + w / 2 - cam
        d.rectangle([tx - 26, y + h + 10, tx + 26, y + h + 25], fill=(0xF4, 0xF1, 0xE6, 255))
    for (x, y, w, h) in js['nations']:
        d.rectangle([x - cam, y, x - cam + w - 1, y + h - 1], fill=(120, 120, 128, 255), outline=(80, 80, 88, 255))
    # your man (the France sprite scaled to 97 px, feet on floor_y)
    wx = walker_x if walker_x is not None else min(max(cam + 480, js['walk'][0]), js['walk'][1])
    try:
        sp = Image.open(os.path.join(ROOT, 'GameData', 'Sprites', 'W98', 'france_player.png')).convert('RGBA')
        sp = sp.crop(sp.getbbox())
        s = 97 / sp.height
        sp = sp.resize((max(1, int(sp.width * s)), 97), Image.NEAREST)
        tmp = Image.new('RGBA', scr.size, (0, 0, 0, 0)); tmp.paste(sp, (int(wx - cam - sp.width / 2), js['floor_y'] - 97)); scr.alpha_composite(tmp)
    except Exception:
        d.rectangle([wx - cam - 14, js['floor_y'] - 97, wx - cam + 14, js['floor_y']], fill=(200, 60, 60, 255))
    for L in js['layers']:
        if L['parallax'] > 1:
            layer(L)
    # the game's top bar and hint bar
    ov = Image.new('RGBA', scr.size, (0, 0, 0, 0)); od = ImageDraw.Draw(ov)
    od.rectangle([0, 0, VIEW, 42], fill=(5, 10, 30, 199))
    od.rectangle([0, 510, VIEW, SH], fill=(5, 10, 30, 255))
    for i, col in enumerate([(0x1F, 0x3F, 0xB8), (0xF4, 0xF1, 0xE6), (0xE0, 0x26, 0x2E)]):
        od.rectangle([VIEW * i // 3, 508, VIEW * (i + 1) // 3, 509], fill=col + (255,))
    scr.alpha_composite(ov)
    return scr


def preview(js):
    os.makedirs(PREV, exist_ok=True)
    shots = [compose(js, 0, walker_x=200), compose(js, 960, walker_x=1440), compose(js, 1920, frame=1, talk=True, walker_x=2486)]
    sheet = Image.new('RGBA', (VIEW, SH * 3 + 8), (0, 0, 0, 255))
    for i, s in enumerate(shots):
        sheet.paste(s, (0, i * (SH + 4)))
    sheet.save(os.path.join(PREV, 'preview.png'))
    for i, s in enumerate(shots):
        s.resize((VIEW * 2, SH * 2), Image.NEAREST).save(os.path.join(PREV, 'screen_cam%d_2x.png' % (i * 960)))
    crop = shots[2].crop((380, 200, 860, 470)).resize((960, 540), Image.NEAREST)
    crop.save(os.path.join(PREV, 'preview_crop2x.png'))
    # extra crops for checking detail
    shots[0].crop((0, 40, 480, 310)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_entrance_2x.png'))
    shots[0].crop((470, 40, 950, 310)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_packs_2x.png'))
    shots[1].crop((400, 40, 880, 310)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_nations_2x.png'))
    shots[2].crop((0, 40, 480, 310)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_presse_2x.png'))
    shots[1].crop((0, 270, 480, 540)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_near_mid_2x.png'))
    shots[2].crop((240, 270, 720, 540)).resize((960, 540), Image.NEAREST).save(os.path.join(PREV, 'crop_near_cat_2x.png'))
    # Marcel's frames as a strip
    k = js['keeper']
    fr = [_img(n) for n in k['idle'][:16:2] + k['talk']]
    strip = Image.new('RGBA', (len(fr) * (KW + 4), KH), (60, 40, 30, 255))
    for i, f in enumerate(fr):
        strip.alpha_composite(f, (i * (KW + 4), 0))
    strip.resize((strip.width * 4, strip.height * 4), Image.NEAREST).save(os.path.join(PREV, 'keeper_frames_4x.png'))


if __name__ == '__main__':
    js = write_all()
    preview(js)
    print('wrote', OUT, 'and', PREV)
