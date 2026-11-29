"""v0.10.3b: a ball PixelLab painted into a redrawn take (in the raised hand at a corner kick, or at the boot). A ball is
grey/white/olive: low saturation and not dark. The kit has none of these colours: the boots are dark and the skin, shirt,
shorts and socks are saturated. Each blob of 8 px or more gets its box (grown 2 px) redrawn by /inpaint-v3 as hand, boot
or empty background, and only the box is pasted back. Input is a try folder; the result is written next to it as
<try>_nb (the try itself is left alone).
  python Tools/pixellab/ballfix_v103b.py <body>/<dir>/<anim>/<try> ... [--dry]"""
import os, sys, glob, json, colorsys, concurrent.futures as cf
import numpy as np
from PIL import Image
from scipy import ndimage as ND
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TRIES = os.path.join(ROOT, "ArtWork", "audit_v103b", "tries")
DESC = {"N01": "pixel art footballer seen from slightly above: blue shirt, green shorts, red socks, dark brown boots, light skin, "
               "bare empty hand, plain transparent background",
        "NK1": "pixel art goalkeeper seen from slightly above: blue shirt, magenta sleeves, grey gloves, green shorts, red socks, "
               "dark boots, plain transparent background"}

def ball_mask(im, body):
    a = np.array(im.convert("RGBA")).astype(int); op = a[..., 3] > 128
    rgb = a[..., :3] / 255.0
    mx, mn = rgb.max(-1), rgb.min(-1); sat = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1e-6), 0)
    m = op & (sat < float(os.environ.get("PF_BALL_SAT", "0.2"))) & (mx > 0.42)
    if body == "NK1": m &= ~((sat < 0.12) & (mx < 0.8))   # the keeper's grey gloves
    return m

def boxes_for(im, body, minpx=8):
    m = ball_mask(im, body); W, H = im.size
    lab, n = ND.label(ND.binary_dilation(m, np.ones((3, 3), bool)))
    out = []
    for k in range(1, n + 1):
        yy, xx = np.nonzero((lab == k) & m)
        if len(yy) < minpx: continue
        out.append((max(0, int(xx.min()) - 2), max(0, int(yy.min()) - 2), min(W, int(xx.max()) + 3), min(H, int(yy.max()) + 3)))
    return out

def inpaint(im, box, desc, seed):
    W, H = im.size
    mk = Image.new("RGB", (W, H), (0, 0, 0)); mk.paste((255, 255, 255), box)
    body = {"description": desc[:1000], "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
            "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}}, "seed": seed, "no_background": True}
    r = pl.run_job("/inpaint-v3", body, tag="ballfix_v103b")
    k = pl.to_img((r.get("images") or [r.get("image")])[0]).convert("RGBA")
    if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
    reg = k.crop(box); px = reg.load()
    for y in range(reg.height):
        for x in range(reg.width):
            c = px[x, y]; px[x, y] = (c[0], c[1], c[2], 255) if c[3] >= 128 else (0, 0, 0, 0)
    out = im.copy(); out.paste(reg, box[:2]); return out

def one(f, body, out, dry, seed=77):
    im = Image.open(f).convert("RGBA"); bx = boxes_for(im, body)
    if dry: return f, bx
    for b in bx:
        for t in range(3):   # re-roll while the box still holds a ball
            r = inpaint(im, b, DESC[body], seed + 17 * t)
            if not boxes_for(r.crop(b), body, 6): break
        im = r
    im.save(os.path.join(out, os.path.basename(f))); return f, bx

if __name__ == "__main__":
    dry = "--dry" in sys.argv
    for t in [a for a in sys.argv[1:] if not a.startswith("--")]:
        src = os.path.join(TRIES, *t.split("/")); out = src + "_nb"; body = t.split("/")[0]
        if not dry:
            os.makedirs(out, exist_ok=True)
            m = json.load(open(os.path.join(src, "meta.json"))); m["ballfix"] = True
            json.dump(m, open(os.path.join(out, "meta.json"), "w"))
        fs = sorted(glob.glob(os.path.join(src, "f*.png")))
        with cf.ThreadPoolExecutor(8) as ex:
            res = list(ex.map(lambda f: one(f, body, out, dry), fs))
        print(t, sum(len(r[1]) for r in res), "boxes", [len(r[1]) for r in res], flush=True)
