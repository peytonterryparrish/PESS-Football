"""v0.18 kitcards: Denmark's menu kit from the owner's sheet IMG_2124, without the maker's mark.

The sheet's chevrons (red on the white raglan sleeves, red down both sides of the shorts, white on the socks) are hummel's
mark, so v0.17 left Denmark's sheet out and the menus drew the old generic kit. Here the garments are cut out exactly as
Tools/ui2/build_ui2.py cuts every other nation's (whole regions inside their own black outline, nothing from the sheet's
tournament text band or right-hand column), then every chevron is painted out in the cloth under it: the sleeves become
plain white, the socks plain red, and the shorts keep a plain red side stripe where the chevron column ran (the sheet's
colours and shape, no mark). The number, crest, collar and cuffs stay as drawn.

  python -I Tools/kits3/denmark_mock.py [<Owner_1998_2nd folder>]  -> GameData/UI/c98/ui2/kit/denmark.png
                                                                     (+ the before/after proof in the scratch folder given by
                                                                      KITS3_PROOF, if set)"""
import os, sys
import numpy as np
from PIL import Image
from scipy import ndimage
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = sys.argv[1] if len(sys.argv) > 1 else r"D:/PIXFootball/PESS-Football/ArtSource/Owner_1998_2nd"
OUT = os.path.join(ROOT, "GameData", "UI", "c98", "ui2", "kit", "denmark.png")

def cutout(rgb, dark=72):
    """as build_ui2.cutout: regions bounded by the art's dark outline"""
    lum = rgb[..., 0] * 0.3 + rgb[..., 1] * 0.59 + rgb[..., 2] * 0.11
    lab, n = ndimage.label(~(lum < dark))
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    fg = ~np.isin(lab, list(border))
    flab, fn = ndimage.label(fg)
    return fg, flab, fn

def garments(a):
    """the shirt, shorts and socks, by build_ui2's rule"""
    H, W = a.shape[:2]
    fg, lab, n = cutout(a)
    keep = np.zeros_like(fg)
    for i, sl in enumerate(ndimage.find_objects(lab), 1):
        ys, xs = sl; area = (lab[sl] == i).sum()
        cy, cx = (ys.start + ys.stop) / 2 / H, (xs.start + xs.stop) / 2 / W
        if area > 2500 and (cx < 0.60 or (cy > 0.58 and cx < 0.76)) and cy > 0.16 and ys.start > H * 0.03: keep |= lab == i
    assert not keep[: int(H * 0.035)].any() and not keep[:, int(W * 0.80):].any()
    return keep

def is_red(a):
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return (r > 150) & (r - g > 70) & (r - b > 60)

def is_white(a):
    return (a.min(2) > 185) & (a.max(2) - a.min(2) < 40)

def chevrons(a, keep):
    """the chevron components: (mask of red chevrons on white, mask of white chevrons on red)"""
    H, W = a.shape[:2]
    yy, xx = np.mgrid[:H, :W]
    # where the chevrons are (sheet pixels): the raglan sleeves and shoulders, the shorts' sides, the sock tops
    sleeves = keep & (yy < 340) & ((xx < 214) | (xx > 472) | ((yy < 172) & ((xx < 274) | (xx > 414))))
    shorts = keep & (yy > 560) & (yy < 860) & (xx < 540) & (((xx < 234) & (yy < 740)) | ((xx < 200) & (yy < 792)) | (xx < 191) | ((xx > 430) & (yy < 732)) | (xx > 462))
    socks = keep & (yy > 560) & (xx > 520) & (yy < 760)
    red_on_white = np.zeros((H, W), bool); white_on_red = np.zeros((H, W), bool)
    lab, n = ndimage.label(is_red(a) & keep, structure=np.ones((3, 3)))
    for i, sl in enumerate(ndimage.find_objects(lab), 1):
        m = lab[sl] == i; area = int(m.sum()); h, w = m.shape
        if area < 40 or area > 900 or max(h, w) > 48 or max(h, w) > 3.2 * min(h, w): continue   # cuff and collar stripes, the number, the crest's ring
        zone = (sleeves | shorts)[sl]
        if (m & zone).sum() < .9 * area: continue
        red_on_white[sl] |= m
    lab, n = ndimage.label(is_white(a) & keep & socks, structure=np.ones((3, 3)))
    for i, sl in enumerate(ndimage.find_objects(lab), 1):
        m = lab[sl] == i; area = int(m.sum()); h, w = m.shape
        if area < 40 or area > 900 or max(h, w) > 2.4 * min(h, w): continue                    # the sock's white top band is long and thin
        white_on_red[sl] |= m
    return red_on_white, white_on_red

