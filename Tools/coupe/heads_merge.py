"""v0.21.5: head data a set lost when its new rows were added. Copies the entries (and their erase ops) that <src> has and <dst> has
not, for drawings that sit in the same place in both atlases, into <dst>; their overlay boxes go below the ones it has.

  python Tools/coupe/heads_merge.py <dst role> <src _heads.json> <src _hdops.png> [<src atlas .json>, when a drawing moved]      (PF_W98A: a working copy)"""
import os, sys, json, math
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")); W = os.environ.get("PF_W98A") or os.path.join(ROOT, "GameData", "Sprites", "W98A")


def merge(dst, sj, sp, sa=None):
    js = json.load(open(os.path.join(W, dst + ".json"))); H = json.load(open(os.path.join(W, dst + "_heads.json"))); S = json.load(open(sj)); ops = np.array(Image.open(os.path.join(W, dst + "_hdops.png"))); so = np.array(Image.open(sp)); assert S["scale"] == H["scale"] and S["dirs"] == H["dirs"]
    A = json.load(open(sa))["frames"] if sa else js["frames"]; F = H["frames"]; OW = H["orig"][0]; rk = lambda k: tuple(js["frames"][k][:2] + js["frames"][k][3:5]); new = {}
    for k in js["frames"]:
        if k not in F and k in S["frames"] and A[k][3:5] == js["frames"][k][3:5] and A[k][2] == js["frames"][k][2]: new.setdefault(rk(k), []).append(k)
    Y = max(f[10] + f[8] for f in F.values()) + 1; X = sh = 0
    for r, ks in sorted(new.items(), key=lambda kv: -S["frames"][kv[1][0]][8]):
        x, y, w, h = r; e = list(S["frames"][ks[0]]); u, v = A[ks[0]][:2]; assert v + h <= so.shape[0], ks[0]; ops[y:y + h, x:x + w] = so[v:v + h, u:u + w]; bw, bh = e[7], e[8]
        if X + bw + 1 > OW: X = 0; Y += sh + 1; sh = 0
        e[9], e[10] = X, Y; X += bw + 1; sh = max(sh, bh)
        for k in ks: F[k] = e
    H["orig"][1] = 1 << int(math.ceil(math.log2(Y + sh + 1))); Image.fromarray(ops, "RGBA").save(os.path.join(W, dst + "_hdops.png"), optimize=True); json.dump(H, open(os.path.join(W, dst + "_heads.json"), "w"), separators=(",", ":"))
    print(dst, "takes", sum(map(len, new.values())), "entries,", len(new), "drawings; still without:", sum(k not in F for k in js["frames"]), "; overlay", H["orig"])


if __name__ == "__main__": merge(*sys.argv[1:5])
