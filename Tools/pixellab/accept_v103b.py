"""v0.10.3b: put chosen tries in place of the approved takes. The old take is copied to
ArtWork/audit_v103b/replaced/<body>/<dir>/<anim>/ first (first copy kept). take.json keeps take/seed/loop/dt/frames;
"ev" is dropped when the try is a text redraw (its contact frame can move); skeleton redraws keep the frame timing.
  python Tools/pixellab/accept_v103b.py accept.json      [[body, anim, dir, try_name], ...]"""
import os, sys, json, glob, shutil
from PIL import Image
sys.path[:0] = [os.path.dirname(__file__), os.path.join(os.path.dirname(__file__), "..", "pipeline")]
import plclient as pl, debake_ball as db
import build_base_atlas as BB
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW12 = os.path.join(ROOT, "ArtWork", "raw_12"); AUD = os.path.join(ROOT, "ArtWork", "audit_v103b")

def accept(body, anim, d, tname):
    td = os.path.join(RAW12, body, d, anim); src = os.path.join(AUD, "tries", body, d, anim, tname)
    m = json.load(open(os.path.join(td, "take.json")))
    fr = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(src, "f*.png")))]
    if len(fr) != m["frames"] and len(fr) != len(glob.glob(os.path.join(td, "f*.png"))):
        return body, anim, d, f"SKIP frame count {len(fr)} != {m['frames']}"
    rep = os.path.join(AUD, "replaced", body, d, anim)
    if not os.path.exists(rep): shutil.copytree(td, rep)
    out = []
    for im in fr:
        if body != "NK1":
            im, _ = db.clean(im); im, _ = BB.strip_ball(im)
        out.append(pl.lone(im))
    for f in glob.glob(os.path.join(td, "f*.png")): os.remove(f)
    for k, im in enumerate(out): im.save(os.path.join(td, "f%02d.png" % k))
    tm = json.load(open(os.path.join(src, "meta.json")))
    if tm.get("mode") in ("text", "derive"): m.pop("ev", None)
    m.update({"frames": len(out), "restyle": "v0.10.3b", "restyle_try": tname}); m.pop("approved", None)
    json.dump(m, open(os.path.join(td, "take.json"), "w"))
    return body, anim, d, "ok", tname

if __name__ == "__main__":
    for j in json.load(open(sys.argv[1])): print(*accept(*j), flush=True)