def paint(a, mask, cloth):
    """each masked pixel takes the nearest pixel of the cloth around it (its shading too)"""
    grow = ndimage.binary_dilation(mask, iterations=2)
    src = cloth & ~grow
    _, (iy, ix) = ndimage.distance_transform_edt(~src, return_indices=True)
    out = a.copy(); out[grow] = a[iy[grow], ix[grow]]
    return out, grow

def side_stripe(a, removed, keep, red):
    """a plain red stripe down each side of the shorts, along the line the chevron column ran"""
    H, W = a.shape[:2]
    lab, n = ndimage.label(removed & (np.mgrid[:H, :W][0] > 560))
    pts = np.array(ndimage.center_of_mass(removed, lab, range(1, n + 1))) if n else np.zeros((0, 2))
    out = a.copy(); yy, xx = np.mgrid[:H, :W]
    for side in (pts[pts[:, 1] < 330], pts[pts[:, 1] >= 330]):
        if len(side) < 3: continue
        k, c = np.polyfit(side[:, 0], side[:, 1], 1)                 # x = k * y + c
        y0, y1 = side[:, 0].min() - 14, side[:, 0].max() + 14
        band = keep & (yy >= y0) & (yy <= y1) & (np.abs(xx - (k * yy + c)) <= 6) & is_white(a)
        shade = a[..., :3].astype(float).mean(2) / 240.
        out[band] = np.clip(np.array(red, float)[None, :] * shade[band][:, None], 0, 255).astype(a.dtype)
    return out

def main():
    im = Image.open(os.path.join(SRC, "IMG_2124.PNG")).convert("RGB")
    a = np.asarray(im).astype(int)
    keep = garments(a)
    row, wor = chevrons(a, keep)
    b, g1 = paint(a, row, keep & is_white(a))
    b, g2 = paint(b, wor, keep & is_red(a) & ~ndimage.binary_dilation(wor, iterations=3))
    b = side_stripe(b, row, keep, (200, 32, 48))
    print("chevron pixels painted out: red on white %d, white on red %d" % (int(row.sum()), int(wor.sum())))
    ys, xs = np.where(keep)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    rgba = np.dstack([b, np.where(keep, 255, 0)]).astype(np.uint8)[y0:y1, x0:x1]
    out = Image.fromarray(rgba, "RGBA")
    out = out.resize((round(out.width * 2 / 3), round(out.height * 2 / 3)), Image.NEAREST, reducing_gap=None)
    out.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(OUT, optimize=True)
    print(OUT, out.size)
    proof = os.environ.get("KITS3_PROOF")
    if proof:
        before = Image.fromarray(np.dstack([a, np.where(keep, 255, 0)]).astype(np.uint8)[y0:y1, x0:x1], "RGBA")
        sbs = Image.new("RGBA", (before.width * 2 + 40, before.height), (90, 90, 100, 255))
        sbs.alpha_composite(before, (0, 0)); sbs.alpha_composite(Image.fromarray(rgba, "RGBA"), (before.width + 40, 0))
        sbs.save(os.path.join(proof, "denmark_mock_before_after.png"))

if __name__ == "__main__":
    main()
