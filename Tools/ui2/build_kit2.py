"""flat2 (on since v0.25.1 with the owner's yes; -pfnoflat2 turns it off): the nations' second kits laid flat, cut from the owner's 31 away sheets
(IMG_2715-2746, kept outside the repository) the way build_ui2.py cut the first kits: shirt, shorts and socks only.

    python Tools/ui2/build_kit2.py <folder of the sheets> [<out folder>]      -> GameData/UI/c98/ui2/kit_away/<nation>.png

Changed against the sheets: the federation badges on shirt and shorts give way to the game's own crests (ui2/crest), and England's
maker's diamonds to the plain // the other kits wear (taken off the Brazil sheet, in England's colours); Austria's two black stripes
beside the black outline are one band. Nothing else is redrawn.
Iran has no away sheet."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage
from scipy.spatial import ConvexHull
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..')); UI2 = os.path.join(REPO, 'GameData', 'UI', 'c98', 'ui2')
N = {"brazil": 2715, "scotland": 2716, "morocco": 2717, "norway": 2718, "italy": 2719, "chile": 2720, "cameroon": 2721, "austria": 2722, "france": 2723,
     "denmark": 2724, "south-africa": 2725, "saudi-arabia": 2726, "spain": 2727, "nigeria": 2728, "paraguay": 2729, "bulgaria": 2730, "netherlands": 2731,
     "mexico": 2732, "belgium": 2733, "south-korea": 2734, "germany": 2735, "yugoslavia": 2736, "usa": 2738, "england": 2739, "romania": 2740,
     "colombia": 2741, "tunisia": 2742, "argentina": 2743, "croatia": 2744, "jamaica": 2745, "japan": 2746}
# each badge's box on the cut-out (x0, y0, x1, y1): on the shirt, on the shorts
BOX = {"brazil": ((288, 98, 358, 193), (101, 685, 162, 768)), "scotland": ((294, 109, 362, 192), (102, 691, 163, 766)), "morocco": ((291, 106, 357, 195), (98, 693, 158, 771)),
       "norway": ((292, 119, 352, 194), (102, 693, 155, 759)), "italy": ((295, 115, 352, 199), (105, 688, 162, 768)), "chile": ((300, 116, 360, 199), (108, 687, 163, 768)),
       "cameroon": ((284, 110, 362, 189), (94, 692, 170, 769)), "austria": ((295, 114, 354, 189), (105, 699, 161, 768)), "france": ((294, 105, 353, 201), (105, 676, 160, 767)),
       "denmark": ((291, 118, 360, 187), (99, 698, 169, 773)), "south-africa": ((288, 114, 355, 182), (103, 697, 166, 762)), "saudi-arabia": ((290, 113, 360, 187), (101, 697, 170, 768)),
       "spain": ((291, 101, 359, 188), (107, 694, 164, 769)), "nigeria": ((284, 123, 359, 198), (102, 693, 170, 769)), "paraguay": ((295, 98, 357, 183), (101, 695, 158, 768)),
       "bulgaria": ((287, 113, 358, 190), (101, 690, 170, 768)), "netherlands": ((293, 110, 354, 192), (103, 696, 158, 767)), "mexico": ((302, 104, 358, 179), (107, 691, 160, 764)),
       "belgium": ((302, 90, 355, 173), (103, 684, 157, 768)), "south-korea": ((284, 115, 348, 192), (100, 686, 162, 762)), "germany": ((295, 98, 358, 189), (105, 685, 165, 762)),
       "yugoslavia": ((296, 115, 353, 193), (106, 696, 162, 774)), "usa": ((302, 111, 354, 190), (108, 694, 157, 764)), "england": ((295, 110, 353, 189), (107, 691, 164, 765)),
       "romania": ((295, 118, 355, 196), (109, 693, 165, 770)), "colombia": ((286, 114, 355, 183), (98, 694, 166, 767)), "tunisia": ((285, 113, 360, 189), (99, 695, 167, 767)),
       "argentina": ((291, 100, 355, 191), (104, 683, 162, 768)), "croatia": ((295, 112, 353, 191), (109, 689, 165, 768)), "jamaica": ((298, 122, 360, 203), (104, 692, 165, 770)),
       "japan": ((296, 119, 355, 191), (105, 696, 164, 768))}
SLOPE = {"chile": -.27, "paraguay": -.19}   # the way the sash runs under the badge
# where the cloth is too like the badge's rim: the whole box is wiped as well
WHOLE = {("scotland", 0): (291, 106, 365, 195), ("scotland", 1): (103, 688, 165, 769), ("cameroon", 1): (104, 690, 181, 774), ("romania", 1): (106, 690, 167, 773), ("germany", 0): (284, 96, 366, 194),
         ("jamaica", 0): (295, 119, 363, 206), ("usa", 0): (299, 108, 357, 193), ("usa", 1): (105, 691, 160, 767), ("bulgaria", 1): (108, 687, 172, 771)}
AT = {("germany", 0): (297, 116, 357, 189)}   # the crest over the round badge, not over its stars too
DIAM = ((146, 122, 208, 160), (316, 733, 380, 768), (454, 628, 512, 664), (560, 628, 618, 664))   # England's four maker's marks; the // sits in the same places


def sheet(d, num):
    a = np.asarray(Image.open(os.path.join(d, 'IMG_%d.PNG' % num)).convert('RGB')).astype(int); H, W = a.shape[:2]
    lab, _ = ndimage.label(a @ np.array([.3, .59, .11]) >= 72); b = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
    fl, _ = ndimage.label(~np.isin(lab, b[b > 0])); keep = np.zeros((H, W), bool); n = 0
    for i, (ys, xs) in enumerate(ndimage.find_objects(fl), 1):
        cy, cx = (ys.start + ys.stop) / 2 / H, (xs.start + xs.stop) / 2 / W
        if (fl[ys, xs] == i).sum() > 2500 and (cx < .60 or (cy > .58 and cx < .76)) and cy > .16 and ys.start > H * .03: keep |= fl == i; n += 1
    ys, xs = np.where(keep); y, x = ys.min(), xs.min()
    assert n == 4 and not keep[:int(H * .035)].any() and not keep[:, int(W * .80):].any(), num   # shirt, shorts, two socks; nothing of the sheet's own print
    return np.dstack([a, np.where(keep, 255, 0)]).astype(np.uint8)[y:ys.max() + 1, x:xs.max() + 1]


def mark(a, box, tol=40):
    """the drawn thing inside box, as the hull of all that is not the cloth reaching in from the box's edge"""
    x0, y0, x1, y1 = box; s = a[y0:y1, x0:x1, :3].astype(int); per = np.concatenate([s[0], s[-1], s[:, 0], s[:, -1]])
    q, c = np.unique(per // 20, axis=0, return_counts=True); near = np.zeros(s.shape[:2], bool)
    for k, n in zip(q, c):
        if n >= 3: near |= np.sqrt(((s - per[(per // 20 == k).all(1)].mean(0)) ** 2).sum(2)) < tol
    lab, _ = ndimage.label(near); e = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]])); m = ~np.isin(lab, e[e > 0])
    m[:1] = m[-1:] = False; m[:, :1] = m[:, -1:] = False
    fl, k = ndimage.label(m)
    if k: m = np.isin(fl, 1 + np.where(ndimage.sum(m, fl, range(1, k + 1)) >= 5)[0])
    p = np.argwhere(m); hull = p[ConvexHull(p).vertices]; im = Image.new('1', (x1 - x0, y1 - y0)); ImageDraw.Draw(im).polygon([(int(x), int(y)) for y, x in hull], fill=1, outline=1)
    out = np.zeros(a.shape[:2], bool); out[y0:y1, x0:x1] = ndimage.binary_dilation(np.asarray(im), iterations=2); return out


def fill(a, m, slope=0.):
    """cloth over the mark: each pixel takes the nearer clean one to its left or right, along the cloth's own run"""
    b = a.copy(); H, W = m.shape
    for y, x in np.argwhere(m):
        for r in range(1, 120):
            hit = None
            for sx in ((x - r), (x + r)):
                sy = int(round(y + (sx - x) * slope))
                if 0 <= sx < W and 0 <= sy < H and not m[sy, sx] and a[sy, sx, 3]: hit = (sy, sx); break
            if hit: b[y, x, :3] = a[hit][:3]; break
    return b


def crest(nat, w, h):
    """the game's own crest at the size the badge had, few colours and hard edges like the rest of the drawing"""
    c = Image.open(os.path.join(UI2, 'crest', nat + '.png')).convert('RGBA'); k = min(h / c.height, w * 1.06 / c.width); sz = (round(c.width * k), round(c.height * k))
    q = np.asarray(c).astype(float); al = q[..., 3:] / 255; pm = np.dstack([q[..., :3] * al, q[..., 3:]])
    ch = [np.asarray(Image.fromarray(pm[..., i].astype(np.float32)).resize(sz, Image.BOX)) for i in range(4)]; A = ch[3] / 255
    rgb = np.dstack([ch[i] / np.maximum(A, 1e-3) for i in range(3)]).clip(0, 255).astype(np.uint8)
    im = Image.fromarray(rgb).filter(ImageFilter.UnsharpMask(1.0, 90, 0)).quantize(24, dither=Image.Dither.NONE).convert('RGB')
    return Image.fromarray(np.dstack([np.asarray(im), np.where(A > .5, 255, 0).astype(np.uint8)]))


def save(im, p):
    """255 colours chosen from the drawing itself (the octree left blotches on plain cloth) and one clear one"""
    a = np.asarray(im); on = a[..., 3] > 0; px = Image.fromarray(a[..., :3][on][None]); q = px.quantize(255, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE)
    ix = np.full(on.shape, 255, np.uint8); ix[on] = np.asarray(q)[0]; out = Image.fromarray(ix, 'P'); pal = (q.getpalette() + [0] * 768)[:765] + [0, 0, 0]; out.putpalette(pal); out.save(p, transparency=255, optimize=True)


def build(d, nat, ref):
    a = sheet(d, N[nat]); put = []
    for j, box in enumerate(BOX[nat]):
        m = mark(a, box); ys, xs = np.where(m); w = WHOLE.get((nat, j))
        if w: m[w[1]:w[3], w[0]:w[2]] = True
        a = fill(a, m, SLOPE.get(nat, 0.) if j == 0 else 0.); t = AT.get((nat, j))
        put.append(((t[0] + t[2]) / 2, (t[1] + t[3]) / 2, t[2] - t[0], t[3] - t[1]) if t else ((xs.min() + xs.max() + 1) / 2, (ys.min() + ys.max() + 1) / 2, xs.max() - xs.min() - 3, ys.max() - ys.min() - 3))
    if nat == 'austria':   # black outline, black stripe, black stripe: the two stripes become one band, as on the first kits
        for flip in (0, 1):
            v = a[:, ::-1] if flip else a
            for y in range(int(v.shape[0] * .56), int(v.shape[0] * .90)):
                on = np.where(v[y, :, 3] > 0)[0]
                if flip: on = on[on >= v.shape[1] - int(v.shape[1] * .66)]   # the shorts' own right side, clear of the socks
                if not len(on): continue
                x = on[0]; dk = v[y, x:x + 60, :3].mean(1) < 110; ch = np.flatnonzero(np.diff(dk.astype(int))) + 1
                if dk[0] and len(ch) >= 5: v[y, x + ch[1] + 1:x + ch[4], :3] = (24, 24, 24)
    if nat == 'england':
        for j, box in enumerate(DIAM):
            x0, y0, x1, y1 = box; s = a[y0:y1, x0:x1, :3].astype(int); cloth = np.median(np.concatenate([s[0], s[-1]]), 0); far = np.abs(s - cloth).sum(2); ink = np.median(s[far > far.max() * .75], 0)
            a = fill(a, mark(a, box)); r = ref[y0:y1, x0:x1, :3].astype(int); rc = np.median(np.concatenate([r[0], r[-1]]), 0); f = np.abs(r - rc).sum(2); a[y0:y1, x0:x1, :3][f > f.max() * .5] = ink
    H, W = a.shape[:2]; im = Image.fromarray(a).resize((round(W * 2 / 3), round(H * 2 / 3)), Image.NEAREST)
    for cx, cy, w, h in put:
        c = crest(nat, w * 2 / 3, h * 2 / 3); im.paste(c, (round(cx * 2 / 3 - c.width / 2), round(cy * 2 / 3 - c.height / 2)), c)
    return im


if __name__ == '__main__':
    src = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(UI2, 'kit_away'); os.makedirs(out, exist_ok=True); ref = sheet(src, N['brazil'])
    for nat in N:
        im = build(src, nat, ref); save(im, os.path.join(out, nat + '.png'))
    print(len(N), 'second kits ->', out)
