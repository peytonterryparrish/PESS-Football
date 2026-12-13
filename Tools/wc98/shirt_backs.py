"""v0.21.3 (switch tacshirts22): the owner's 32 high-resolution shirts (GameData/UI/c98/ui2/kit/<nation>.png, cut from his sheets)
seen from behind for the tactics board.   python Tools/wc98/shirt_backs.py draw <a|b> [nation ...]
a: the whole shirt redrawn from behind; b: only the collar, badge, mark and number painted over. Output ArtWork/wc98/shirt_backs/."""
import os, sys, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab"))
from PIL import Image, ImageDraw
import plclient as pl
SRC = os.path.join(ROOT, "GameData", "UI", "c98", "ui2", "kit"); OUT = os.path.join(ROOT, "ArtWork", "wc98", "shirt_backs")
def shirt(n):
    im = Image.open(os.path.join(SRC, n + ".png")).convert("RGBA").crop((0, 0, 340, 312)); cv = Image.new("RGBA", (352, 320), (0, 0, 0, 0)); cv.paste(im, (6, 4), im); return cv
def a(n, seed):
    im = shirt(n); r = pl.run_job("/edit-images-v2", {"method": "edit_with_text", "edit_images": [{"image": pl.b64img(im), "width": im.width, "height": im.height}], "image_size": {"width": im.width, "height": im.height}, "seed": 7 + seed, "no_background": True,
        "description": "The same football shirt laid flat and seen from BEHIND: same outline, same sleeves, same colours and same pattern, the closed back of the collar as a plain curved band with no V-neck and no buttons, and the back completely plain: no badge, no logo, no number, no text."}, tag="shirtback_a_" + n)
    pl.to_img(r["images"][0]).save(os.path.join(OUT, "%s_a%d.png" % (n, seed)))
BG = (150, 120, 196)
def c(n, seed):
    """a, on a lilac ground: where the cut-out took the cloth for the background (orange and yellow shirts)"""
    import numpy as np
    from scipy import ndimage as ni
    im = shirt(n); cv = Image.new("RGB", im.size, BG); cv.paste(im, (0, 0), im)
    r = pl.run_job("/edit-images-v2", {"method": "edit_with_text", "edit_images": [{"image": pl.b64img(cv), "width": im.width, "height": im.height}], "image_size": {"width": im.width, "height": im.height}, "seed": 7 + seed, "no_background": False,
        "description": "The same football shirt laid flat and seen from BEHIND: same outline, same sleeves, same colours and same pattern, the closed back of the collar as a plain curved band with no V-neck and no buttons, and the back completely plain: no badge, no logo, no number, no writing. The plain lilac background stays exactly as it is."}, tag="v0213_shirtback_c_" + n)
    q = np.array(pl.to_img(r["images"][0]).convert("RGB")).astype(int); g = np.median(np.concatenate([q[:6].reshape(-1, 3), q[-4:].reshape(-1, 3)]), 0); near = np.abs(q - g).sum(2) < 70
    lab, k = ni.label(near); rim = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]])); bg = np.isin(lab, rim[rim > 0]); bg = ni.binary_dilation(bg, iterations=1) & (np.abs(q - g).sum(2) < 150) | bg
    Image.fromarray(np.dstack([q, np.where(bg, 0, 255)]).astype("uint8"), "RGBA").save(os.path.join(OUT, "%s_a%d.png" % (n, seed)))
def b(n, seed):
    im = shirt(n); m = Image.new("RGB", im.size, (0, 0, 0)); d = ImageDraw.Draw(m)
    for q in ((126, 0, 244, 86), (98, 78, 146, 116), (194, 68, 250, 134), (138, 108, 206, 172)): d.rectangle(q, fill=(255, 255, 255))
    sz = {"width": im.width, "height": im.height}
    r = pl.run_job("/inpaint-v3", {"description": "the plain back of a football shirt: the closed curved back of the collar, no V-neck, no badge, no logo, no number, the shirt's own colours and pattern simply carry on", "inpainting_image": {"image": pl.b64img(im), "size": sz}, "mask_image": {"image": pl.b64img(m), "size": sz}, "seed": 7 + seed, "no_background": True}, tag="shirtback_b_" + n)
    x = r.get("images") or [r["image"]]; pl.to_img(x[0]).save(os.path.join(OUT, "%s_b%d.png" % (n, seed)))
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True); fn = dict(a=a, b=b, c=c)[sys.argv[2]]; ns = [x for x in sys.argv[3:] if not x.startswith("-")] or sorted(f[:-4] for f in os.listdir(SRC) if f.endswith(".png")); sd = ([int(x[7:]) for x in sys.argv if x.startswith("--seed=")] + [0])[0]
    ns = [n for n in ns if not os.path.exists(os.path.join(OUT, "%s_%s%d.png" % (n, sys.argv[2], sd)))]; b0 = pl.balance()["credits"]["usd"]
    with cf.ThreadPoolExecutor(4) as ex:
        fs = {ex.submit(fn, n, sd): n for n in ns}
        for f in cf.as_completed(fs):
            try: f.result(); print("done", fs[f], flush=True)
            except Exception as e: print("FAILED", fs[f], str(e)[:400], flush=True)
    print("spent about $%.3f" % (b0 - pl.balance()["credits"]["usd"]))
