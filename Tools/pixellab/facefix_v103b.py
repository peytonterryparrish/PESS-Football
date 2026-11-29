"""v0.10.3b: a take that has to keep its own drawing (its redraws kept painting a ball) still carries the old blotched
a030/a060 face (a pale mask, a red eye bar). Every frame's head (from the top of the figure down to the first row of shirt
blue) is redrawn with /inpaint-v3, and only that box is pasted back. The result is a try,
ArtWork/audit_v103b/tries/<body>/<dir>/<anim>/face_s<seed>, swapped in with accept_v103b.py.
  python Tools/pixellab/facefix_v103b.py <body>/<dir>/<anim> ... [--seed=31]"""
import os, sys, glob, json, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import ballfix_v103b as BF

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12"); TRIES = os.path.join(ROOT, "ArtWork", "audit_v103b", "tries")
VIEW = {"a030": "three-quarter front view facing down and to the right", "a060": "facing right and a little toward the viewer"}
DESC = {"N01": "pixel art footballer seen from slightly above, %s: realistic face with skin-coloured cheeks, small dark eyes, nose and "
               "mouth, short dark brown hair, light skin, blue shirt collar",
        "NK1": "pixel art football goalkeeper seen from slightly above, %s: realistic face with skin-coloured cheeks, small dark eyes, "
               "nose and mouth, short black hair, light skin, blue jersey collar"}

def head_box(im):
    px = im.load(); bb = im.getbbox()
    if not bb: return None
    top = bb[1]
    neck = next((y for y in range(top, min(bb[3], top + 20))
                 if sum(1 for x in range(bb[0], bb[2]) if px[x, y][3] > 128 and px[x, y][2] > px[x, y][0] + 40 and px[x, y][2] > 80) >= 3), None)
    if neck is None or neck - top < 5: return None
    xs = [x for y in range(top, neck) for x in range(bb[0], bb[2]) if px[x, y][3] > 128]
    # the head only: drop columns far from the head's centre (a raised arm next to the head)
    cx = sorted(xs)[len(xs) // 2]
    xs = [x for x in xs if abs(x - cx) <= 6]
    return (min(xs) - 1, top + 1, max(xs) + 2, neck + 1)

def one(f, desc, out, seed):
    im = Image.open(f).convert("RGBA"); b = head_box(im)
    if b: im = BF.inpaint(im, b, desc, seed)
    im.save(os.path.join(out, os.path.basename(f))); return os.path.basename(f), b

if __name__ == "__main__":
    seed = next((int(a[7:]) for a in sys.argv if a.startswith("--seed=")), 31)
    for t in [a for a in sys.argv[1:] if not a.startswith("--")]:
        body, d, anim = t.split("/")
        src = os.path.join(RAW, body, d, anim); out = os.path.join(TRIES, body, d, anim, "face_s%d" % seed); os.makedirs(out, exist_ok=True)
        json.dump({"mode": "facefix", "seed": seed}, open(os.path.join(out, "meta.json"), "w"))
        fs = sorted(glob.glob(os.path.join(src, "f*.png")))
        with cf.ThreadPoolExecutor(8) as ex:
            res = list(ex.map(lambda f: one(f, DESC[body] % VIEW[d], out, seed), fs))
        print(t, sum(1 for r in res if r[1]), "heads redrawn of", len(res), flush=True)
