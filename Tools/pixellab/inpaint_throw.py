"""v0.10.1: the throw-in takes keep a ball drawn in the raised hands (PixelLab draws it whatever the prompt says). Inpaint
just the area above the head (where the hands and ball are) as two empty raised hands; the game draws its own ball
there (hand anchors). Head height comes from the take's first, standing frame.
  python Tools/pixellab/inpaint_throw.py N01"""
import os, sys, glob, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

def one(f, head_top):
    im = Image.open(f).convert("RGBA"); W, H = im.size; bb = im.getbbox()
    if not bb or bb[1] >= head_top - 1: return f, "nothing above the head"
    bk = f.replace("raw_12", os.path.join("audit_v101", "throw_baked"))
    os.makedirs(os.path.dirname(bk), exist_ok=True)
    if not os.path.exists(bk): shutil.copy(f, bk)
    box = (max(0, bb[0] - 1), max(0, bb[1] - 2), min(W, bb[2] + 1), min(H, head_top + 2))
    m = Image.new("RGB", (W, H), (0, 0, 0)); m.paste((255, 255, 255), box)
    r = pl.run_job("/inpaint-v3", {"description": "his two hands raised above his head, open and empty, nothing between them, no ball; his arms and sleeves as they are",
                                   "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
                                   "mask_image": {"image": pl.b64img(m), "size": {"width": W, "height": H}}, "seed": 9, "no_background": True}, tag="inpaint_throw")
    k = pl.to_img((r.get("images") or [r.get("image")])[0])
    if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
    out = im.copy(); out.paste(k.crop(box), box[:2]); pl.lone(out).save(f)
    return f, box

if __name__ == "__main__":
    jobs = []
    for d in glob.glob(os.path.join(ROOT, "ArtWork", "raw_12", sys.argv[1], "*", "throwin")):
        fs = sorted(glob.glob(os.path.join(d, "f*.png")))
        f0 = Image.open(fs[0]).convert("RGBA"); top = f0.getbbox()[1]
        jobs += [(f, top) for f in fs[1:]]
    with cf.ThreadPoolExecutor(10) as ex:
        for fu in cf.as_completed([ex.submit(one, *j) for j in jobs]):
            try: fu.result()
            except Exception as e: print("FAILED", str(e)[:200], flush=True)
    print(len(jobs), "frames")
