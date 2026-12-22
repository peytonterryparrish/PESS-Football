"""heads27_sheet.py <out.png> <head> [role]: one drawing of every take of the role, in turn over the 8 directions, with the head as the game draws it"""
import sys, os, json
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import heads as H, heads_checks as HC
def sheet(out, head, role="player_tk23", k=2, cols=22):
    W = H.W98A; A = np.asarray(Image.open(os.path.join(W, role + ".png")).convert("RGBA")); O = np.asarray(Image.open(os.path.join(W, role + "_hdops.png")).convert("RGBA"))
    A = H.apply_ops(A, np.where(O[..., 3] > 0, O[..., 0], 0), O[..., 1].astype(int) - 128, O[..., 2].astype(int) - 128)
    F = json.load(open(os.path.join(W, role + ".json")))["frames"]; HJ = json.load(open(os.path.join(W, role + "_heads.json"))); sc = HJ.get("scale", 1.)
    takes = {}
    for n in HJ["frames"]:
        d, t = n.split("/", 1); b = t.rsplit("_f", 1)[0]; takes.setdefault(b, {}).setdefault(d, []).append(n)
    names = []
    for i, b in enumerate(sorted(takes)):
        ds = [d for d in H.DIRS8 if d in takes[b]]; d = ds[i % len(ds)]; fs = sorted(takes[b][d]); names.append(fs[(len(fs) * 2) // 3 if len(fs) > 1 else 0])
    C = 84; S = Image.new("RGB", (cols * C * k, ((len(names) + cols - 1) // cols) * C * k), (58, 104, 58)); bad = 0
    for i, n in enumerate(names):
        x, y, w, h = [int(v) for v in (F[n][0], F[n][1], F[n][3], F[n][4])]; a = HJ["frames"][n]; crop = A[y:y + h, x:x + w]
        fl = a[4] if len(a) > 4 else 0; di, ang = int(a[0]), int(a[1]); up = HC.cell(head, di, ang, False, sc); lo = None if abs(ang) > 120 else HC.cell(head, di, max(-30, min(30, ang)), True, sc)
        if up is None: bad += 1
        im = H.compose(crop, None, {"upper": up, "lower": lo}, {"P": (a[2], a[3])}, pad=30)
        im = Image.fromarray(im); im = im.crop(im.getbbox() or (0, 0, 1, 1)); im.thumbnail((C, C)); im = im.resize((im.width * k, im.height * k), Image.NEAREST)
        S.paste(im, ((i % cols) * C * k + (C * k - im.width) // 2, (i // cols) * C * k + (C * k - im.height) // 2), im)
    S.save(out); print(len(names), "takes;", bad, "without a head cell")
if __name__ == "__main__": sheet(sys.argv[1], sys.argv[2], *(sys.argv[3:4]))
