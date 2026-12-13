"""v0.21.1 (switch tacshirts22): the shirts seen from behind (shirt_backs.py) -> GameData/UI/c98/ui2/kit_back/.
  python Tools/wc98/shirt_backs_bake.py blank     two blank shirts in the same hand (cloth white, trim magenta): keeper, second and edited kits
  python Tools/wc98/shirt_backs_bake.py bake [--board=out.png]
<nation>.png (half size: the board shows them about 75 pixels wide) and backs.json {nation: number colour}, the colour read off
the number on the owner's own front; blank_*.png cloth and trim layers, coloured by the game."""
import os, sys, json
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
import shirt_backs as sb
DST = os.path.join(sb.ROOT, "GameData", "UI", "c98", "ui2", "kit_back")
BL = dict(blank="a completely plain white football shirt laid flat and seen from BEHIND: same outline and same short sleeves, plain white cloth with soft light grey folds, the collar a plain curved band in bright magenta and the two sleeve cuffs bright magenta, nothing else coloured",
          keeper="a completely plain white goalkeeper jersey laid flat and seen from BEHIND: same body outline but with LONG loose sleeves down to the wrists hanging at the sides, padded elbows, plain white cloth with soft light grey folds, the collar a plain curved band in bright magenta and the two wrist cuffs bright magenta, nothing else coloured")
def blank(k, seed=0):
    im = sb.shirt("denmark"); cv = Image.new("RGB", im.size, (70, 130, 90)); cv.paste(im, (0, 0), im)
    r = sb.pl.run_job("/edit-images-v2", {"method": "edit_with_text", "edit_images": [{"image": sb.pl.b64img(cv), "width": im.width, "height": im.height}], "image_size": {"width": im.width, "height": im.height}, "seed": 11 + seed, "no_background": False,
        "description": "Turn it into " + BL[k] + ". No badge, no logo, no number, no writing. The plain green background stays exactly as it is."}, tag="v0211_shirtblank_" + k)
    q = np.array(sb.pl.to_img(r["images"][0]).convert("RGB")).astype(int); Image.fromarray(q.astype("uint8")).save(os.path.join(sb.OUT, "_%s_raw%d.png" % (k, seed)))
def cut(k, seed=0):
    from scipy import ndimage as ni
    q = np.array(Image.open(os.path.join(sb.OUT, "_%s_raw%d.png" % (k, seed))).convert("RGB")).astype(int); g = np.median(q[:6].reshape(-1, 3), 0); d = np.abs(q - g).sum(2)
    lab, n = ni.label(d < 80); rim = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]])); bg = np.isin(lab, rim[rim > 0]); lum = q.max(2); ch = q.max(2) - q.min(2)
    trim = ~bg & (q[..., 0] - q[..., 1] > 60) & (q[..., 2] - q[..., 1] > 20); trim = ni.binary_opening(trim, iterations=1) | (trim & ni.binary_dilation(ni.binary_opening(trim, iterations=1), iterations=3))
    v = np.where(trim, np.clip(lum * 255 // max(1, int(np.percentile(lum[trim], 80))), 0, 255), np.clip(lum * 250 // 244, 0, 255)); a = np.where(bg, 0, 255)
    return [Image.fromarray(np.dstack([v, v, v, np.where(m, a, 0)]).astype("uint8"), "RGBA") for m in (~trim, trim)]
def patterns(cloth):
    """the kit's second colour on a blank: stripes, hoops, halves (the game's patterns 1, 2, 3), painted with the cloth's own folds; its dark outline stays out"""
    a = np.array(cloth); h, w = a.shape[:2]; yy, xx = np.mgrid[0:h, 0:w]; on = (a[..., 3] > 0) & (a[..., 0] > 110)
    for m in (((xx - w / 2 + 11) // 22).astype(int) % 2 == 1, (yy // 30) % 2 == 1, xx >= w / 2): yield Image.fromarray(np.dstack([a[..., :3], np.where(on & m, 255, 0)]).astype("uint8"), "RGBA")
def half(im):
    a = np.array(im.convert("RGBA")).astype(np.float32); p = a[..., 3:] / 255; a[..., :3] *= p; b = np.stack([np.asarray(Image.fromarray(a[..., i]).resize((im.width // 2, im.height // 2), Image.LANCZOS)) for i in range(4)], -1)
    al = np.clip(b[..., 3:], 0, 255); c = np.where(al > 1, b[..., :3] * 255 / np.maximum(al, 1), 0); return Image.fromarray(np.dstack([np.clip(c, 0, 255), al]).round().astype("uint8"), "RGBA")
def ink(n):
    """the number's colour on the owner's front: what is there and not on the back, round the middle of the chest"""
    f = np.array(sb.shirt(n)).astype(int)[112:250, 130:214]; b = np.array(Image.open(os.path.join(sb.OUT, n + "_a0.png")).convert("RGBA")).astype(int)[112:250, 130:214]
    m = (np.abs(f[..., :3] - b[..., :3]).sum(2) > 170) & (f[..., 3] > 200); q = f[m][:, :3]
    if len(q) < 150: return "#FFFFFF"
    k, c = np.unique(q // 32, axis=0, return_counts=True); t = k[c.argmax()]; return "#%02X%02X%02X" % tuple(np.median(q[(q // 32 == t).all(1)], 0).astype(int))
if __name__ == "__main__":
    if sys.argv[1] == "blank": [blank(k) for k in BL]; sys.exit()
    os.makedirs(DST, exist_ok=True); ns = sorted(f[:-7] for f in os.listdir(sb.OUT) if f.endswith("_a0.png")); J = {}
    for n in ns: half(Image.open(os.path.join(sb.OUT, n + "_a0.png"))).save(os.path.join(DST, n + ".png")); J[n] = ink(n)
    for k in BL:
        c = cut(k)
        for im, l in zip(c + list(patterns(c[0])), ("cloth", "trim", "p1", "p2", "p3")): half(im).save(os.path.join(DST, "%s_%s.png" % (k, l)))
    json.dump(J, open(os.path.join(DST, "backs.json"), "w"), indent=0); print(len(ns), J)
