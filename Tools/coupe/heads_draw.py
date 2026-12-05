"""v0.17 heads (-pfheads): draw new heads with PixelLab on the approved France base figure (128 px man, 256 canvas, the
scale every approved take was drawn at), so a new head has the takes' own style and size.

  python -I Tools/coupe/heads_draw.py south <head> [seed ...]     inpaint the hair zone of the front figure (one job per seed)
  python -I Tools/coupe/heads_draw.py rot <head> <seed>           the picked front figure turned to 8 directions (one job)
  python -I Tools/coupe/heads_draw.py all [head ...]              south (2 seeds) + rot of seed 1 for every head not drawn yet

Heads and their words: Tools/coupe/heads_catalogue.py (HEADS). Output: ArtWork/heads/<head>/south_s<seed>.png,
rot_s<seed>_<dir>.png (+ meta.json). Every call is logged by plclient to ArtWork/pixellab_log.jsonl (tag v017_heads_*).
Token: env PIXELLAB_API_TOKEN (never printed or stored)."""
import os, sys, json, concurrent.futures as cf
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "Tools", "pixellab")); sys.path.insert(0, HERE)
from PIL import Image
import numpy as np

BASE = os.environ.get("PF_BASE_FIG") or os.path.join(ROOT, "ArtWork", "wc98", "base", "france", "player")
OUT = os.path.join(ROOT, "ArtWork", "heads")
DIRS8 = ["south", "south-east", "east", "north-east", "north", "north-west", "west", "south-west"]
STYLE = ("1998 football video game pixel art, athletic footballer seen from the front, blue polo jersey with a white collar, "
         "same face and skin as before, ")


def base_fig():
    p = os.path.join(BASE, "south.png")
    if not os.path.exists(p): p = os.path.join("D:/PIXFootball/PESS-Football/ArtWork/wc98/base/france/player", "south.png")
    return Image.open(p).convert("RGBA")


def hair_mask(im, grow):
    """the zone the new hair may take: the drawn head's box grown by `grow` = (left, top, right, bottom) px, less his face
    (skin below the brow line, eyes, nose, mouth, chin) so the face is kept as drawn"""
    a = np.asarray(im).astype(int)
    # the head: rows above the collar (the base figure's head is y 87..106, x 119..137 on the 256 canvas)
    x0, y0, x1, y1 = 119, 87, 138, 107
    m = np.zeros(a.shape[:2], bool)
    gl, gt, gr, gb = grow
    m[max(0, y0 - gt):y1 + gb, max(0, x0 - gl):x1 + gr] = True
    # keep the face: skin hue, inside the face box under the brow (y >= 94)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    skin = (r > 150) & (r > g + 25) & (g > b) & (a[..., 3] > 0)
    face = np.zeros_like(m); face[94:108, 122:135] = True
    m &= ~(face & skin)
    return m


def south(head, seeds):
    from heads_catalogue import HEADS
    import plclient as pl
    h = HEADS[head]; d = os.path.join(OUT, head); os.makedirs(d, exist_ok=True)
    im = base_fig(); m = hair_mask(im, h.get("grow", (6, 8, 6, 2)))
    mk = Image.fromarray(np.where(m, 255, 0).astype(np.uint8)).convert("RGB")
    mk.save(os.path.join(d, "mask.png"))
    W, H = im.size
    def one(s):
        f = os.path.join(d, "south_s%d.png" % s)
        if os.path.exists(f): return f
        body = {"description": (STYLE + h["words"])[:1000], "inpainting_image": {"image": pl.b64img(im), "size": {"width": W, "height": H}},
                "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}}, "seed": s, "no_background": True}
        r = pl.run_job("/inpaint-v3", body, tag="v017_heads_south_%s_s%d" % (head, s))
        k = pl.to_img((r.get("images") or [r.get("image")])[0]).convert("RGBA")
        if k.size != im.size: k = k.resize(im.size, Image.NEAREST)
        k.save(f); return f
    with cf.ThreadPoolExecutor(4) as ex: return list(ex.map(one, seeds))


def rot(head, seed, src=None):
    from heads_catalogue import HEADS
    import plclient as pl
    h = HEADS[head]; d = os.path.join(OUT, head)
    src = src or os.path.join(d, "south_s%d.png" % seed)
    if os.path.exists(os.path.join(d, "rot_s%d_east.png" % seed)): return
    ims = pl.rotations8(Image.open(src).convert("RGBA"), ("athletic footballer, blue polo jersey with a white collar, white shorts, red socks, " + h["words"])[:1000],
                        seed=seed, tag="v017_heads_rot_%s_s%d" % (head, seed))
    for n, im in zip(pl.DIRS8, ims): im.save(os.path.join(d, "rot_s%d_%s.png" % (seed, n)))
    json.dump({"head": head, "seed": seed, "words": h["words"], "src": os.path.relpath(src, ROOT)}, open(os.path.join(d, "meta_s%d.json" % seed), "w"))


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "south": print(south(sys.argv[2], [int(s) for s in sys.argv[3:]] or [1, 2]))
    elif cmd == "rot": rot(sys.argv[2], int(sys.argv[3]))
    elif cmd == "allsouth":
        from heads_catalogue import HEADS
        todo = [h for h, v in HEADS.items() if v.get("words") and (len(sys.argv) < 3 or h in sys.argv[2:])]
        with cf.ThreadPoolExecutor(3) as ex:
            for r in ex.map(lambda h: (h, south(h, [1, 2])), todo): print(r[0], "ok", flush=True)
    elif cmd == "allrot":
        # picks: head=seed,... (the front drawing to turn)
        with cf.ThreadPoolExecutor(4) as ex:
            # head=seed turns south_s<seed>; head=seed:src turns south_s<src> with PixelLab seed <seed> (a reroll), as rot_s<seed>_*
            def job(kv):
                h, v = kv.split("="); sd, _, sr = v.partition(":")
                return ex.submit(rot, h, int(sd), os.path.join(OUT, h, "south_s%s.png" % sr) if sr else None)
            fs = [job(kv) for kv in sys.argv[2:]]
            for f in cf.as_completed(fs):
                try: f.result(); print("rot ok", flush=True)
                except Exception as e: print("FAILED", str(e)[:300], flush=True)
    elif cmd == "mask":
        from heads_catalogue import HEADS
        im = base_fig(); m = hair_mask(im, HEADS[sys.argv[2]].get("grow", (6, 8, 6, 2)))
        o = np.asarray(im).copy(); o[m, 0] = 255; Image.fromarray(o).crop((90, 60, 166, 130)).resize((76 * 8, 70 * 8), Image.NEAREST).save(sys.argv[3])
