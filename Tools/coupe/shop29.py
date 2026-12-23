# v0.29 shop29: the card shop out of the owner's photoreal pack (ArtSource/Packs/OWNER_1222, never committed) -> GameData/UI/store29 (never committed).
# The room keeps the world of GameData/UI/store/store.json: 2880 x 540 shop pixels; design px = 2 a shop pixel; the picture is made at 4/3 of that (one to one at 1440p).
# Run: python Tools/coupe/shop29.py [room|people|packs|street]   (nothing = all)
import os, sys, glob, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageEnhance, ImageOps
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = R + '/ArtSource/Packs/OWNER_1222/Coupe 98/02_Source_Images/photoreal_sources/'; OUT = R + '/GameData/UI/store29/Images/'   # (a path with /Images/ is drawn smooth, with mips)
os.makedirs(OUT, exist_ok=True)
Z = 4 / 3; W, H = 7680, 1440
q = lambda v: int(round(v * Z))
_sh = {}
def sheet(n):
    if n not in _sh:
        a = np.asarray(Image.open(SRC + 'sheets/' + n + '.png').convert('RGB')).astype(np.float32); r, g, b = a[..., 0], a[..., 1], a[..., 2]
        m = np.minimum(r, b) - g; al = 1 - np.clip((m - 60) / 130, 0, 1)
        im = Image.fromarray((al * 255).astype(np.uint8)); band = np.asarray(im.filter(ImageFilter.MinFilter(7))) < 250
        al = np.asarray(im.filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(.7))).astype(np.float32) / 255 * (al > 0)
        lim = g + 14                                             # near the edge no pixel is pinker than this
        r = np.where(band, np.minimum(r, np.maximum(lim, r - np.maximum(m, 0))), r); b = np.where(band, np.minimum(b, np.maximum(lim, b - np.maximum(m, 0))), b)
        _sh[n] = Image.fromarray(np.dstack([r, g, b, al * 255]).clip(0, 255).astype(np.uint8), 'RGBA')
    return _sh[n]
