"""v0.10.3b: redraw one box of one approved frame with /inpaint-v3 (an arm smeared across the chest as a flat bar, a
painted ball in the hand). The frame is backed up to ArtWork/audit_v103b/backup_frames/<raw_12 path> (first copy kept).
Several seeds are kept side by side in ArtWork/audit_v103b/frames/<body>_<dir>_<anim>_<f>_s<seed>.png. The chosen one
is written with --pick=<seed>.
  python Tools/pixellab/fixframe_v103b.py jobs.json          jobs: [{"f": "N01/a030/run/f07", "box": [x0,y0,x1,y1], "desc": "..."}]
  python Tools/pixellab/fixframe_v103b.py jobs.json --pick=seed[,seed per job]"""
import os, sys, json, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import ballfix_v103b as BF

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12"); AUD = os.path.join(ROOT, "ArtWork", "audit_v103b")
STYLE = {"N01": "pixel art footballer seen from slightly above: blue short-sleeved shirt, green shorts, red socks, dark boots, light skin. ",
         "NK1": "pixel art goalkeeper seen from slightly above: blue shirt, magenta sleeves, grey gloves, green shorts, red socks. "}
SEEDS = (31, 47, 63)

def name(j, s): return os.path.join(AUD, "frames", j["f"].replace("/", "_") + "_s%d.png" % s)

def tries(j):
    f = os.path.join(RAW, *j["f"].split("/")) + ".png"; im = Image.open(f).convert("RGBA")
    os.makedirs(os.path.join(AUD, "frames"), exist_ok=True)
    for s in SEEDS:
        if not os.path.exists(name(j, s)): BF.inpaint(im, tuple(j["box"]), STYLE[j["f"].split("/")[0]] + j["desc"], s).save(name(j, s))
    return j["f"]

if __name__ == "__main__":
    jobs = json.load(open(sys.argv[1])); pick = next((a[7:] for a in sys.argv if a.startswith("--pick=")), None)
    if pick:
        ps = [int(x) for x in pick.split(",")]; ps = ps * len(jobs) if len(ps) == 1 else ps
        for j, s in zip(jobs, ps):
            if s <= 0: continue
            f = os.path.join(RAW, *j["f"].split("/")) + ".png"; b = os.path.join(AUD, "backup_frames", j["f"] + ".png")
            if not os.path.exists(b): os.makedirs(os.path.dirname(b), exist_ok=True); shutil.copy(f, b)
            Image.open(name(j, s)).save(f); print("wrote", j["f"], s)
    else:
        with cf.ThreadPoolExecutor(8) as ex:
            for r in ex.map(tries, jobs): print("tried", r, flush=True)
