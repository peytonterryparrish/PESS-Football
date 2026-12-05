"""UI2 approval candidate (-pfui2): cut the owner's second 1998 art drop into GameData/UI/c98/ui2.

    python -I Tools/ui2/build_ui2.py <Owner_1998_2nd folder> [<repo>]

What it makes (all hard pixels, nearest-neighbour only):
  bg/<name>.png      the chosen menu backgrounds at their true 640x360 pixel grid (the 4K files are exact x6 blow-ups);
                     the game draws them x3 at 1080p, x4 at 1440p
  kit/<nation>.png   the shirt, shorts and socks of each nation's kit sheet, cut out on transparency. The sheet's corner
                     logo, its "FIFA WORLD CUP FRANCE 1998" lines, its colour swatches and the big crest are left behind
                     (only the three garments are kept, by connected region)
  crest/<nation>.png each nation's crest, cut out (Italy and Nigeria have no standalone crest: theirs comes off the sheet)
  ball/white.png, ball/gold.png   two of the five 1998-style balls (IMG_2071), the logo-free ones
  frame/<plate>.png  plates from the 500 Modular Essentials pack at their true pixel size, for 9-slicing
  kit.json           the plates' 9-slice margins
  ui2.json           each nation's home colours as the sheet shows them (the game uses the mock-up only for that kit)

No pixel of the sheets' tournament text or emblem is written: the garments are taken as whole regions bounded by their
own black outline, and the regions are checked to stay clear of the sheet's top band and right-hand column.
"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage

SRC = sys.argv[1]
REPO = sys.argv[2] if len(sys.argv) > 2 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(REPO, 'GameData', 'UI', 'c98', 'ui2')

BGS = ['01_opening_day', '02_floodlight_night', '03_marseille_twilight', '05_tunnel_glow', '08_tricolor_boulevard',
       '12_bunting_square', '13_cobalt_broadcast', '15_tactics_blue', '18_world_desk', '20_rouge_locker',
       '25_france_relief', '26_tricolor_grandstand', '28_france_globe', '29_training_ground']

# the owner's kit sheets (home kits; IMG_2112 "Azuria" is not one of the 32 and is left out; Denmark's IMG_2124 is left out
# too: its sleeve and shorts chevrons are a kit maker's mark, so Denmark keeps the game's own kit picture)
KITS = {'brazil': 2113, 'scotland': 2114, 'morocco': 2115, 'norway': 2116, 'italy': 2117, 'chile': 2118, 'cameroon': 2119,
        'austria': 2120, 'france': 2121, 'south-africa': 2122, 'saudi-arabia': 2123, 'spain': 2126,
        'nigeria': 2127, 'paraguay': 2128, 'bulgaria': 2129, 'netherlands': 2130, 'belgium': 2131, 'south-korea': 2132,
        'mexico': 2133, 'germany': 2134, 'yugoslavia': 2135, 'iran': 2136, 'usa': 2137, 'england': 2138, 'colombia': 2140,
        'romania': 2141, 'tunisia': 2142, 'argentina': 2143, 'croatia': 2144, 'jamaica': 2145, 'japan': 2146}
# the standalone crests; England's (2172) is in on the owner's word, to be replaced by the owner later
CRESTS = {'germany': 2156, 'brazil': 2170, 'france': 2171, 'england': 2172, 'argentina': 2173, 'mexico': 2174, 'japan': 2175,
          'croatia': 2176, 'netherlands': 2177, 'spain': 2178, 'usa': 2179, 'colombia': 2180, 'south-africa': 2181,
          'jamaica': 2183, 'yugoslavia': 2184, 'iran': 2185, 'scotland': 2186, 'morocco': 2187, 'norway': 2188, 'chile': 2189,
          'cameroon': 2190, 'austria': 2191, 'saudi-arabia': 2193, 'denmark': 2194, 'paraguay': 2195, 'bulgaria': 2196,
          'belgium': 2197, 'south-korea': 2198, 'romania': 2199, 'tunisia': 2200}
CREST_FROM_SHEET = {'italy': 2117, 'nigeria': 2127}

# plate name -> (pixel size of the 4K export's blocks is found from the file), 9-slice margin in true pixels
FRAMES = {'portrait_window_default': 10, 'portrait_window_focused': 10, 'portrait_window_selected': 10,
          'modal_header_default': 8, 'modal_header_selected': 8, 'modal_header_alert': 8}


def nearest(im, w, h):
    return im.resize((w, h), Image.NEAREST, reducing_gap=None)


def block_size(a):
    """the 4K plates are non-integer blow-ups of small masters: the smallest frequent run length is one master pixel"""
    h, w = a.shape[:2]
    runs = []
    for y in range(0, h, max(1, h // 60)):
        r = a[y].astype(int)
        ch = np.where(np.abs(r[1:] - r[:-1]).sum(1) > 0)[0]
        runs += np.diff(ch).tolist()
    runs = np.array([r for r in runs if r > 3])
    vals, cnt = np.unique(runs, return_counts=True)
    p0 = vals[np.argmax(cnt)]
    # the frequent runs are 1x and 2x the pixel: take the smaller cluster
    small = runs[(runs >= p0 * 0.4) & (runs <= p0 * 0.6)]
    if len(small) > len(runs) * 0.2: p0 = np.median(small)
    return p0


def cutout(rgb, dark=72):
    """regions bounded by the art's dark outline: flood the background in from the border over anything not dark"""
    lum = rgb[..., 0] * 0.3 + rgb[..., 1] * 0.59 + rgb[..., 2] * 0.11
    wall = lum < dark
    open_ = ~wall
    lab, n = ndimage.label(open_)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bg = np.isin(lab, list(border))
    fg = ~bg
    flab, fn = ndimage.label(fg)
    return fg, flab, fn