def item(n, i, cols=5, rows=4):
    s = sheet(n); cw, ch = s.width / cols, s.height / rows; c = s.crop((int(i % cols * cw), int(i // cols * ch), int((i % cols + 1) * cw), int((i // cols + 1) * ch)))
    bb = c.getchannel('A').point(lambda v: 255 if v > 40 else 0).getbbox(); return c.crop(bb)
def quad(n, pts, size, k=1.056):   # a slanted face laid flat: TL TR BR BL in the coordinates I read off the sheet
    src = Image.open(SRC + 'sheets/' + n + '.png').convert('RGB'); (w, h) = size; d = [(0, 0), (w, 0), (w, h), (0, h)]; A = []; B = []
    for (x, y), (u, v) in zip(d, [(a * k, b * k) for a, b in pts]): A += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]; B += [u, v]
    a = np.asarray(src.transform(size, Image.PERSPECTIVE, np.linalg.solve(np.array(A, float), np.array(B, float)), Image.BICUBIC)).astype(np.float32); pk = np.minimum(a[..., 0], a[..., 2]) - a[..., 1]; m = np.asarray(Image.fromarray((pk > 14).astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(3))) > 0
    a[m] = np.minimum(a[m], a[m].min(1, keepdims=True)) * np.array([1.0, .62, .38]) * .7; return Image.fromarray(a.clip(0, 255).astype(np.uint8))   # no pink left at a face's edge
def tint(im, rgb, sat=1.):
    a = np.asarray(im.convert('RGB')).astype(np.float32); l = a.mean(2, keepdims=True); a = l + (a - l) * sat; o = Image.fromarray((a * np.array(rgb, np.float32)).clip(0, 255).astype(np.uint8)); 
    if im.mode == 'RGBA': o.putalpha(im.getchannel('A'))
    return o
def tile(t, w, h, flip=True):
    o = Image.new('RGB', (w, h)); ys = 0; j = 0
    while ys < h:
        xs = 0; i = 0
        while xs < w: o.paste(ImageOps.mirror(t) if flip and (i + j) % 2 else t, (xs, ys)); xs += t.width; i += 1
        ys += t.height; j += 1
    return o
def fnt(n, s): return ImageFont.truetype('C:/Windows/Fonts/' + n + '.ttf', s)

room = None
def shade(box, a, blur=0, col=(12, 6, 2)):
    m = Image.new('L', room.size, 0) if blur > 200 else None; x0, y0, x1, y1 = [q(v) for v in box]; p = q(blur) * 3 + 2
    l = Image.new('L', (x1 - x0 + 2 * p, y1 - y0 + 2 * p), 0); ImageDraw.Draw(l).rectangle((p, p, p + x1 - x0, p + y1 - y0), fill=int(a * 255))
    if blur: l = l.filter(ImageFilter.GaussianBlur(q(blur)))
    room.paste(col, (x0 - p, y0 - p), l)
def lay(im, x, y, w=None, h=None):
    if w: im = im.resize((q(x + w) - q(x), q(y + h) - q(y)), Image.LANCZOS)
    room.paste(im, (q(x), q(y)), im if im.mode == 'RGBA' else None)
def put(im, cx, by, h, sh=.55, light=1.):   # stands on by, its middle at cx, h design px tall
    w = im.width * h / im.height; im = im.resize((max(1, q(w)), max(1, q(h))), Image.LANCZOS)
    if light != 1.: im = tint(im, (light, light * .97, light * .92))
    if sh:
        l = Image.new('L', (q(w * 1.3), q(26)), 0); ImageDraw.Draw(l).ellipse((q(w * .12), q(7), q(w * 1.18), q(19)), fill=int(sh * 255)); l = l.filter(ImageFilter.GaussianBlur(q(4))); room.paste((10, 5, 2), (q(cx - w * .65), q(by - 15)), l)
    room.paste(im, (q(cx - w / 2), q(by - h)), im)
def wood(w, h, vert=False, lum=1.):
    t = quad('build_walls', [(112, 90), (172, 104), (172, 310), (112, 297)], (180, 600), 1.0)   # one clean panel of oak
    t = t.crop((8, 30, 172, 570)); t = ImageOps.exif_transpose(t)
    if not vert: t = t.rotate(90, expand=True)
    t = tile(t.resize((t.width * 3 // 2, t.height * 3 // 2), Image.LANCZOS), q(w) + 1, q(h) + 1); return tint(t, (lum * .92, lum * .80, lum * .66))
def plank(x, y, w, h, lum=1., vert=False):   # a board with a lit top edge and a dark foot
    lay(wood(w, h, vert, lum), x, y); d = ImageDraw.Draw(room, 'RGBA'); d.line((q(x), q(y), q(x + w), q(y)), fill=(255, 220, 170, 90), width=2); d.line((q(x), q(y + h), q(x + w), q(y + h)), fill=(0, 0, 0, 150), width=2)
    if vert: d.line((q(x), q(y), q(x), q(y + h)), fill=(255, 220, 170, 60), width=2); d.line((q(x + w), q(y), q(x + w), q(y + h)), fill=(0, 0, 0, 150), width=2)
def sign(txt, x, y, w, h, bg, fg, size, sub=None):
    shade((x + 4, y + 6, x + w + 4, y + h + 6), .6, 5); plank(x, y, w, h, .62); im = Image.new('RGB', (q(w - 16), q(h - 14)), bg); g = np.asarray(im).astype(np.float32); g *= np.linspace(1.25, .75, g.shape[0])[:, None, None]; im = Image.fromarray(g.clip(0, 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    f = fnt('georgiab', q(size)); c = (im.width / 2, im.height / 2 - (q(9) if sub else 0)); d.text((c[0] + 2, c[1] + 3), txt, font=f, fill=(0, 0, 0), anchor='mm'); d.text(c, txt, font=f, fill=fg, anchor='mm')
    if sub: d.text((c[0], im.height - q(13)), sub, font=fnt('georgia', q(14)), fill=fg, anchor='mm')
    d.rectangle((4, 4, im.width - 5, im.height - 5), outline=fg, width=2); lay(im, x + 8, y + 7)

def make_room():
    global room; random.seed(98); rnd = random.Random(5)
    room = Image.new('RGB', (W, H))
    # ---- the wall: a damask paper over oak panelling
    pap = quad('build_walls', [(556, 74), (826, 131), (824, 270), (557, 212)], (540, 290), 1.0).crop((10, 6, 530, 284)); pap = tint(pap, (.95, .86, .70), .85)
    lay(tile(pap.resize((520, 278)), W, q(620), False), 0, 90)
    pan = quad('build_walls', [(87, 66), (360, 122), (358, 404), (88, 340)], (560, 420), 1.0); lay(tile(pan.resize((q(300), q(226)), Image.LANCZOS), W, q(226)), 0, 580); shade((0, 580, 5760, 806), .30)
    plank(0, 566, 5760, 20, .8); shade((0, 588, 5760, 598), .5, 5); plank(0, 782, 5760, 24, .62)
    # ---- the ceiling and its beams
    lay(wood(5760, 92, False, .34), 0, 0)
    for x in range(-40, 5800, 330): plank(x, 0, 74, 88, .42, True); shade((x + 74, 0, x + 104, 88), .5, 8)
    plank(0, 84, 5760, 26, .55); shade((0, 110, 5760, 140), .65, 12)
    # ---- the floor: walnut boards running along the shop, wider toward us
    f = quad('build_floors', [(465.6, 81), (870, 200), (702, 352), (290, 200)], (640, 640), 1.0) if 0 else quad('build_floors', [(233, 86), (433, 201), (233, 340), (35, 208)], (640, 640), 1.0)
    f = f.crop((14, 14, 626, 626)); lo = np.asarray(f.resize((9, 9), Image.BOX).filter(ImageFilter.GaussianBlur(1.2)).resize(f.size, Image.BICUBIC)).astype(np.float32); f = Image.fromarray((np.asarray(f) / lo * lo.mean((0, 1))).clip(0, 255).astype(np.uint8)); f = f.rotate(90) if 1 else f; f2 = ImageOps.mirror(f); st = Image.new('RGB', (f.width * 4, f.height * 2))
    for i in range(8): st.paste([f, f2, ImageOps.flip(f), ImageOps.flip(f2)][(i * 3 + i // 4) % 4], (i % 4 * f.width, i // 4 * f.height))
    s = np.asarray(st).astype(np.float32); y = np.arange(q(804), H); t = (y - q(804)) / (H - q(804)); v = (np.power(t, .62) * 1150).astype(int) % s.shape[0]; u = (np.arange(W) * .92).astype(int) % s.shape[1]
    fl = s[v][:, u]; fl *= np.array([.66, .52, .40]) * (0.74 + .42 * t[:, None, None]); room.paste(Image.fromarray(fl.clip(0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6)), (0, q(804))); shade((0, 800, 5760, 818), .75, 9)
    # ---- the door and the two windows (cut through at the end)
    holes = [(66, 376, 246, 626), (52, 296, 152, 350), (160, 296, 262, 350), (316, 224, 468, 300), (476, 224, 622, 300), (632, 224, 778, 300), (786, 224, 932, 300), (316, 310, 620, 728), (632, 310, 932, 728), (2404, 224, 2538, 352), (2548, 224, 2680, 352), (2404, 362, 2538, 498), (2548, 362, 2680, 498), (2404, 508, 2538, 654), (2548, 508, 2680, 654)]
    shade((30, 280, 290, 800), .6, 14); plank(36, 280, 242, 524, .85, True); lay(pan.resize((q(196), q(146))), 58, 646); shade((58, 646, 254, 792), .12)
    shade((292, 200, 958, 764), .6, 14); plank(296, 204, 656, 546, .9); plank(284, 740, 680, 30, 1.05); shade((290, 770, 956, 790), .6, 7)
    shade((2380, 200, 2706, 690), .6, 14); plank(2386, 206, 312, 470, .9); plank(2372, 660, 340, 26, 1.05); shade((2380, 686, 2706, 704), .6, 7)
    b = Image.new('RGBA', (q(40), q(14)), (0, 0, 0, 0)); ImageDraw.Draw(b).rounded_rectangle((0, 0, q(40) - 1, q(14) - 1), 6, fill=(190, 150, 70, 255)); lay(b, 250 - 14, 520)
    # ---- the pack shelf: 950 .. 2320
    shade((940, 120, 2340, 800), .7, 18); lay(wood(1370, 670, False, .40), 950, 130)
    plank(944, 118, 1382, 22, .95); sign('PAQUETS  \u00b7  IMAGES  \u00b7  ALBUMS  \u00b7  POCHETTES', 1240, 142, 790, 48, (92, 18, 24), (236, 200, 120), 22)
    goods = [('shop_cards', i) for i in (1, 2, 5, 6, 11, 16, 17, 18, 3)] + [('shop_decor', i) for i in (2, 3, 9, 10, 18)] + [('packs_products', i) for i in (0, 1, 4, 5, 6, 7)] + [('shop_display', 13), ('shop_furniture', 17)]
    def row(x0, x1, by, h, seed, skip=()):
        r2 = random.Random(seed); x = x0; last = None
        while True:
            g = r2.choice(goods); 
            if g == last: continue
            last = g; im = item(*g); hh = h * r2.uniform(.78, 1.) * (.72 if g in (('shop_cards', 5), ('shop_cards', 3)) else 1); ww = im.width * hh / im.height
            if ww > 128: hh *= 128 / ww; ww = 128
            if x + ww > x1: break
            put(im, x + ww / 2, by, hh, .7, .86); x += ww + r2.uniform(4, 13)
    for by, sd in ((304, 1), (398, 8)): row(976, 2300, by, 88, sd); plank(958, by - 2, 1354, 12, .95); shade((958, by + 10, 2312, by + 26), .6, 6)
    cols = [(24, 74, 44), (30, 56, 108), (128, 90, 26), (30, 24, 40), (92, 18, 36)]
    for i in range(5):
        cx = 1094 + i * 268; x0, x1 = cx - 112, cx + 112; n = np.zeros((q(228), q(224), 3), np.float32); yy, xx = np.mgrid[0:n.shape[0], 0:n.shape[1]]; r = np.hypot((xx - n.shape[1] / 2) / n.shape[1] * 1.5, (yy - n.shape[0] * .30) / n.shape[0]); fold = .92 + .08 * np.sin(xx / q(9))
        n[:] = (np.array(cols[i]) * (1.75 * np.exp(-(r * 1.7) ** 2) + .22)[..., None]) * fold[..., None]; lay(Image.fromarray(n.clip(0, 255).astype(np.uint8)), x0, 416); shade((x0, 416, x1, 428), .7, 7); shade((x0, 416, x0 + 8, 644), .6, 6); shade((x1 - 8, 416, x1, 644), .6, 6)
        plank(x0 - 24, 410, 24, 236, .95, True); plank(x1, 410, 24, 236, .95, True)
        lp = item('shop_decor', 12); put(lp.crop((0, int(lp.height * .5), lp.width, lp.height)), cx, 440, 32, 0)
    plank(950, 644, 1370, 22, 1.08); shade((950, 666, 2320, 682), .65, 7)
    dr = quad('shop_furniture', [(160, 1372), (355, 1330), (355, 1448), (160, 1494)], (560, 340))
    for i in range(5): lay(dr, 962 + i * 270, 676, 262, 116); shade((962 + i * 270, 676, 1224 + i * 270, 792), .22)
    # ---- the 32 nations
    shade((2764, 120, 3676, 800), .7, 18); lay(wood(894, 640, False, .55), 2772, 126); felt = np.random.RandomState(3).normal(0, 5, (q(556), q(846), 3)); yy = np.linspace(1.35, .8, felt.shape[0])[:, None, None]; felt = (np.array([18, 30, 58]) + felt) * yy
    lay(Image.fromarray(felt.clip(0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.8)), 2796, 190)
    for x0, x1 in ((2796, 2806), (3632, 3642)): shade((x0, 190, x1, 746), .6, 7)
    for k in range(4): plank(2796, 326 + k * 136, 846, 10, 1.05); shade((2796, 336 + k * 136, 3642, 348 + k * 136), .6, 6)
    plank(2764, 118, 910, 18, .95); sign('LES 32 NATIONS', 2990, 132, 460, 56, (18, 34, 84), (240, 208, 130), 32); plank(2764, 742, 910, 22, 1.05); lay(wood(894, 44, False, .5), 2772, 764); shade((2772, 764, 3666, 780), .6, 7)
    # ---- the corner by the papers: 3690 .. 4700
    clock = item('shop_decor', 4); shade((3712, 176, 3800, 262), .6, 9); put(clock, 3750, 262, 104, 0)
    pen = item('shop_decor', 6); shade((3712, 300, 3778, 410), .4, 8); put(pen, 3746, 420, 140, 0)
    peg = quad('shop_display', [(1888, 128), (2093, 68), (2091, 290), (1890, 358)], (760, 640)); shade((3850, 150, 4180, 420), .7, 12); plank(3842, 142, 336, 276, .8); lay(peg, 3854, 154, 312, 252)
    cab = quad('shop_display', [(566, 552), (800, 480), (798, 700), (566, 780)], (760, 620)); shade((4224, 150, 4540, 416), .7, 12); plank(4216, 142, 330, 276, .8); lay(cab, 4228, 154, 306, 252)
    fr = item('shop_decor', 18); plank(3842, 540, 330, 14, 1.05); shade((3842, 554, 4172, 566), .6, 6); put(fr, 3910, 541, 88); put(item('shop_decor', 9), 4022, 541, 96); put(item('shop_decor', 10), 4120, 541, 84)
    bk = item('shop_display', 2); put(bk, 4530, 818, 372, .7, .95)
    put(item('shop_furniture', 4), 3990, 822, 262, .7, .95); put(item('shop_furniture', 15), 4180, 818, 236, .7, .95)
    # ---- behind the counter: 4730 .. 5590, and the back room's door
    shade((4714, 120, 5600, 800), .7, 18); lay(wood(870, 670, False, .44), 4726, 130); plank(4718, 118, 886, 20, .95); sign('LE COIN DES CARTES', 4850, 134, 620, 74, (92, 18, 24), (240, 204, 124), 36, 'CHEZ MARCEL  \u00b7  CARTES  \u00b7  IMAGES  \u00b7  DEPUIS 1962')
    for by, x0, sd in ((316, 4960, 21), (416, 4960, 34), (516, 4960, 47)): row(x0 + 10, 5580, by, 90, sd); plank(4950, by - 2, 640, 12, .95); shade((4950, by + 10, 5590, by + 26), .6, 6)
    plank(4936, 210, 16, 590, .8, True)
    d3 = quad('shop_furniture', [(160, 1372), (355, 1330), (355, 1542), (160, 1602)], (560, 560)); lay(d3, 4956, 540, 210, 200); lay(d3, 5166, 540, 210, 200); lay(d3, 5376, 540, 210, 200); shade((4956, 540, 5590, 740), .35)
    plank(4738, 392, 200, 16, 1.0); shade((4738, 408, 4938, 420), .6, 6)
    tv = item('shop_decor', 8); tv = tv.crop((int(tv.width * .06), 0, int(tv.width * .92), int(tv.height * .79))); put(tv, 4838, 396, 176, .6)
    shade((5606, 300, 5760, 800), .6, 12); plank(5606, 300, 154, 504, .85, True); lay(Image.new('RGB', (8, 8), (16, 10, 8)), 5628, 326, 132, 478); g = Image.new('L', (q(132), q(478)), 0); ImageDraw.Draw(g).ellipse((q(20), q(120), q(170), q(560)), fill=70); room.paste((190, 120, 50), (q(5628), q(326)), g.filter(ImageFilter.GaussianBlur(q(34))))
    # ---- the neon, a pennant, two pictures
    put(pen, 2354, 330, 120, 0) if 0 else None
    return holes
def light(holes):
    global room
    a = np.asarray(room).astype(np.float32) / 255; yy, xx = np.mgrid[0:H:8, 0:W:8].astype(np.float32); x, y = xx / Z, yy / Z; L = np.zeros(x.shape + (3,), np.float32) + np.array([.50, .47, .46])
    warm = np.array([1.00, .74, .44])
    for lx in LAMPS: L += .62 * np.exp(-(((x - lx) / 270) ** 2 + ((y - 330) / 300) ** 2))[..., None] * warm + .34 * np.exp(-(((x - lx) / 230) ** 2 + ((y - 930) / 90) ** 2))[..., None] * warm
    day = np.array([.80, .92, 1.08])   # the street's light falling in on the floor
    for cx, w in ((640, 330), (2560, 180)): s = np.clip((y - 800) / 280, 0, 1); L += .62 * (np.exp(-(((x - cx - s * 150) / w) ** 4)) * (y > 806) * (1 - .55 * s))[..., None] * day
    L = np.asarray([np.asarray(Image.fromarray(L[..., c]).resize((W, H), Image.BILINEAR)) for c in range(3)]).transpose(1, 2, 0)
    a = a * L; bright = np.clip(a - .72, 0, 1); bl = Image.fromarray((bright * 255).clip(0, 255).astype(np.uint8)).resize((W // 4, H // 4)).filter(ImageFilter.GaussianBlur(10)).resize((W, H)); a += np.asarray(bl) / 255 * .8
    a = a / (1 + .20 * a) * 1.30; a = np.clip(a, 0, 1); a = a * a * (3 - 2 * a) * .35 + a * .65
    room = Image.fromarray((a * 255).clip(0, 255).astype(np.uint8))
    t = room.crop((6390, 462, 6434, 492)).filter(ImageFilter.MedianFilter(9)).filter(ImageFilter.GaussianBlur(2)); m = Image.new('L', (44, 30), 0); ImageDraw.Draw(m).polygon([(6, 5), (38, 11), (38, 23), (6, 17)], fill=255); room.paste(t, (6390, 462), m.filter(ImageFilter.GaussianBlur(1)))   # the set carries no name
    al = Image.new('L', (W, H), 255); d = ImageDraw.Draw(al)
    for h in holes: d.rectangle([q(v) for v in h], fill=26)   # a little of the glass stays
    glass = Image.new('RGB', (W, H), (226, 236, 244)); m = al.point(lambda v: 255 if v < 200 else 0); room.paste(glass, (0, 0), m); d2 = ImageDraw.Draw(room)
    for h in holes: d2.rectangle([q(v) for v in h], outline=(40, 24, 12), width=3)
    room.putalpha(al.filter(ImageFilter.GaussianBlur(.6)))
LAMPS = [640, 1280, 1980, 3000, 3440, 4040, 4420, 5010, 5420]
def do_room():
    h = make_room(); light(h); room.save(OUT + 'room29.png', compress_level=3)
    # the counter by itself: it stands before the shopkeeper
    c = Image.new('RGB', (q(1060), q(210))); global_room = room
    cn = quad('shop_furniture', [(944, 190), (1278, 105), (1268, 288), (944, 330)], (1100, 420)) if 0 else quad('shop_furniture', [(1012, 206), (1262, 136), (1262, 292), (1012, 368)], (900, 420))
    globals()['room'] = Image.new('RGB', (q(1060), q(210)))
    for i in range(3): lay(cn, i * 353, 22, 354, 172)
    plank(0, 0, 1060, 24, 1.25); shade((0, 24, 1060, 40), .7, 7); plank(0, 188, 1060, 20, .7); r = globals()['room']; a = np.asarray(r).astype(np.float32); x = np.arange(r.width) / Z; g = .62 + .46 * (np.exp(-((x - 290) / 230) ** 2) + np.exp(-((x - 700) / 230) ** 2)); a *= g[None, :, None] * np.linspace(1.12, .72, r.height)[:, None, None] * np.array([1.05, .93, .80]); Image.fromarray(a.clip(0, 255).astype(np.uint8)).save(OUT + 'counter29.png'); globals()['room'] = global_room
def prop(name, im, h, k=(1., .93, .82), s=Z):
    im = tint(im.resize((max(1, round(im.width * h * s / im.height)), round(h * s)), Image.LANCZOS), k); im.save(OUT + name + '.png'); print(name, im.size)
def do_people():
    global room
    y, x = np.mgrid[0:256, 0:256]; d = np.clip(1 - np.hypot(x - 127.5, y - 127.5) / 127.5, 0, 1); Image.fromarray(np.dstack([np.full((256, 256, 3), 255), d * d * (3 - 2 * d) * 255]).astype(np.uint8), 'RGBA').save(OUT + 'glow.png'); Image.fromarray(np.repeat((d * d * (3 - 2 * d) * 255)[..., None], 3, 2).astype(np.uint8)).save(OUT + 'glow_add.png')
    y, x = np.mgrid[0:512, 0:512] / 512.; e = lambda v: np.clip(v / .16, 0, 1) * np.clip((1 - v) / .16, 0, 1); u = (x - y * .38) / .62; a = e(u) * (1 - y) ** .8 * np.clip(y / .12, 0, 1) * (.72 + .28 * np.sin(u * 21) ** 2); Image.fromarray(np.repeat((a * 255)[..., None], 3, 2).clip(0, 255).astype(np.uint8)).save(OUT + 'ray.png')   # added light: black is nothing
    keep = room; room = Image.new('RGB', (q(220), q(356))); lay(wood(220, 356, True, .8), 0, 0); v = np.zeros((q(316), q(196), 3), np.float32); yy, xx = np.mgrid[0:v.shape[0], 0:v.shape[1]]; v[:] = np.array([150, 22, 38]) * ((.9 + .1 * np.sin(xx / q(8))) * (1.25 - .7 * np.hypot(xx / v.shape[1] - .5, yy / v.shape[0] - .4)))[..., None]
    lay(Image.fromarray(v.clip(0, 255).astype(np.uint8)), 12, 12); shade((12, 12, 208, 22), .6, 6); shade((12, 12, 20, 328), .5, 5); ImageDraw.Draw(room).text((q(110), q(38)), 'PROMO', font=fnt('georgiab', q(34)), fill=(255, 214, 110), anchor='mm'); room.save(OUT + 'stand.png'); room = keep
    for n, sh, i, c, r, h in (('till', 'shop_furniture', 3, 5, 4, 140), ('lamp', 'shop_decor', 12, 5, 4, 210), ('desk', 'shop_decor', 11, 5, 4, 118), ('neon', 'shop_decor', 19, 5, 4, 110), ('plant', 'shop_decor', 13, 5, 4, 520), ('cat', 'shop_decor', 17, 5, 4, 96), ('bin', 'shop_display', 12, 5, 4, 360), ('spin', 'shop_furniture', 11, 5, 4, 520), ('pyramid', 'shop_display', 9, 5, 4, 90), ('cup', 'shop_decor', 16, 5, 4, 34), ('cards', 'shop_cards', 1, 5, 4, 84),
                              ('p_reader', 'shop_people_poses', 3, 4, 3, 318), ('p_kids', 'shop_people_poses', 4, 4, 3, 300), ('p_boy', 'shop_people_poses', 1, 4, 3, 268), ('p_floor', 'shop_people_poses', 11, 4, 3, 214), ('p_box', 'shop_people_poses', 10, 4, 3, 372), ('p_tourist', 'shop_people', 7, 4, 2, 376), ('s_collector', 'shop_people', 4, 4, 2, 376), ('s_elderly_woman', 'shop_people', 6, 4, 2, 346), ('s_girl_backpack', 'shop_people', 3, 4, 2, 346), ('s_young_boy', 'shop_people', 5, 4, 2, 268), ('p_lady', 'shop_people', 1, 4, 2, 366)):
        prop(n, item(sh, i, c, r), h)
    k = item('shop_people', 0, 4, 2); prop('keeper', k.crop((0, 0, k.width, int(k.height * .61))), 226)
    L = item('shop_decor', 8)
    for n, h in (('collector', 378), ('elderly_woman', 346), ('girl_backpack', 344), ('young_boy', 268)):
        g = Image.open(SRC + 'walk/' + n + '-walk-right.gif'); F = []
        for i in range(g.n_frames): g.seek(i); F.append(g.convert('RGBA'))
        bb = [min(b[0] for b in map(Image.Image.getbbox, F)), min(b[1] for b in map(Image.Image.getbbox, F)), max(b[2] for b in map(Image.Image.getbbox, F)), max(b[3] for b in map(Image.Image.getbbox, F))]; hh = round(h * Z); ww = round((bb[2] - bb[0]) * hh / (bb[3] - bb[1])); o = Image.new('RGBA', (ww * len(F), hh))
        for i, f in enumerate(F): o.paste(tint(f.crop(bb).resize((ww, hh), Image.LANCZOS), (1., .93, .82)), (i * ww, 0))
        o.save(OUT + 'w_' + n + '.png'); print(n, o.size, len(F))
N1 = 'brazil scotland morocco norway italy chile austria cameroon france south-africa saudi-arabia denmark nigeria paraguay spain bulgaria'.split(); N2 = 'netherlands belgium south-korea mexico germany usa yugoslavia iran romania england colombia tunisia argentina jamaica croatia japan'.split()
def save_pack(name, im, small=None):   # im 420 x 600
    for s, (w, h) in {'open': (420, 600), 'shelf': (187, 261), 'wall': (117, 165), 'list': (49, 69)}.items(): os.makedirs(OUT + 'packs/' + s, exist_ok=True); (small if small and s in ('wall', 'list') else im).resize((w, h), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 60, 0) if s != 'open' else ImageFilter.UnsharpMask(1, 1, 0)).save(OUT + f'packs/{s}/{name}.png')
    r = random.Random(name); a = np.asarray(im).copy(); e = [int(58 + 5 * np.sin(x / 23) + r.uniform(-3, 3)) for x in range(420)]; t = a.copy(); b = a.copy()
    for x in range(420): t[e[x]:, x, 3] = 0; b[:e[x], x, 3] = 0; t[max(0, e[x] - 3):e[x], x, :3] = 245; b[e[x]:e[x] + 3, x, :3] = 245
    for s, v in (('open_top', t), ('open_body', b)): os.makedirs(OUT + 'packs/' + s, exist_ok=True); Image.fromarray(v).save(OUT + f'packs/{s}/{name}.png')
def label(d, txt, x0, y0, x1, y1, fill, ink, f='georgiab', var=None):
    d.rounded_rectangle((x0, y0, x1, y1), 8, fill=fill, outline=(214, 172, 84), width=3); s = int((y1 - y0) * (.84 if var else .62))
    def g(z):
        o = fnt(f, z)
        if var: o.set_variation_by_name(var)
        return o
    while g(s).getlength(txt) > x1 - x0 - 24: s -= 1
    d.text(((x0 + x1) / 2, (y0 + y1) / 2), txt, font=g(s), fill=ink, anchor='mm')
def fit(im):
    o = Image.new('RGBA', (420, 600)); k = min(412 / im.width, 592 / im.height); i = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS); o.paste(i, ((420 - i.width) // 2, (600 - i.height) // 2)); return o
def do_packs():
    for sh, ns in (('packs_nations_1', N1), ('packs_nations_2', N2)):
        s = sheet(sh); A = np.asarray(s.getchannel('A')) > 60; cs = A.any(0); rs = A.any(1)
        run = lambda v: [(int(a), int(b)) for a, b in zip(np.flatnonzero(np.diff(np.r_[0, v.astype(int), 0]) == 1), np.flatnonzero(np.diff(np.r_[0, v.astype(int), 0]) == -1)) if b - a > 60]
        X, Y = run(cs), run(rs); print(sh, len(X), len(Y)); 
        for i, n in enumerate(ns): x, y = X[i % 4], Y[i // 4]; c = s.crop((x[0], y[0], x[1], y[1])); im = fit(c.crop(c.getbbox())); sm = im.copy(); label(ImageDraw.Draw(sm), n.replace('-', ' ').upper(), 16, 462, 404, 548, (250, 246, 234), (14, 18, 44), 'bahnschrift', 'SemiBold Condensed'); d = ImageDraw.Draw(im); label(d, n.replace('-', ' ').upper(), 62, 474, 358, 526, (246, 240, 224), (20, 24, 50)); save_pack('nation_' + n, im, sm)
    base = fit(item('packs_products', 3)); a = np.asarray(base).astype(np.float32); lum = a[..., :3].mean(2, keepdims=True) / 255; ball = item('shop_decor', 2) if 0 else None
    ui = item('ui_icons_1', 0)
    def foil(c0, c1):
        t = np.clip((lum - .15) / .8, 0, 1); rgb = np.array(c0) * (1 - t) + np.array(c1) * t; hi = np.clip((lum - .86) / .14, 0, 1); rgb = rgb * (.55 + .55 * t) + 40 * hi; return Image.fromarray(np.dstack([rgb, a[..., 3:]]).clip(0, 255).astype(np.uint8), 'RGBA')
    kinds = {'rookie': ((6, 40, 22), (52, 156, 92), 1), 'classic': ((8, 18, 66), (56, 100, 210), 2), 'gold': ((74, 44, 6), (236, 186, 80), 3), 'prestige': ((6, 6, 12), (92, 84, 124), 4), 'icon': ((56, 4, 20), (190, 40, 74), 5)}
    def words(im, big, stars, name):
        d = ImageDraw.Draw(im); f = fnt('georgiab', big[1]); d.text((213, 164), big[0], font=f, fill=(0, 0, 0, 150), anchor='mm'); d.text((210, 160), big[0], font=f, fill=(252, 236, 190), anchor='mm', stroke_width=2, stroke_fill=(120, 80, 20))
        b = ui.resize((132, round(132 * ui.height / ui.width)), Image.LANCZOS); im.paste(b, (144, 236), b)
        for k in range(stars):
            cx, cy = 210 + (k - (stars - 1) / 2) * 38, 400; p = [(cx + (15 if j % 2 == 0 else 6.2) * np.sin(j * np.pi / 5), cy - (15 if j % 2 == 0 else 6.2) * np.cos(j * np.pi / 5)) for j in range(10)]; d.polygon(p, fill=(255, 214, 96), outline=(110, 70, 10))
        d.text((210, 442), 'COUPE 98', font=fnt('georgiab', 27), fill=(250, 240, 216), anchor='mm', stroke_width=1, stroke_fill=(20, 12, 8)); label(d, name, 58, 470, 362, 530, (20, 14, 16), (255, 222, 130))
    for n, (c0, c1, st) in kinds.items(): im = foil(c0, c1); words(im, ('98', 150), st, n.upper()); save_pack(n, im)
    order = [N1[0:4], N1[4:8], N1[8:12], N1[12:16], N2[0:4], N2[4:8], N2[8:12], N2[12:16]]
    for g, ns in zip('abcdefgh', order):
        im = foil((60, 6, 14), (232, 70, 60)); d = ImageDraw.Draw(im); d.text((210, 122), 'PROMO', font=fnt('georgiab', 74), fill=(252, 236, 190), anchor='mm', stroke_width=2, stroke_fill=(90, 20, 10))
        for k, n in enumerate(ns): p = Image.open(OUT + f'packs/open/nation_{n}.png').convert('RGBA').crop((20, 60, 400, 460)).resize((118, 124), Image.LANCZOS); x, y = 84 + k % 2 * 134, 184 + k // 2 * 134; d.rectangle((x - 4, y - 4, x + 121, y + 127), fill=(250, 226, 160)); im.paste(p, (x, y), p)
        label(d, 'GROUP ' + g.upper(), 58, 468, 362, 532, (20, 14, 16), (255, 222, 130)); save_pack('promo_' + g, im)
def do_street():
    f = Image.open(R + '/GameData/UI/store/far4s.png').convert('RGB'); b = f.filter(ImageFilter.GaussianBlur(2.6)); a = np.asarray(b).astype(np.float32); l = a.mean(2, keepdims=True); a = (l + (a - l) * .78) * np.array([1.02, 1.02, 1.04]) * 1.04 + 14; Image.fromarray(a.clip(0, 255).astype(np.uint8)).save(OUT + 'far29.png')
    import json
    os.makedirs(OUT + 'street', exist_ok=True); px = {}
    for j in glob.glob(R + '/GameData/UI/store/street/*.json'):
        for v in sum([x for x in json.load(open(j, encoding='utf-8')).values() if isinstance(x, list)], []):
            if isinstance(v, dict) and 'tex' in v: px[v['tex']] = (v['w'], v['h'], v.get('scale') == 1)
    for t, (w, h, fine) in px.items():
        im = Image.open(R + '/GameData/UI/store/' + t).convert('RGBA'); w = int(w); o = Image.new('RGBA', im.size)
        for i in range(im.width // w):
            c = np.asarray(im.crop((i * w, 0, i * w + w, im.height))).astype(np.float32); al = c[..., 3:] / 255; pr = np.dstack([c[..., :3] * al, c[..., 3:]]).clip(0, 255).astype(np.uint8); pb = np.asarray(Image.merge('RGBA', [Image.fromarray(pr[..., k].copy()).filter(ImageFilter.GaussianBlur(1.3 if fine else .7)) for k in range(4)])).astype(np.float32); ab = np.maximum(pb[..., 3:] / 255, .004); rgb = pb[..., :3] / ab; m = rgb.mean(2, keepdims=True); rgb = (m + (rgb - m) * .75) * 1.02 + 8
            o.paste(Image.fromarray(np.dstack([rgb, pb[..., 3:]]).clip(0, 255).astype(np.uint8), 'RGBA'), (i * w, 0))
        o.save(OUT + t)
if __name__ == '__main__':
    A = sys.argv[1:] or ['room', 'people', 'packs', 'street']
    for a in A: globals()['do_' + a](); print(a, 'done')
