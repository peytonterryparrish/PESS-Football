"""compare sheet: the current take and its tries (ArtWork/audit_v103b/tries) per (body, anim, dir), reference rotation in col 0
  python Tools/pixellab/cmp_v103b.py out.png body anim dir [body anim dir ...]"""
import os, sys, glob
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
import style_v103b as S

def rows_for(body, anim, d, maxf=8):
    rows = [(f"{d}:cur", S.take_frames(body, d, anim))]
    for t in sorted(glob.glob(os.path.join(S.AUD, "tries", body, d, anim, "*"))):
        fr = [Image.open(f).convert("RGBA") for f in sorted(glob.glob(os.path.join(t, "f*.png")))]
        if fr: rows.append((f"{d}:{os.path.basename(t)}", fr))
    return rows

if __name__ == "__main__":
    out = sys.argv[1]; a = sys.argv[2:]; rows = []
    for i in range(0, len(a), 3): rows += rows_for(*a[i:i + 3])
    body = a[0]
    # label per row: print the order
    for r in rows: print(r[0], len(r[1]))
    S.sheet(body, a[1], out, rows=rows, label="cur vs tries")

def batch(items, out, per=4, maxf=6, only=None):
    """items: [(body, anim, dir)]; sheets of `per` takes each (current row + tries) -> out_%02d.png"""
    paths = []
    for i in range(0, len(items), per):
        rows = []
        for b, a, d in items[i:i + per]:
            for name, fr in rows_for(b, a, d):
                if only and not name.endswith(":cur") and only not in name: continue
                rows.append((name.split(":")[0] + ":" + a[:8] + "|" + name.split(":")[1][:6], fr))
        p = out % (i // per); S.sheet(items[i][0], "batch", p, rows=rows, maxf=maxf, label=" ".join(f"{a}/{d}" for _, a, d in items[i:i + per])); paths.append(p)
    return paths
