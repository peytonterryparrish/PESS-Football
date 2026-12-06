#!/usr/bin/env python3
"""COUPE 98 v0.18 - the CARD STORE in the owner's own material tiles (owner: "I also gave you textures for inside of the shop").

The owner's tiles (France98_500_Modular_Essentials/01_essentials/material_tiles: 64 x 64 pixel masters exported at 60x,
kept in ArtWork/owner_tiles/<name>_<day|shadow|warm|worn>.png) go on the shop's surfaces instead of store_art.py's
procedural ramps:
  floor            the old checker in limestone and red enamel (glazed tiles), worn where people walk
  wallpaper        paper
  wainscot, door, counter front, cabinets, shelves   oak (darker for the carcasses and the backs)
  counter top      chrome (the zinc)
  sign boards      red enamel (the shop's sign, the frieze), blue enamel (LES 32 NATIONS and its pegboard)
The scene's own light picks the owner's variant per pixel - shadow in the dark, day, warm in the lamps' pools - with the
same 4 x 4 ordered dither store_art.py uses, so the light falls across the tiles as it did across the old ramps, and
bevels, mouldings and shadows stay. A tile pixel is a shop pixel (no scaling): the pixels stay crisp.

Writes GameData/UI/store/room2.png (the game draws it instead of room.png unless -pfnoshop2) and the before/after previews
ArtWork/coupe/store_v018/. Run: python Tools/coupe/store_tiles.py
"""
import os, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import store_art as sa  # noqa: E402

TILES = os.path.join(sa.ROOT, 'ArtWork', 'owner_tiles')
PREV = os.path.join(sa.ROOT, 'ArtWork', 'coupe', 'store_v018')
B4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + 0.5) / 16.0


def tile(name, var):
    return np.asarray(Image.open(os.path.join(TILES, f'{name}_{var}.png')).convert('RGB'), np.float32)


def sample(t, xs, ys):
    return t[ys % t.shape[0], xs % t.shape[1]]


def vnoise(w, h, cell, seed):
    return sa.vnoise(w, h, cell, seed)


# material -> (owner tile, brightness, the light the variants change at, y from, how much of the old shading stays)
MAP = {
    'tile': ('limestone', 1.0, 0, 400, 0.0), 'terra': ('red_enamel', 0.86, 0, 400, 0.0),
    'wall': ('paper', 1.0, 1, 60, 0.45),
    'wmd': ('oak', 0.9, 1, 60, 0.6), 'oak': ('oak', 1.06, 1, 60, 0.6), 'pine': ('oak', 1.14, 1, 60, 0.6),
    'wood': ('oak', 0.74, 1, 60, 0.6), 'wdk': ('oak', 0.52, 1, 60, 0.5),
    'zinc': ('chrome', 0.92, 1, 0, 0.7),
    'burg': ('red_enamel', 0.78, 1, 0, 0.6), 'navy': ('blue_enamel', 0.62, 1, 0, 0.6), 'felt': ('blue_enamel', 0.42, 1, 0, 0.8),
}


def tiled(c, D=0.55):
    """c: a store_art canvas (build_room()); the room in the owner's tiles, RGBA"""
    H, W = c.H, c.W
    base = c.render(D=D)
    out = base.copy()
    yy, xx = np.mgrid[0:H, 0:W]
    by = B4[yy % 4, xx % 4]
    T = {}
    for name in set(v[0] for v in MAP.values()):
        for var in ('day', 'shadow', 'warm', 'worn'):
            T[name, var] = tile(name, var)
    walk = (yy >= 452) & (yy <= 500)        # the line people walk along the floor
    for mat, (name, bright, _, y0, keep) in MAP.items():
        sel = (c.m == sa.M(mat)) & (yy >= y0) & (base[..., 3] > 0)
        if not sel.any():
            continue
        ys, xs = yy[sel], xx[sel]
        L = c.L[sel]; sh = c.sh[sel]; d = by[sel]
        if mat in ('tile', 'terra'):
            # the floor's tiles leaning with the room's oblique projection
            u = np.floor(xs + (ys - 400) * sa.OBL).astype(np.int64)
            v = (ys - 400).astype(np.int64)
            sh = np.zeros_like(sh)
        else:
            u, v = xs.astype(np.int64), ys.astype(np.int64)
        # the light picks the variant: shadow / day / warm, dithered across the edges; worn in patches (and on the walk line)
        lv = L - float(np.median(L)) + (d - 0.5) * 0.9
        col = np.empty((len(xs), 3), np.float32)
        for var, msk in (('shadow', lv < -0.55), ('warm', lv > 0.8), ('day', (lv >= -0.55) & (lv <= 0.8))):
            if msk.any():
                col[msk] = sample(T[name, var], u[msk], v[msk])
        wm = walk[sel] & (mat in ('tile', 'terra')) & (d > 0.45) & (lv >= -0.55) & (lv <= 0.8)
        if wm.any():
            col[wm] = sample(T[name, 'worn'], u[wm], v[wm])
        # the old ramp's light and (some of) its shading as a brightness, quantised in 7% steps with the dither
        k = bright * (1.0 + 0.10 * np.clip(L - float(np.median(L)), -2.0, 2.0) + 0.11 * keep * np.clip(sh, -2.2, 1.8) + (0.12 if mat in ('tile', 'terra') else 0.0) * np.clip(c.sh[sel], -0.6, 0.6))
        k = np.floor(k / 0.07 + d) * 0.07
        out[sel, :3] = np.clip(col * k[:, None], 0, 255).astype(np.uint8)
    return out