def destripe(a, part, sl, kind):
    """No three-stripe trims (a maker's mark): where a garment's shoulders (shirt) or outer sides (shorts) carry thin
    parallel stripes, the gaps between them are filled with the stripe's own colour, so a run of stripes becomes one band.
    Only those zones are touched (collar, crest, number and the maker's '//' stay as drawn)."""
    ys, xs = sl
    pm = part[sl]
    h, w = pm.shape
    zone = np.zeros_like(pm)
    if kind == 'shirt':
        # the band along the shirt's upper silhouette (shoulder seams run there), clear of the collar
        top = np.where(pm.any(0), pm.argmax(0), h)
        for x in range(w):
            if 0.37 * w < x < 0.63 * w: continue
            zone[top[x]: top[x] + int(0.075 * h), x] = True
    else:
        # the bands along the shorts' outer sides, below the waistband
        for y in range(int(0.12 * h), h):
            r = np.where(pm[y])[0]
            if len(r): zone[y, r[0]: r[0] + int(0.075 * w)] = True; zone[y, r[-1] - int(0.075 * w): r[-1] + 1] = True
    sub = a[sl]
    lum = sub[..., 0] * 0.3 + sub[..., 1] * 0.59 + sub[..., 2] * 0.11
    z = part[sl] & zone & (lum >= 60)
    if z.sum() < 50: return a
    q = (sub[z] // 24)
    keys, cnt = np.unique(q[:, 0] * 10000 + q[:, 1] * 100 + q[:, 2], axis=0, return_counts=True)
    k = keys[np.argmax(cnt)]
    base = np.array([k // 10000, (k // 100) % 100, k % 100]) * 24 + 12
    far = np.abs(sub - base).sum(2) > 120
    nb = part[sl] & zone & far
    lb, nn = ndimage.label(nb)
    if nn: nb &= np.isin(lb, 1 + np.where(ndimage.sum(nb, lb, range(1, nn + 1)) >= 25)[0])   # not the cloth's own texture
    yy2, xx2 = np.mgrid[-6:7, -6:7]
    closed = ndimage.binary_closing(nb, structure=(yy2 ** 2 + xx2 ** 2) <= 37) & zone
    fill = closed & ~nb & z
    if not fill.any(): return a
    _, (iy, ix) = ndimage.distance_transform_edt(~nb, return_indices=True)
    a = a.copy(); sub2 = a[sl]
    sub2[fill] = sub[iy[fill], ix[fill]]
    a[sl] = sub2
    return a


def save(im, *path, pal=False):
    p = os.path.join(OUT, *path)
    if pal: im = im.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)   # 256 colours, hard alpha kept
    os.makedirs(os.path.dirname(p), exist_ok=True)
    im.save(p, optimize=True)
    return p


def main():
    rep = []
    # ---- backgrounds: the true grid
    for b in BGS:
        im = Image.open(os.path.join(SRC, 'France98_30_Arcade_Menu_Backgrounds_4K', 'backgrounds_4K', b + '.png')).convert('RGB')
        assert im.size == (3840, 2160)
        save(nearest(im, 640, 360), 'bg', b + '.png')
    rep.append('%d backgrounds' % len(BGS))

    # ---- kits
    meta = {}
    nations = {n['id']: n for n in json.load(open(os.path.join(REPO, 'GameData', 'Nations', 'nations.json'), encoding='utf-8'))['items']}
    for nat, num in KITS.items():
        im = Image.open(os.path.join(SRC, 'IMG_%d.PNG' % num)).convert('RGB')
        a = np.asarray(im).astype(int)
        H, W = a.shape[:2]
        fg, lab, n = cutout(a)
        keep = np.zeros_like(fg)
        for i, sl in enumerate(ndimage.find_objects(lab), 1):
            ys, xs = sl
            area = (lab[sl] == i).sum()
            cy, cx = (ys.start + ys.stop) / 2 / H, (xs.start + xs.stop) / 2 / W
            # the garments: big regions in the left two thirds, below the logo band
            # (the second sock sits further right, under the crest's column: below the crest it is safe)
            if area > 2500 and (cx < 0.60 or (cy > 0.58 and cx < 0.76)) and cy > 0.16 and ys.start > H * 0.03:
                keep |= lab == i
                if area > 20000 and cy < 0.5: a = destripe(a, lab == i, sl, 'shirt')
                elif area > 20000 and cx < 0.5: a = destripe(a, lab == i, sl, 'shorts')
        # the tournament text band (top) and the right column (crest, captions) must be untouched
        assert not keep[: int(H * 0.035)].any(), nat
        assert not keep[:, int(W * 0.80):].any(), nat
        ys, xs = np.where(keep)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        rgba = np.dstack([a, np.where(keep, 255, 0)]).astype(np.uint8)[y0:y1, x0:x1]
        out = Image.fromarray(rgba, 'RGBA')
        # one master at 2/3 of the sheet: the game takes it down to the size on screen, nearest pixel
        out = nearest(out, round(out.width * 2 / 3), round(out.height * 2 / 3))
        save(out, 'kit', nat + '.png', pal=True)
        k = nations[nat]['kits']['home']
        meta[nat] = {'shirt': k['shirt'], 'trim': k['trim'], 'shorts': k['shorts'], 'socks': k['socks'], 'pattern': k.get('pattern', 'solid'), 'sheet': 'IMG_%d' % num}
    rep.append('%d kits' % len(KITS))

    # ---- crests
    def crest_from(rgb, region=None):
        fg, lab, n = cutout(rgb)
        H, W = fg.shape
        keep = np.zeros_like(fg)
        for i, sl in enumerate(ndimage.find_objects(lab), 1):
            ys, xs = sl
            cy, cx = (ys.start + ys.stop) / 2 / H, (xs.start + xs.stop) / 2 / W
            area = (lab[sl] == i).sum()
            if region is None:
                if area > 400: keep |= lab == i
            elif region[0] < cx < region[1] and region[2] < cy < region[3] and area > 150:
                keep |= lab == i
        ys, xs = np.where(keep)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        rgba = np.dstack([rgb, np.where(keep, 255, 0)]).astype(np.uint8)[y0:y1, x0:x1]
        im = Image.fromarray(rgba, 'RGBA')
        s = 256 / max(im.size)
        return nearest(im, max(1, round(im.width * s)), max(1, round(im.height * s)))

    for nat, num in CRESTS.items():
        im = Image.open(os.path.join(SRC, 'IMG_%d.PNG' % num))
        if im.mode == 'RGBA':     # transparent ones: flatten on white first (the outline still bounds them)
            bgw = Image.new('RGBA', im.size, (255, 255, 255, 255)); bgw.alpha_composite(im); im = bgw
        save(crest_from(np.asarray(im.convert('RGB')).astype(int)), 'crest', nat + '.png', pal=True)
    for nat, num in CREST_FROM_SHEET.items():
        a = np.asarray(Image.open(os.path.join(SRC, 'IMG_%d.PNG' % num)).convert('RGB')).astype(int)
        save(crest_from(a, (0.62, 0.97, 0.08, 0.60)), 'crest', nat + '.png', pal=True)
    rep.append('%d crests' % (len(CRESTS) + len(CREST_FROM_SHEET)))

    # ---- balls (IMG_2071): the plain one under the row, and the gold one; the first ball carries the tournament emblem: never
    sheet = Image.open(os.path.join(SRC, 'IMG_2071.JPG')).convert('RGB')
    for name, (cx, cy, r) in {'white': (1374, 1134, 268), 'gold': (2432, 454, 256)}.items():
        box = sheet.crop((cx - r - 8, cy - r - 8, cx + r + 8, cy + r + 8))
        a = np.asarray(box).astype(int)
        # the ball: the disc where the picture is brighter than the navy board; fit the disc from that
        lum = a[..., 0] * 0.3 + a[..., 1] * 0.59 + a[..., 2] * 0.11
        m = lum > 70
        m = ndimage.binary_fill_holes(ndimage.binary_opening(m, iterations=2))
        lab, n = ndimage.label(m)
        sizes = ndimage.sum(m, lab, range(1, n + 1))
        m = lab == (1 + int(np.argmax(sizes)))
        ys, xs = np.where(m)
        ccx, ccy = xs.mean(), ys.mean()
        rr = np.sqrt(m.sum() / np.pi) - 2
        yy, xx = np.mgrid[: a.shape[0], : a.shape[1]]
        disc = (xx - ccx) ** 2 + (yy - ccy) ** 2 <= rr * rr
        rgba = np.dstack([a, np.where(disc, 255, 0)]).astype(np.uint8)
        im = Image.fromarray(rgba, 'RGBA').crop((int(ccx - rr), int(ccy - rr), int(ccx + rr) + 1, int(ccy + rr) + 1))
        save(nearest(im, 192, 192), 'ball', name + '.png')
    rep.append('2 balls')

    # ---- plates at their true pixel size
    kitj = {}
    fam = {}
    for f, m in FRAMES.items():
        im = Image.open(os.path.join(SRC, 'France98_500_Modular_Essentials', '01_essentials', 'blank_states', f + '.png')).convert('RGBA')
        a = np.asarray(im)
        base = f.rsplit('_', 1)[0]     # every state of a plate shares the default's pixel (FRAMES lists the default first)
        p = fam.setdefault(base, block_size(a[..., :3]))
        w, h = round(im.width / p), round(im.height / p)
        save(nearest(im, w, h), 'frame', f + '.png')
        kitj['GameData/UI/c98/ui2/frame/%s.png#n' % f] = {'m': [m, m, m, m]}   # '#n': drawn with hard pixels
        rep.append('  %s %dx%d (block %.2f)' % (f, w, h, p))

    json.dump({'kits': meta}, open(os.path.join(OUT, 'ui2.json'), 'w', encoding='utf-8'), indent=1)
    json.dump(kitj, open(os.path.join(OUT, 'kit.json'), 'w', encoding='utf-8'), indent=1)
    print('\n'.join(rep))


main()
