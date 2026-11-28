"""v0.10.2: the keeper's round-3 picks (carry walk, punts, goal kick) were painted holding / kicking a ball; the game draws
its own ball in his gloves (anim_hands) and on the grass, so two would show. Same detector as debake_keeper_pixen (a light
blob of 26+ px and 5x5+, wider than a glove), inpainting only that box. Originals in ArtWork/audit_v102/keeper_ball/.
  python Tools/pixellab/debake_keeper12.py [--dry]"""
import os, sys, glob, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
from debake_keeper_pixen import ball_box

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12", "NK1"); BAK = os.path.join(ROOT, "ArtWork", "audit_v102", "keeper_ball")
ANIMS = ("gk_hold_walk", "gk_punt2_*", "gk_goalkick2")

def one(f, dry):
    rel = os.path.relpath(f, RAW); bk = os.path.join(BAK, rel)
    os.makedirs(os.path.dirname(bk), exist_ok=True)
    if not os.path.exists(bk): shutil.copy(f, bk)
    im = Image.open(bk).convert("RGBA"); W, H = im.size
    box = ball_box(im)
    if not box: return rel, "no ball"
    if dry: return rel, box
    b = (max(0, box[0] - 1), max(0, box[1] - 1), min(W, box[2] + 2), min(H, box[3] + 2))
    m = Image.new("RGB", (W, H), (0, 0, 0)); m.paste((255, 255, 255), b)
    bb = im.getbbox(); held = box[3] < bb[1] + 0.6 * (bb[3] - bb[1])
    desc = ("his grey goalkeeper gloves and hands, empty, no ball" if held else
            "nothing here: transparent background, or his body/boot continuing naturally; no ball")
    r = pl.run_job("/inpaint-v3", {"description": desc, "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
                                   "mask_image": {"image": pl.b64img(m), "size": {"width": W, "height": H}}, "seed": 7, "no_background": True}, tag="gk12_inpaint")
    k = pl.to_img((r.get("images") or [r.get("image")])[0])
    if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
    out = im.copy(); out.paste(k.crop(b), b[:2]); out = pl.lone(out)
    out.save(f); return rel, box

if __name__ == "__main__":
    dry = "--dry" in sys.argv
    files = sorted(f for a in ANIMS for f in glob.glob(os.path.join(RAW, "*", a, "f*.png")))
    with cf.ThreadPoolExecutor(8) as ex:
        res = [f.result() for f in cf.as_completed([ex.submit(one, f, dry) for f in files])]
    print(len(files), "frames,", sum(1 for r in res if r[1] != "no ball"), "with a ball")
