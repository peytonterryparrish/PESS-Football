"""v0.10.3b: the a030/a060 base rotations carry a blotched face (pale mask, red eye bar) and pink hands from /rotate.
Redraw the face box (and hand boxes) with /inpaint-v3, several seeds, into ArtWork/audit_v103b/start/<body>_<dir>_s<seed>.png
  python Tools/pixellab/fixbase_v103b.py N01 a030 a060"""
import os, sys, json, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "ArtWork", "audit_v103b", "start")
DESC = {"N01": "pixel art footballer seen from slightly above, three-quarter front view facing down and to the right: realistic face with "
               "skin-coloured cheeks, two small dark eyes, nose and mouth, short dark brown hair, light skin, blue shirt",
        "NK1": "pixel art football goalkeeper seen from slightly above, three-quarter front view facing down and to the right: realistic face with skin-coloured cheeks, two small dark eyes, nose and mouth, short black hair, light skin, blue jersey with magenta sleeves"}

def inpaint(im, box, desc, seed):
    W, H = im.size
    mk = Image.new("RGB", (W, H), (0, 0, 0)); mk.paste((255, 255, 255), box)
    body = {"description": desc[:1000], "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
            "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}}, "seed": seed, "no_background": True}
    r = pl.run_job("/inpaint-v3", body, tag="fixbase_v103b")
    k = pl.to_img((r.get("images") or [r.get("image")])[0]).convert("RGBA")
    if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
    reg = k.crop(box); px = reg.load()
    for y in range(reg.height):
        for x in range(reg.width):
            c = px[x, y]; px[x, y] = (c[0], c[1], c[2], 255) if c[3] >= 128 else (0, 0, 0, 0)
    out = im.copy(); out.paste(reg, box[:2]); return out

def one(body, d, seed):
    im = Image.open(os.path.join(ROOT, "ArtWork", "raw_base_n", body, f"rot12_{d}.png")).convert("RGBA")
    bb = im.getbbox(); px = im.load()
    # head: rows from the top down to the first shirt-blue row
    top = bb[1]; neck = next(y for y in range(top, bb[3]) if sum(1 for x in range(bb[0], bb[2]) if px[x, y][3] > 128 and px[x, y][2] > px[x, y][0] + 40) >= 3)
    xs = [x for y in range(top, neck) for x in range(bb[0], bb[2]) if px[x, y][3] > 128]
    box = (min(xs) - 1, top + 2, max(xs) + 2, neck + 1)
    out = inpaint(im, box, DESC[body], seed)
    out.save(os.path.join(OUT, f"{body}_{d}_s{seed}.png")); return body, d, seed, box

if __name__ == "__main__":
    body = sys.argv[1]; jobs = [(body, d, s) for d in sys.argv[2:] for s in (11, 22, 33, 44)]
    with cf.ThreadPoolExecutor(8) as ex:
        for f in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
