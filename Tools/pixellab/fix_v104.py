"""v0.10.4: the five takes the v0.10.3b style pass left off-style (see ArtWork/audit_v103b/STYLE.md, "Still off").
Everything goes to ArtWork/audit_v104/; raw_12 is only written by `accept`, after the originals were backed up to
ArtWork/audit_v104/orig/<body>/<dir>/<anim>/.

  python Tools/pixellab/fix_v104.py inpaint jobs.json [--seeds=31,47,63]
      jobs: [{"name": "c08", "src": "<frame folder>", "f": 3, "box": [x0,y0,x1,y1], "desc": "...", "body": "N01"}, ...]
      every (job, seed) -> ArtWork/audit_v104/frames/<name>_fNN_s<seed>.png (an existing file is not redone)
  python Tools/pixellab/fix_v104.py assemble <name> <src folder> <out try name> fNN=seed [fNN=seed ...]
      copies the src take and puts the picked inpainted frames in -> ArtWork/audit_v104/tries/<name>/<out>/
      (several picks for one frame are applied in the order given: name a later job's file as fNN=seed@job)
  python Tools/pixellab/fix_v104.py restyle jobs.json
      jobs: [[body, anim, dir, start, seed], ...] as restyle_v103b (skeletons from the current raw_12 take, painted from
      the repaired base rotation), tries -> ArtWork/audit_v104/tries/<body>/<dir>/<anim>/<start>_s<seed>/
      PF_DESC_EXTRA adds words to the body description, PF_ACT replaces the action words, PF_PLDIR=a030=south,... the PixelLab direction word.
  python Tools/pixellab/fix_v104.py accept <body>/<dir>/<anim> <try folder>
      writes the try's frames over raw_12 (frame count must match), take.json gets "restyle": "v0.10.4"."""
import os, sys, json, glob, shutil, concurrent.futures as cf
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import plclient as pl
import ballfix_v103b as BF

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "ArtWork", "raw_12"); AUD = os.path.join(ROOT, "ArtWork", "audit_v104")
STYLE = {"N01": "pixel art footballer seen from slightly above: blue short-sleeved shirt, green shorts, red socks, dark brown boots, light skin. ",
         "NK1": "pixel art goalkeeper seen from slightly above: blue jersey, magenta long sleeves, grey gloves, green shorts, red socks. "}

def fname(name, f, s): return os.path.join(AUD, "frames", f"{name}_f{f:02d}_s{s}.png")

def inpaint_job(j, s):
    out = fname(j["name"], j["f"], s)
    if os.path.exists(out): return out
    # a job may name an earlier pick as its source frame ("src_file"), so two boxes on one frame can be chained
    src = j.get("src_file") or os.path.join(j["src"], "f%02d.png" % j["f"])
    im = Image.open(src if os.path.isabs(src) else os.path.join(ROOT, src)).convert("RGBA")
    r = BF.inpaint(im, tuple(j["box"]), STYLE[j["body"]] + j["desc"], s)
    os.makedirs(os.path.dirname(out), exist_ok=True); r.save(out); return out

def cmd_inpaint(path, seeds):
    jobs = json.load(open(path))
    with cf.ThreadPoolExecutor(8) as ex:
        fs = [ex.submit(inpaint_job, j, s) for j in jobs for s in seeds]
        for f in cf.as_completed(fs):
            try: print("ok", os.path.basename(f.result()), flush=True)
            except Exception as e: print("FAILED", str(e)[:300], flush=True)

def cmd_assemble(name, src, outname, picks):
    src = src if os.path.isabs(src) else os.path.join(ROOT, src)
    out = os.path.join(AUD, "tries", name, outname); os.makedirs(out, exist_ok=True)
    for f in glob.glob(os.path.join(out, "f*.png")): os.remove(f)
    for f in sorted(glob.glob(os.path.join(src, "f*.png"))): shutil.copy(f, out)
    for p in picks:
        k, v = p.split("="); s, _, jn = v.partition("@")
        shutil.copy(fname(jn or name, int(k[1:]), int(s)), os.path.join(out, k + ".png"))
    json.dump({"mode": "inpaint_v104", "src": os.path.relpath(src, ROOT), "picks": picks}, open(os.path.join(out, "meta.json"), "w"))
    print(out)

def cmd_restyle(path):
    import restyle_v103b as R
    R.AUD = AUD
    if os.environ.get("PF_DESC_EXTRA"):
        for b in R.DESC: R.DESC[b] = R.DESC[b] + ", " + os.environ["PF_DESC_EXTRA"]
    if os.environ.get("PF_PLDIR"):   # e.g. "a030=south,a060=south": the PixelLab direction word for a view
        for kv in os.environ["PF_PLDIR"].split(","): k, v = kv.split("="); R.PLDIR[k] = v
    jobs = json.load(open(path))
    with cf.ThreadPoolExecutor(int(os.environ.get("PF_PAR", "8"))) as ex:
        for f in cf.as_completed([ex.submit(R.one, *j) for j in jobs]):
            try: print(*f.result(), flush=True)
            except Exception as e: print("FAILED", str(e)[:400], flush=True)

def cmd_accept(take, tdir):
    td = os.path.join(RAW, *take.split("/")); src = tdir if os.path.isabs(tdir) else os.path.join(ROOT, tdir)
    bk = os.path.join(AUD, "orig", *take.split("/"))
    if not os.path.exists(bk): shutil.copytree(td, bk)
    old = sorted(glob.glob(os.path.join(td, "f*.png"))); new = sorted(glob.glob(os.path.join(src, "f*.png")))
    if len(old) != len(new): raise SystemExit(f"frame count {len(new)} != {len(old)}")
    for f in new: pl.lone(Image.open(f).convert("RGBA")).save(os.path.join(td, os.path.basename(f)))
    m = json.load(open(os.path.join(td, "take.json")))
    m.update({"restyle": "v0.10.4", "restyle_try": os.path.relpath(src, ROOT).replace(os.sep, "/")}); m.pop("approved", None)
    json.dump(m, open(os.path.join(td, "take.json"), "w")); print("accepted", take, "<-", os.path.relpath(src, ROOT))

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    seeds = next(([int(v) for v in x[8:].split(",")] for x in sys.argv if x.startswith("--seeds=")), [31, 47, 63])
    if a[0] == "inpaint": cmd_inpaint(a[1], seeds)
    elif a[0] == "assemble": cmd_assemble(a[1], a[2], a[3], a[4:])
    elif a[0] == "restyle": cmd_restyle(a[1])
    elif a[0] == "accept": cmd_accept(a[1], a[2])
