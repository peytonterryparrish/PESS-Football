"""v0.10.1: remove balls PixelLab drew into candidate/approved frames by inpainting only the ball's box. The box is where
the automatic cleaners (debake_ball + strip_ball) changed pixels, grown by 2 px; PixelLab redraws just that area as
"his boot/leg or empty background", so the boot isn't left with the ball's blue outline stuck to it.
  python Tools/pixellab/inpaint_balls.py <baked_root> <out_root>    (same relative paths)"""
import os, sys, glob, concurrent.futures as cf
from PIL import Image, ImageChops
sys.path[:0] = [os.path.dirname(__file__), os.path.join(os.path.dirname(__file__), "..", "pipeline")]
import plclient as pl, debake_ball as db, build_base_atlas as BB

def box_of(im):
    o, n = db.clean(im); o2, notes = BB.strip_ball(o)
    d = ImageChops.difference(im, o2).getbbox()
    return d

def one(src, dst):
    im = Image.open(src).convert("RGBA"); W, H = im.size
    b = box_of(im)
    if not b: return dst, "clean"
    b = (max(0, b[0] - 2), max(0, b[1] - 2), min(W, b[2] + 2), min(H, b[3] + 2))
    m = Image.new("RGB", (W, H), (0, 0, 0)); m.paste((255, 255, 255), b)
    r = pl.run_job("/inpaint-v3", {"description": "his boot, sock and leg as they are, or empty transparent background; no ball at all",
                                   "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
                                   "mask_image": {"image": pl.b64img(m), "size": {"width": W, "height": H}}, "seed": 7, "no_background": True}, tag="inpaint_ball")
    k = pl.to_img((r.get("images") or [r.get("image")])[0])
    if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
    out = im.copy(); out.paste(k.crop(b), b[:2])
    out = pl.lone(out)
    if box_of(out): out, _ = db.clean(out)   # anything left that still reads as a ball
    out.save(dst); return dst, b

if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    files = sorted(glob.glob(os.path.join(src, "**", "f*.png"), recursive=True))
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "10"))) as ex:
        fs = [ex.submit(one, f, os.path.join(dst, os.path.relpath(f, src))) for f in files]
        bad = 0
        for f in cf.as_completed(fs):
            try: f.result()
            except Exception as e: bad += 1; print("FAILED", str(e)[:200], flush=True)
    print(len(files), "frames,", bad, "failed")