# the street outside (far.png): (material, y from, y to) -> (owner tile, brightness, how much of the old shading stays)
FAR = [
    ('stone', 0, 372, 'limestone', 1.1, 0.5), ('stone3', 0, 372, 'limestone', 1.17, 0.5), ('stone2', 0, 372, 'brick', 0.98, 0.5),   # the facades
    ('stone', 372, 386, 'limestone', 0.96, 0.0),                       # the far pavement, in flags
    ('road', 390, 396, 'cobbles', 0.95, 0.0), ('road', 396, 434, 'asphalt', 1.0, 0.0), ('road', 434, 440, 'cobbles', 0.95, 0.0),   # gutters, the road
    ('stone2', 446, 540, 'cobbles', 1.0, 0.0),                         # our pavement
]


def tiled_far(c, base):
    """c: store_art.build_far()'s canvas, base its render; the street in the owner's tiles"""
    H, W = c.H, c.W
    out = base.copy()
    yy, xx = np.mgrid[0:H, 0:W]
    by = B4[yy % 4, xx % 4]
    med = float(np.median(c.L[c.m == sa.M('stone')]))
    for mat, y0, y1, name, bright, keep in FAR:
        sel = (c.m == sa.M(mat)) & (yy >= y0) & (yy < y1) & (base[..., 3] > 0)
        if not sel.any():
            continue
        ys, xs = yy[sel], xx[sel]
        L = c.L[sel]; sh = c.sh[sel]; d = by[sel]
        u, v = xs.astype(np.int64), (ys - y0).astype(np.int64)
        lv = L - med + (d - 0.5) * 0.9
        col = np.empty((len(xs), 3), np.float32)
        for var, msk in (('shadow', lv < -0.5), ('warm', lv > 0.45), ('day', (lv >= -0.5) & (lv <= 0.45))):
            if msk.any():
                col[msk] = sample(tile(name, var), u[msk], v[msk])
        k = bright * (1.0 + 0.10 * np.clip(L - med, -2.0, 2.0) + 0.11 * keep * np.clip(sh, -2.2, 1.8))
        k = np.floor(k / 0.07 + d) * 0.07
        out[sel, :3] = np.clip(col * k[:, None], 0, 255).astype(np.uint8)
    return out


def clean_like_street_life(imgs):
    """Tools/wc98/ui/street_life.py clean_far()'s copies (the parked car, the man in the road, the boy with the ball),
    done to every image in imgs; the condition of the boy's copy is read from the first"""
    side = {(0xc8, 0xa4, 0x68), (0xa6, 0x78, 0x38), (0xdc, 0xca, 0xa6)}

    def copy(x0, x1, y0, y1, dx, only_figure=False, keep=()):
        src = [i.copy() for i in imgs]
        for y in range(y0, y1):
            for x in range(x0, x1):
                c = tuple(int(v) for v in src[0][y, x, :3])
                if only_figure and (c in side or (c[0] > 190 and c[1] > 170 and c[2] > 130) or c in keep):
                    continue
                for i, s in zip(imgs, src):
                    i[y, x] = s[y, x + dx]
    copy(514, 602, 371, 390, -360); copy(514, 602, 390, 410, -240)
    copy(40, 80, 374, 390, 60); copy(40, 80, 390, 446, 120)
    copy(700, 746, 378, 390, 48, only_figure=True, keep={(0x26, 0x1d, 0x1c), (0x24, 0x36, 0x82), (0x30, 0x51, 0x9f), (0x19, 0x1f, 0x63)})
    copy(700, 746, 390, 446, -240)


