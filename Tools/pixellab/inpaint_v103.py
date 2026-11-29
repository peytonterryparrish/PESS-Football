"""v0.10.3 sprite audit: local repairs from a job list (ArtWork/audit_v103/ISSUES.md).
Job: {"f": "N01/a030/block_10/f04", "box": [x0, y0, x1, y1], "mode": "inpaint" | "erase", "desc": "what belongs there",
      "seed": optional}
  inpaint: the box (x1/y1 exclusive) is masked white and redrawn by /inpaint-v3; only the box is pasted back.
  erase:   the box is cleared to transparent (debris, a ball or stick lying off the body).
Each frame is backed up first to ArtWork/audit_v103/backup/<same path> (first copy kept). Several jobs on one frame run
in order on that frame.
  python Tools/pixellab/inpaint_v103.py jobs.json [--only=substring]"""
import os, sys, json, shutil, collections, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12"); BAK = os.path.join(ROOT, "ArtWork", "audit_v103", "backup")
STYLE = {"N01": "pixel art footballer seen from slightly above: blue shirt, green shorts, red socks, dark brown boots, short dark hair, light skin. ",
         "NK1": "pixel art goalkeeper seen from slightly above: blue shirt with magenta sleeves, green shorts, red socks, grey gloves, dark boots, short dark hair, light skin. "}

def backup(f):
    b = os.path.join(BAK, os.path.relpath(f, RAW))
    if not os.path.exists(b): os.makedirs(os.path.dirname(b), exist_ok=True); shutil.copy(f, b)

def run_frame(fkey, jobs):
    f = os.path.join(RAW, *fkey.split("/")) + ".png"
    im = Image.open(f).convert("RGBA"); W, H = im.size; out = im.copy(); done = []
    for j in jobs:
        b = tuple(j["box"])
        if j.get("mode") == "erase":
            out.paste((0, 0, 0, 0), b); done.append("erase"); continue
        mk = Image.new("RGB", (W, H), (0, 0, 0)); mk.paste((255, 255, 255), b)
        body = {"description": (STYLE[fkey.split("/")[0]] + j["desc"] + ". No ball anywhere.")[:1000],
                "inpainting_image": {"image": pl.b64img(out), "size": {"width": W, "height": H}},
                "mask_image": {"image": pl.b64img(mk), "size": {"width": W, "height": H}},
                "seed": j.get("seed", 103), "no_background": True}
        r = pl.run_job("/inpaint-v3", body, tag="inpaint_v103")
        k = pl.to_img((r.get("images") or [r.get("image")])[0]).convert("RGBA")
        if k.size != out.size: k = k.resize(out.size, Image.NEAREST)
        # hard alpha like the rest of the raw frames
        reg = k.crop(b); px = reg.load()
        for y in range(reg.height):
            for x in range(reg.width):
                c = px[x, y]; px[x, y] = (c[0], c[1], c[2], 255) if c[3] >= 128 else (0, 0, 0, 0)
        out.paste(reg, b[:2]); done.append("inpaint")
    backup(f); out.save(f)
    return fkey, done

if __name__ == "__main__":
    jobs = json.load(open(sys.argv[1]))
    only = next((a[7:] for a in sys.argv if a.startswith("--only=")), None)
    by = collections.OrderedDict()
    for j in jobs:
        if only and only not in j["f"]: continue
        by.setdefault(j["f"], []).append(j)
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for fu in cf.as_completed([ex.submit(run_frame, k, v) for k, v in by.items()]):
            try: print(*fu.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)
