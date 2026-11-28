"""v0.10.1 sprite A/B: before | after GIFs from two sets of -pfanimdrill bursts (rec_<part>_<frame>.png).

  python -I Tools/pipeline/ab_gifs.py <before_dir> <after_dir> <out_dir> [--crop cx,cy,w,h] [--ms 62] [--names a,b,...]

Each part becomes <out_dir>/drill_<NN>_<name>.gif: the v0.10.0 frame on the left, the fixed one on the right, cropped
around the camera's centre (the drill keeps its player there) and doubled with nearest-neighbour so pixels stay sharp."""
import glob, os, re, sys
from PIL import Image, ImageDraw

def arg(n, d):
    return sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d

def parts(src):
    out = {}
    for f in glob.glob(os.path.join(src, "rec_*_*.png")):
        m = re.match(r"rec_(\d+)_(\d+)\.png", os.path.basename(f))
        if m: out.setdefault(int(m.group(1)), []).append((int(m.group(2)), f))
    return {k: [f for _, f in sorted(v)] for k, v in out.items()}

if __name__ == "__main__":
    bdir, adir, out = sys.argv[1:4]
    cx, cy, w, h = [int(v) for v in arg("--crop", "960,520,420,300").split(",")]
    ms = int(arg("--ms", "62")); sc = int(arg("--scale", "2"))
    names = arg("--names", "").split(",") if "--names" in sys.argv else []
    os.makedirs(out, exist_ok=True)
    B, A = parts(bdir), parts(adir)
    for k in sorted(set(B) & set(A)):
        n = min(len(B[k]), len(A[k])); frames = []
        for i in range(n):
            sheet = Image.new("RGB", (2 * w * sc + 8, h * sc + 22), (20, 20, 20)); d = ImageDraw.Draw(sheet)
            for j, f in enumerate((B[k][i], A[k][i])):
                im = Image.open(f).convert("RGB").crop((cx - w // 2, cy - h // 2, cx + w // 2, cy + h // 2)).resize((w * sc, h * sc), Image.NEAREST)
                sheet.paste(im, (j * (w * sc + 8), 22))
            d.text((6, 5), "BEFORE  v0.10.0", fill=(255, 200, 80)); d.text((w * sc + 14, 5), "AFTER  v0.10.1", fill=(120, 255, 120))
            d.text((2 * w * sc - 40, 5), f"{i:03d}", fill=(200, 200, 200))
            frames.append(sheet.quantize(colors=255, method=Image.MEDIANCUT))
        nm = names[k] if k < len(names) else f"part{k}"
        frames[0].save(os.path.join(out, f"drill_{k:02d}_{nm}.gif"), save_all=True, append_images=frames[1:], duration=ms, loop=0)
        print("drill", k, nm, n, "frames")
