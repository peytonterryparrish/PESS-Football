"""v0.10.2: balls PixelLab painted at the boot in the produced 12-direction round-3 takes (white, cream, yellow or
blue-panelled; touching the foot, so the island and light-blob cleaners missed them). Found by colour: white or yellow
pixels in the lowest 30% of the figure (the kit has none). A long thin find is a motion swoosh and is erased; anything
else has its box (grown 3 px) redrawn by PixelLab as boot/leg or empty background (/inpaint-v3). The originals go to
ArtWork/audit_v102/ball_feet/.
  python Tools/pixellab/inpaint_feet.py <glob> [--dry]"""
import os, sys, glob, shutil, concurrent.futures as cf
import numpy as np
from PIL import Image
from scipy import ndimage as ND
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
BAK = os.path.join(ROOT, "ArtWork", "audit_v102", "ball_feet")

def ball_mask(im, low=0.7):
    a = np.array(im.convert("RGBA")).astype(int); op = a[..., 3] > 128
    ys, xs = np.nonzero(op)
    if not len(ys): return None, a
    top, bot = ys.min(), ys.max(); lo = int(top + low * (bot - top))
    R, G, B = a[..., 0], a[..., 1], a[..., 2]
    m = (((np.minimum(np.minimum(R, G), B) > 185) | ((R > 190) & (G > 170) & (B < 140))) & op)
    m[:lo] = False
    return m, a

def one(f, dry):
    im = Image.open(f).convert("RGBA"); W, H = im.size
    m, a = ball_mask(im)
    if m is None or m.sum() < 6: return f, "clean"
    lab, n = ND.label(ND.binary_dilation(m, np.ones((3, 3), bool)))
    boxes, erase = [], np.zeros_like(m)
    for k in range(1, n + 1):
        yy, xx = np.nonzero((lab == k) & m)
        if len(yy) < 4: continue
        h, w = yy.max() - yy.min() + 1, xx.max() - xx.min() + 1
        if max(h, w) >= 3 * min(h, w) and max(h, w) > 12: erase |= (lab == k) & m; continue   # a swoosh line
        boxes.append((max(0, xx.min() - 3), max(0, yy.min() - 3), min(W, xx.max() + 4), min(H, yy.max() + 4)))
    if dry: return f, boxes, int(erase.sum())
    os.makedirs(os.path.dirname(os.path.join(BAK, os.path.relpath(f, os.path.join(ROOT, "ArtWork", "raw_12")))), exist_ok=True)
    bk = os.path.join(BAK, os.path.relpath(f, os.path.join(ROOT, "ArtWork", "raw_12")))
    if not os.path.exists(bk): shutil.copy(f, bk)
    a[erase] = 0; out = Image.fromarray(a.astype(np.uint8)).copy()
    for b in boxes:
        mk = Image.new("RGB", (W, H), (0, 0, 0)); mk.paste((255, 255, 255), b)
        r = pl.run_job("/inpaint-v3", {"description": "his boot, sock and leg as they are, or empty transparent background; no ball at all",
                                       "inpainting_image": {"image": pl.b64img(out), "size": {"width": W, "height": H}},
                                       "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}}, "seed": 11, "no_background": True}, tag="inpaint_feet")
        k = pl.to_img((r.get("images") or [r.get("image")])[0])
        if k.size != out.size: k = k.resize(out.size, Image.NEAREST)
        out.paste(k.crop(b), b[:2])
    out = pl.lone(out)
    m2, a2 = ball_mask(out)
    if m2 is not None and m2.sum() >= 6: a2[m2] = 0; out = Image.fromarray(a2.astype(np.uint8))   # still white/yellow there: cut it
    out.save(f); return f, len(boxes), int(erase.sum())

if __name__ == "__main__":
    files = sorted(set(f for g in sys.argv[1:] if not g.startswith("--") for f in glob.glob(g)))
    dry = "--dry" in sys.argv
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "10"))) as ex:
        res = [f.result() for f in cf.as_completed([ex.submit(one, f, dry) for f in files])]
    hit = [r for r in res if r[1] != "clean"]
    print(len(files), "frames,", len(hit), "with a ball")
    for r in hit[:20]: print(*r)
