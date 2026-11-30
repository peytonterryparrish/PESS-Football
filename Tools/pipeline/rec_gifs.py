"""Turn -pfrecord / -pfanimdrill bursts (Saved/Screenshots/WindowsEditor/rec_<burst>_<frame>.png) into GIF clips.
  python -I Tools/pipeline/rec_gifs.py <out_dir>                                   # half-size clips, 12 fps (-pfrecord)
  python -I Tools/pipeline/rec_gifs.py <out_dir> --crop 960,540,480,360 --scale 1 --ms 62 --prefix drill_ [--src DIR]
--crop cx,cy,w,h cuts a window around the camera's centre (the drill keeps its player there) before scaling."""
import glob, os, re, sys
from PIL import Image
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
def arg(n, d):
    return sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d
SRC = arg("--src", os.path.join(ROOT, "Saved", "Screenshots", "WindowsEditor"))
out = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else os.path.join(ROOT, "Saved", "rec")
crop = [int(v) for v in arg("--crop", "").split(",")] if "--crop" in sys.argv else None
scale = float(arg("--scale", "0.5")); ms = int(arg("--ms", "83")); prefix = arg("--prefix", "clip_")
os.makedirs(out, exist_ok=True)
bursts = {}
for f in glob.glob(os.path.join(SRC, "rec_*_*.png")):
    m = re.match(r"rec_(\d+)_(\d+)\.png", os.path.basename(f))
    if m: bursts.setdefault(int(m.group(1)), []).append((int(m.group(2)), f))
for b, fr in sorted(bursts.items()):
    ims = []
    for _, f in sorted(fr):
        try: im = Image.open(f).convert("RGB")   # v0.10.5: one half-written frame stopped every later clip
        except Exception: continue
        if crop: cx, cy, w, h = crop; im = im.crop((cx - w // 2, cy - h // 2, cx + w // 2, cy + h // 2))
        ims.append(im.resize((int(im.width * scale), int(im.height * scale)), Image.NEAREST if crop else Image.LANCZOS))
    if not ims: continue
    ims[0].save(os.path.join(out, f"{prefix}{b:03d}.gif"), save_all=True, append_images=ims[1:], duration=ms, loop=0)
print(len(bursts), "clips ->", out)