def far2():
    """far2.png: the street in the owner's tiles; True if far.png is what store_art + street_life make (else nothing)"""
    old = np.asarray(Image.open(os.path.join(sa.OUT, 'far.png')).convert('RGBA'))
    c = sa.build_far()
    base = c.render()
    new = tiled_far(c, base)
    b2, n2 = base.copy(), new.copy()
    clean_like_street_life([b2, n2])
    vis = old[..., 3] > 0
    diff = int(((b2 != old).any(axis=2) & vis).sum())
    print('store_art far + street_life clean matches far.png: %s (%d pixels differ)' % (diff == 0, diff))
    if diff:
        return None
    # v0.18: the same street with the street clock moved off the BOULANGERIE sign (its pole cut the N; x 345 is right of
    # the sign and outside street_life's copies, which would duplicate it) and the Morris column's GALA in ink (white did
    # not read on the yellow poster); no other sign is crossed by the street furniture or far2s's banners
    c = sa.build_far(clock_x=345, gala_col='ink')
    b2 = c.render(); n2 = tiled_far(c, b2)
    clean_like_street_life([b2.copy(), n2])
    Image.fromarray(n2, 'RGBA').save(os.path.join(sa.OUT, 'far2.png'), optimize=True)
    # new art for the board (-pfstreet2 only): tricolour banners hanging from the lampposts, as on the owner's
    # "tricolor boulevard" background
    Image.fromarray(banners(n2), 'RGBA').save(os.path.join(sa.OUT, 'far2s.png'), optimize=True)
    return n2


def banners(img):
    out = img.copy()
    blue, white, red, ink, gold = (31, 58, 140), (236, 233, 222), (196, 38, 46), (38, 30, 28), (214, 170, 72)
    for lx in (150, 640, 1110, 1580):
        y0 = 386 - 140
        out[y0:y0 + 2, lx + 2:lx + 17, :3] = ink; out[y0:y0 + 2, lx + 2:lx + 17, 3] = 255           # the bracket
        out[y0 - 1:y0 + 3, lx + 16:lx + 18, :3] = gold; out[y0 - 1:y0 + 3, lx + 16:lx + 18, 3] = 255  # its knob
        for y in range(y0 + 2, y0 + 50):
            col = blue if y < y0 + 18 else white if y < y0 + 34 else red
            for x in range(lx + 4, lx + 16):
                k = 0.78 if x == lx + 4 else 0.86 if x == lx + 15 else 1.08 if x in (lx + 9, lx + 10) else 1.0
                k *= 0.92 if (y // 6) % 2 == 0 and x > lx + 10 else 1.0                                    # a fold in the cloth
                out[y, x, :3] = [min(255, int(v * k)) for v in col]; out[y, x, 3] = 255
        for x in range(lx + 4, lx + 16, 3):                                                             # a fringe
            out[y0 + 50, x, :3] = gold; out[y0 + 50, x, 3] = 255
    return out


def main():
    os.makedirs(PREV, exist_ok=True)
    far_new = far2()
    c = sa.build_room()
    old = np.asarray(Image.open(os.path.join(sa.OUT, 'room.png')).convert('RGBA'))
    base = c.render(D=0.55)
    vis = old[..., 3] > 0
    same = bool((base[vis] == old[vis]).all() and (base[..., 3] == old[..., 3]).all())
    print('store_art rebuild matches room.png:', same)
    if not same:
        sys.exit('room.png is not what store_art.py builds: not writing room2.png')
    new = tiled(c)
    Image.fromarray(new, 'RGBA').save(os.path.join(sa.OUT, 'room2.png'), optimize=True)
    far = np.asarray(Image.open(os.path.join(sa.OUT, 'far.png')).convert('RGBA'))
    for i, cam in enumerate((0, 960, 1920)):
        for tag, rm, fr in (('before', old, far), ('after', new, far if far_new is None else far_new)):
            scr = np.zeros((540, 960, 4), np.uint8); scr[..., 3] = 255
            f = Image.fromarray(fr).crop((cam // 2, 90, cam // 2 + 960, 540 + 90))
            im = Image.fromarray(scr); im.alpha_composite(f); im.alpha_composite(Image.fromarray(rm).crop((cam, 0, cam + 960, 540)))
            im.convert('RGB').resize((1920, 1080), Image.NEAREST).save(os.path.join(PREV, f'room_{tag}_{i}.png'))
    print('wrote room2.png and', PREV)


if __name__ == '__main__':
    main()
